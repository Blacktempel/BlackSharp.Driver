// SPDX-License-Identifier: MPL-2.0

#include <Device.h>
#include <Driver.h>
#include <IOCTL.h>
#include <AccessPolicy.h>
#include <ACPI/AcpiThermalAccess.h>
#include <CPU/CPUAccess.h>
#include <EmbeddedController/ChromeOsEcAccess.h>
#include <EmbeddedController/LenovoLegionEcAccess.h>
#include <EmbeddedController/EmbeddedControllerAccess.h>
#include <EmbeddedController/DellSmi.h>
#include <Driver/HardwareAccessSynchronization.h>
#include <GPU/AmdGPUAccess.h>
#include <GPU/NvidiaGPUAccess.h>
#include <HardwareAccessPorts.h>
#include <IPMI/H13SRASpdAccess.h>
#include <IPMI/IPMIAccess.h>
#include <Network/AquantiaThermalAccess.h>

#include <SMBusManager.h>
#include <SMBusSkylakeIMC.h>
#include <Storage/StorageSmartAccess.h>
#include <SuperIO/SuperIOManager.h>

#include <cstddef>
#include <ntintsafe.h>

using namespace PciConfiguration;

/// <summary>
/// Executes a firmware SMI call with the supplied 32-bit register frame.
/// </summary>
/// <param name="registers">The firmware register arguments, results and carry flag.</param>
/// <remarks>
/// This function is available in x86 and x64 architectures.
/// </remarks>
extern "C" void ExecuteSmiCall(DellSmi::Registers* registers);

namespace
{
    /// <summary>
    /// Defines the supported Dell SMI platform state values.
    /// </summary>
    enum class DellSmiPlatformState : uint8
    {
        /// <summary>
        /// Indicates that the Dell signature has not been probed.
        /// </summary>
        Unknown,

        /// <summary>
        /// Indicates that a probe returned the Dell signature pair.
        /// </summary>
        Supported,

        /// <summary>
        /// Indicates that both Dell signature probes failed.
        /// </summary>
        Unsupported,
    };

    /// <summary>
    /// Stores the cached result of the Dell signature probes.
    /// </summary>
    DellSmiPlatformState g_DellSmiPlatformState = DellSmiPlatformState::Unknown;

    /// <summary>
    /// Determines whether the supplied control code is available before deferred initialization.
    /// </summary>
    /// <param name="code">The control code used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIoctlAllowedBeforeSessionInitialization(ULONG code)
    {
        return code == IOCTL_HAWK_ECHO
            || code == IOCTL_HAWK_GET_VERSION
            || code == IOCTL_HAWK_INITIALIZE
            || code == IOCTL_HAWK_PREPARE_FOR_STOP;
    }

    /// <summary>
    /// Scopes acquisition and release of processor zero affinity state.
    /// </summary>
    class ProcessorZeroAffinityGuard
    {
    public:
        /// <summary>
        /// Pins the current system thread to processor zero for a firmware call.
        /// </summary>
        ProcessorZeroAffinityGuard()
            : _PreviousAffinity{ 0 }
            , _Active(false)
        {
            if (KeQueryActiveProcessorCountEx(0) == 0)
            {
                return;
            }

            GROUP_AFFINITY targetAffinity = { 0 };
            targetAffinity.Group          = 0;
            targetAffinity.Mask           = 1;

            // Bind the current system thread to processor zero.
            KeSetSystemGroupAffinityThread(&targetAffinity, &_PreviousAffinity);
            _Active = true;
        }

        /// <summary>
        /// Releases resources held by the <c>ProcessorZeroAffinityGuard</c> instance.
        /// </summary>
        ~ProcessorZeroAffinityGuard()
        {
            if (_Active)
            {
                // Restore the system thread's original processor group and affinity.
                KeRevertToUserGroupAffinityThread(&_PreviousAffinity);
            }
        }

        /// <summary>
        /// Prevents copying because each guard owns one temporary system-thread affinity change.
        /// </summary>
        ProcessorZeroAffinityGuard(const ProcessorZeroAffinityGuard&)            = delete;

        /// <summary>
        /// Prevents copy assignment because affinity restoration must occur exactly once.
        /// </summary>
        ProcessorZeroAffinityGuard& operator=(const ProcessorZeroAffinityGuard&) = delete;

        /// <summary>
        /// Reports whether the guard changed the thread affinity.
        /// </summary>
        /// <returns>
        /// Whether the guard owns a thread-affinity change.
        /// </returns>
        bool IsActive() const
        {
            return _Active;
        }

    private:
        /// <summary>
        /// Stores the caller's original processor group and affinity.
        /// </summary>
        GROUP_AFFINITY _PreviousAffinity;

        /// <summary>
        /// Indicates whether the current thread was successfully pinned to processor zero.
        /// </summary>
        bool           _Active;
    };

    /// <summary>
    /// Invokes Dell's diagnostic probe commands and validates the returned firmware signature.
    /// </summary>
    /// <returns>
    /// Whether either diagnostic query returned the Dell signature pair.
    /// </returns>
    bool ProbeDellSmiPlatform()
    {
        constexpr uint32 ProbeCommands[] =
        {
            DellSmi::ProbeCommandPrimary,
            DellSmi::ProbeCommandAlternate,
        };

        // Execute each Dell signature query and check its returned signature pair.
        for (const auto command : ProbeCommands)
        {
            DellSmi::Registers registers = { 0 };
            registers.Eax                  = command;

            // Execute the diagnostic query through the architecture-specific SMI routine.
            ::ExecuteSmiCall(&registers);

            if (DellSmi::HasSignature(registers))
            {
                return true;
            }
        }

        return false;
    }

    /// <summary>
    /// Executes a normal or byte-swapped SMBus word read and returns the result through the IOCTL packet.
    /// </summary>
    /// <param name="smbus">The SMBus used by the operation.</param>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadSmbusWordData(SMBus& smbus, SMBusTransferPacket& packet, uint64& information)
    {
        // Keep status and returned-byte accounting together so the I/O manager observes one coherent result.
        uint16   value  = 0;
        NTSTATUS status = STATUS_SUCCESS;

        if (hasFlag(packet.Flags, SMBusTransferFlags::WordSwap))
        {
            status = smbus.Interface->i2c_smbus_read_word_data_swapped(packet.Address, packet.Command, value);
        }
        else
        {
            status = smbus.Interface->i2c_smbus_read_word_data(packet.Address, packet.Command, value);
        }

        if (!NT_SUCCESS(status))
        {
            DRIVER_LOG_TRACE(
                "Failed to read word data from SMBus device %s. Status: 0x%08X\n",
                smbus.Identification.Descriptor.Name,
                status);

            return status;
        }

        packet.Length = sizeof(value);
        status        = kernel_memcpy_s(packet.Data, sizeof(packet.Data), &value, sizeof(value));

        if (NT_SUCCESS(status))
        {
            information = offsetof(SMBusTransferPacket, Data) + packet.Length;
        }

        return status;
    }
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Device::DispatchCreate(PDEVICE_OBJECT device, PIRP irp)
{
    UNREFERENCED_PARAMETER(device);

    // A successful open registers the file object with an uninitialized session.
    const auto status = Driver::OpenFile(IoGetCurrentIrpStackLocation(irp)->FileObject);

    irp->IoStatus.Status      = status;
    irp->IoStatus.Information = 0;

    IoCompleteRequest(irp, IO_NO_INCREMENT);

    return status;
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Device::DispatchClose(PDEVICE_OBJECT device, PIRP irp)
{
    UNREFERENCED_PARAMETER(device);

    Driver::CloseFile(IoGetCurrentIrpStackLocation(irp)->FileObject);

    irp->IoStatus.Status      = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;

    IoCompleteRequest(irp, IO_NO_INCREMENT);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Device::DispatchCleanup(PDEVICE_OBJECT device, PIRP irp)
{
    UNREFERENCED_PARAMETER(device);

    auto stack      = IoGetCurrentIrpStackLocation(irp);
    auto fileObject = stack->FileObject;

    Driver::CleanupSession(fileObject);

    irp->IoStatus.Status      = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;

    IoCompleteRequest(irp, IO_NO_INCREMENT);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Device::DispatchUnsupported(PDEVICE_OBJECT device, PIRP irp)
{
    UNREFERENCED_PARAMETER(device);

    irp->IoStatus.Status      = STATUS_INVALID_DEVICE_REQUEST;
    irp->IoStatus.Information = 0;

    // Return the unsupported status through the IRP without scheduling a completion boost.
    IoCompleteRequest(irp, IO_NO_INCREMENT);

    return STATUS_INVALID_DEVICE_REQUEST;
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Device::DispatchIoctl(PDEVICE_OBJECT device, PIRP irp)
{
    UNREFERENCED_PARAMETER(device);

    // METHOD_BUFFERED exposes one shared system buffer for input and output. Keep its two declared lengths separate:
    // several operations accept a short request header but return a larger result into the same allocation.
    auto stack        = IoGetCurrentIrpStackLocation(irp);
    auto code         = stack->Parameters.DeviceIoControl.IoControlCode;
    auto inputLength  = stack->Parameters.DeviceIoControl.InputBufferLength;
    auto outputLength = stack->Parameters.DeviceIoControl.OutputBufferLength;
    auto buffer       = irp->AssociatedIrp.SystemBuffer;
    auto fileObject   = stack->FileObject;

    irp->IoStatus.Information = 0;

    // Allow basic control requests before initialization.
    // Hardware requests require an initialized session on the requesting file object.
    if (!IsIoctlAllowedBeforeSessionInitialization(code)
     && (!Driver::IsInitialized() || !Driver::HasInitializedSession(fileObject)))
    {
        irp->IoStatus.Status = STATUS_DEVICE_NOT_READY;

        // The device is not ready to dispatch ordinary IOCTLs until a file handle has initialized its session.
        const auto status = irp->IoStatus.Status;

        IoCompleteRequest(irp, IO_NO_INCREMENT);

        return status;
    }

    // Dispatch owns final IRP completion; handlers only validate and execute their hardware-specific transaction.
    switch (code)
    {
        case IOCTL_HAWK_ECHO:
        {
            // Echo does not copy data because METHOD_BUFFERED already placed the request in the output buffer.
            if (buffer == nullptr)
            {
                irp->IoStatus.Status = STATUS_INVALID_PARAMETER;
                break;
            }

            if (inputLength == 0)
            {
                irp->IoStatus.Status = STATUS_SUCCESS;
                break;
            }

            if (outputLength < inputLength)
            {
                irp->IoStatus.Status = STATUS_BUFFER_TOO_SMALL;
                break;
            }

            irp->IoStatus.Information = inputLength;
            irp->IoStatus.Status      = STATUS_SUCCESS;
        } break;
        case IOCTL_HAWK_GET_VERSION:
        {
            // Version negotiation deliberately returns a fixed binary structure so user mode can reject incompatible
            // APIs.
            if (outputLength < sizeof(DriverVersion) || buffer == nullptr)
            {
                irp->IoStatus.Status = STATUS_BUFFER_TOO_SMALL;
                break;
            }

            auto version   = static_cast<DriverVersion*>(buffer);
            version->Major = BLACKSHARP_HAWK_VERSION_MAJOR;
            version->Minor = BLACKSHARP_HAWK_VERSION_MINOR;
            version->Patch = BLACKSHARP_HAWK_VERSION_PATCH;

            irp->IoStatus.Information = sizeof(DriverVersion);
            irp->IoStatus.Status      = STATUS_SUCCESS;
        } break;
        case IOCTL_HAWK_INITIALIZE:
        {
            if (outputLength < sizeof(HAWKInitializationResult) || buffer == nullptr)
            {
                irp->IoStatus.Status = STATUS_BUFFER_TOO_SMALL;
                break;
            }

            if (fileObject == nullptr || KeGetCurrentIrql() != PASSIVE_LEVEL)
            {
                irp->IoStatus.Status = STATUS_INVALID_DEVICE_STATE;
                break;
            }

            auto result = static_cast<HAWKInitializationResult*>(buffer);
            Driver::InitializeForSession(fileObject, *result);

            // Initialization failures are part of the versioned result contract. Keeping transport success separate
            // guarantees that user mode receives the original NTSTATUS and failed stage.
            irp->IoStatus.Information = sizeof(HAWKInitializationResult);
            irp->IoStatus.Status      = STATUS_SUCCESS;
        } break;
        case IOCTL_HAWK_PREPARE_FOR_STOP:
        {
            if (inputLength != 0 || outputLength != 0 || fileObject == nullptr)
            {
                irp->IoStatus.Status = STATUS_INVALID_PARAMETER;
                break;
            }

            if (KeGetCurrentIrql() != PASSIVE_LEVEL)
            {
                irp->IoStatus.Status = STATUS_INVALID_DEVICE_STATE;
                break;
            }

            const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus) ? Driver::PrepareForStop(fileObject) : accessStatus;
        } break;
        case IOCTL_HAWK_HARDWARE_ACCESS:
        {
            irp->IoStatus.Status = HandleHAWKHardwareAccessIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_GPU_NVIDIA_THERMAL_REGISTERS_READ:
        {
            irp->IoStatus.Status = NvidiaGPUAccess::HandleThermalRegisterReadIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_GPU_NVIDIA_I2C_READ:
        {
            irp->IoStatus.Status = NvidiaGPUAccess::HandleI2CReadIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_GPU_NVIDIA_MEMORY_TEMPERATURE_READ:
        {
            irp->IoStatus.Status = NvidiaGPUAccess::HandleMemoryTemperatureReadIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_GPU_AMD_MEMORY_TEMPERATURE_READ:
        {
            irp->IoStatus.Status = AmdGPUAccess::HandleMemoryTemperatureReadIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_GPU_AMD_CEDAR_TELEMETRY_READ:
        {
            irp->IoStatus.Status = AmdGPUAccess::HandleCedarTelemetryReadIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_CPU_AMD_FCH_READ:
        case IOCTL_CPU_AMD_FCH_WRITE:
        {
            // CPU and chipset requests may reach privileged registers, so the file handle access is checked per
            // direction.
            const auto write        = code == IOCTL_CPU_AMD_FCH_WRITE;
            auto       accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, write ? FILE_WRITE_ACCESS : FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdFch(buffer, inputLength, outputLength, write, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_AMD_PCI_CONFIG_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdPciConfigRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_AMD_LEGACY_THERMTRIP_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdLegacyThermtripRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_AMD_PMT_CONFIGURATION:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdPmtConfiguration(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_AMD_PMT_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdPmtRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_AMD_SMN_READ:
        case IOCTL_CPU_AMD_SMN_WRITE:
        {
            const auto write        = code == IOCTL_CPU_AMD_SMN_WRITE;
            auto       accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, write ? FILE_WRITE_ACCESS : FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdSmn(buffer, inputLength, outputLength, write, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_AMD_SMU_COMMAND:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdSmu(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_CPUID:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleCpuid(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_BIOS_MAILBOX_READ:
        case IOCTL_CPU_INTEL_BIOS_MAILBOX_WRITE:
        {
            ACCESS_MASK requiredAccess = code == IOCTL_CPU_INTEL_BIOS_MAILBOX_WRITE ? FILE_WRITE_ACCESS : FILE_READ_ACCESS;
            auto        accessStatus   = DriverAccessPolicy::ValidateIoctlAccess(irp, requiredAccess);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelBiosMailbox(buffer, inputLength, outputLength, code == IOCTL_CPU_INTEL_BIOS_MAILBOX_WRITE, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_DMR_MAILBOX_READ:
        case IOCTL_CPU_INTEL_DMR_MAILBOX_WRITE:
        {
            const auto write        = code == IOCTL_CPU_INTEL_DMR_MAILBOX_WRITE;
            auto       accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, write ? FILE_WRITE_ACCESS : FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelDmrMailbox(buffer, inputLength, outputLength, write, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_MCHBAR_MAILBOX_READ:
        case IOCTL_CPU_INTEL_MCHBAR_MAILBOX_WRITE:
        {
            const auto write        = code == IOCTL_CPU_INTEL_MCHBAR_MAILBOX_WRITE;
            auto       accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, write ? FILE_WRITE_ACCESS : FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelMchbarMailbox(buffer, inputLength, outputLength, write, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_MCHBAR_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelMchbarRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_OC_MAILBOX_READ:
        case IOCTL_CPU_INTEL_OC_MAILBOX_WRITE:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelOcMailbox(buffer, inputLength, outputLength, code == IOCTL_CPU_INTEL_OC_MAILBOX_WRITE, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_PCI_MAILBOX_READ:
        case IOCTL_CPU_INTEL_PCI_MAILBOX_WRITE:
        {
            const auto write        = code == IOCTL_CPU_INTEL_PCI_MAILBOX_WRITE;
            auto       accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, write ? FILE_WRITE_ACCESS : FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelPciMailbox(buffer, inputLength, outputLength, write, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_SIDEBAND_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelSideband(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_MEASURE_CLOCK:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleMeasureClock(fileObject, buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_PCCT_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandlePcctRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_READ_MSR:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleReadMsr(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_TPMI_CLEAR:
        case IOCTL_CPU_TPMI_READ:
        {
            const auto clear        = code == IOCTL_CPU_TPMI_CLEAR;
            auto       accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, clear ? FILE_WRITE_ACCESS : FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleTpmiPlr(buffer, inputLength, outputLength, clear, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_WRITE_MSR:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleWriteMsr(buffer, inputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_AMD_LEGACY_CSTATE_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleAmdLegacyCstateResidencyRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_INTEL_PCH_TEMPERATURE_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleIntelPchTemperatureRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_CPU_READ_MSR_BATCH:
        {
            const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? CpuAccess::HandleReadMsrBatch(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_EMBEDDED_CONTROLLER_MMIO_READ:
        {
            // Embedded-controller access is kept behind its own validator because an invalid base can touch arbitrary
            // MMIO.
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? EmbeddedControllerAccess::HandleMmioRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_EMBEDDED_CONTROLLER_COMMAND:
        {
            irp->IoStatus.Status = HandleEmbeddedControllerCommandIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? EmbeddedControllerAccess::HandleGigabyteIteControl(
                                       fileObject,
                                       buffer,
                                       inputLength,
                                       outputLength,
                                       irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_EMBEDDED_CONTROLLER_CHROMEOS_READ:
        {
            auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? ChromeOsEcAccess::HandleRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_IPMI_READ:
        {
            const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? IPMIAccess::HandleRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_IPMI_H13SRA_SPD_READ:
        {
            const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? H13SRASpdAccess::HandleRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_IPMI_H13SRA_SPD_THERMAL_READ:
        {
            const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? H13SRASpdAccess::HandleThermalRead(buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL:
        {
            const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS | FILE_WRITE_ACCESS);

            irp->IoStatus.Status = NT_SUCCESS(accessStatus)
                                 ? LenovoLegionEcAccess::HandleControl(fileObject, buffer, inputLength, outputLength, irp->IoStatus.Information)
                                 : accessStatus;
        } break;
        case IOCTL_MAINBOARD_CHIP_DETECT:
        {
            // Mainboard-chip handlers share the manager's serialized model of discovered and registered transports.
            irp->IoStatus.Status = HandleMainboardChipDetectIoctl(irp, buffer, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_MAINBOARD_CHIP_IDENTIFY:
        {
            irp->IoStatus.Status = HandleMainboardChipIdentifyIoctl(irp, buffer, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS:
        {
            irp->IoStatus.Status = HandleMainboardChipRegisterAccessIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_MAINBOARD_CHIP_CONFIGURATION_READ:
        {
            irp->IoStatus.Status = HandleMainboardChipConfigurationReadIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_MAINBOARD_CHIP_CONFIGURATION_CTRL:
        {
            irp->IoStatus.Status = HandleMainboardChipConfigurationControlIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_MAINBOARD_CHIP_REGISTER_TRANSPORT:
        {
            irp->IoStatus.Status = HandleMainboardChipRegisterTransportIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_SMB_GET:
        {
            // SMBus handlers translate the generic packet only after resolving the selected controller instance.
            irp->IoStatus.Status = HandleSmbGetIoctl(irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_SMB_IDENTIFY:
        {
            irp->IoStatus.Status = HandleSmbIdentifyIoctl(buffer, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_SMB_CANDIDATES:
        {
            irp->IoStatus.Status = HandleSmbIdentifyIoctl(buffer, outputLength, irp->IoStatus.Information, true);
        } break;
        case IOCTL_SMB_ACTIVATE_EXPERIMENTAL:
        {
            if (g_SMBusManager == nullptr || inputLength != 0 || outputLength != 0)
            {
                irp->IoStatus.Status = STATUS_INVALID_PARAMETER;
            }
            else
            {
                g_SMBusManager->ActivateExperimentalControllers();

                irp->IoStatus.Status = STATUS_SUCCESS;
            }
        } break;
        case IOCTL_SMB_SET:
        {
            irp->IoStatus.Status = HandleSmbSetIoctl(irp, buffer, inputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_ACPI_THERMAL_TEMPERATURE_READ:
        {
            irp->IoStatus.Status = AcpiThermalAccess::HandleTemperatureReadIoctl(
                irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_NETWORK_AQUANTIA_TEMPERATURE_READ:
        {
            irp->IoStatus.Status = AquantiaThermalAccess::HandleTemperatureReadIoctl(
                irp, buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        case IOCTL_STORAGE_SMART_READ:
        {
            irp->IoStatus.Status = StorageSmartAccess::HandleReadIoctl(
                buffer, inputLength, outputLength, irp->IoStatus.Information);
        } break;
        default:
        {
            irp->IoStatus.Status = STATUS_INVALID_DEVICE_REQUEST;
        } break;
    }

    // Complete the IRP only after status and Information contain the final result visible to user mode.
    const auto status = irp->IoStatus.Status;

    IoCompleteRequest(irp, IO_NO_INCREMENT);

    return status;
}

/// <inheritdoc/>
NTSTATUS Device::HandleSmbIdentifyIoctl(void* buffer, uint32 outputLength, uint64& information, bool includeCandidates)
{
    information = 0;

    if (g_SMBusManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    const auto smbusCount = includeCandidates
                          ? g_SMBusManager->GetCandidateCount()
                          : g_SMBusManager->GetSMBusCount();

    ULONG requiredSize = 0;

    // Use the checked kernel helper because the count becomes a user-visible byte size in IoStatus.Information.
    auto status = RtlULongMult(smbusCount, sizeof(SMBusIdentificationResult), &requiredSize);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (outputLength == 0)
    {
        if (buffer != nullptr)
        {
            return STATUS_INVALID_PARAMETER;
        }

        // A warning status preserves Information as lpBytesReturned for a zero-buffer DeviceIoControl size probe.
        information = requiredSize;

        return requiredSize == 0
             ? STATUS_SUCCESS
             : STATUS_BUFFER_OVERFLOW;
    }

    if (requiredSize == 0)
    {
        return STATUS_SUCCESS;
    }

    if (outputLength < requiredSize)
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Convert the validated byte capacity back to elements so the manager cannot overrun a partial final structure.
    const uint32 maxCount = outputLength / sizeof(SMBusIdentificationResult);

    const auto written = includeCandidates
                       ? g_SMBusManager->GetCandidateResults     (static_cast<SMBusIdentificationResult*>(buffer), maxCount)
                       : g_SMBusManager->GetIdentificationResults(static_cast<SMBusIdentificationResult*>(buffer), maxCount);

    information = static_cast<uint64>(written) * sizeof(SMBusIdentificationResult);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::HandleIoPortHardwareAccess(HAWKHardwareAccessPacket& packet)
{
    // The protocol represents a port as base plus offset. Validate the addition before narrowing it to 16 bits.
    if (DriverAccessPolicy::AddWouldOverflow(packet.Address, packet.Offset)
     || packet.Address + packet.Offset > MAXUSHORT
     || packet.Length == sizeof(uint64))
    {
        return STATUS_INVALID_PARAMETER;
    }

    const auto port = static_cast<uint16>(packet.Address + packet.Offset);

    if (!DriverAccessPolicy::IsIoPortAccessAllowed(port, packet.Length, packet.Operation))
    {
        return STATUS_ACCESS_DENIED;
    }

    // Some otherwise valid ports are also protocol endpoints. Serialize the full transaction with specialized users
    // so an index written by one request cannot be consumed as the data selector of another request.
    HardwareAccessSynchronization::Guard superIoGuard(
        HardwareAccessSynchronization::IsSuperIoPort(port)
      ? HardwareAccessSynchronization::Resource::SuperIo
      : HardwareAccessSynchronization::Resource::None);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    HardwareAccessSynchronization::Guard embeddedControllerGuard(
        HardwareAccessSynchronization::IsEmbeddedControllerPort(port)
      ? HardwareAccessSynchronization::Resource::EmbeddedController
      : HardwareAccessSynchronization::Resource::None);

    if (!embeddedControllerGuard.IsAcquired())
    {
        return embeddedControllerGuard.Status();
    }

    if (packet.Operation == HAWKHardwareAccessOperation::Read)
    {
        // Read into a width-matched local first; this prevents stale high bytes from surviving in the packet value.
        switch (packet.Length)
        {
            case sizeof(uint8):
            {
                uint8      value  = 0;
                const auto status = ReadIoPortUInt8(port, value);

                packet.Value = value;

                return status;
            }
            case sizeof(uint16):
            {
                uint16     value  = 0;
                const auto status = ReadIoPortUInt16(port, value);

                packet.Value = value;

                return status;
            }
            case sizeof(uint32):
            {
                uint32     value  = 0;
                const auto status = ReadIoPortUInt32(port, value);

                packet.Value = value;

                return status;
            }
            default:
                return STATUS_INVALID_PARAMETER;
        }
    }

    if (packet.Operation == HAWKHardwareAccessOperation::Write)
    {
        // Narrow only at the final port instruction after the packet width and address have both been approved.
        switch (packet.Length)
        {
            case sizeof(uint8):
            {
                return WriteIoPortUInt8(port, static_cast<uint8>(packet.Value));
            }
            case sizeof(uint16):
            {
                return WriteIoPortUInt16(port, static_cast<uint16>(packet.Value));
            }
            case sizeof(uint32):
            {
                return WriteIoPortUInt32(port, static_cast<uint32>(packet.Value));
            }
            default:
                return STATUS_INVALID_PARAMETER;
        }
    }

    return STATUS_INVALID_PARAMETER;
}

/// <inheritdoc/>
NTSTATUS Device::HandleIndexedIoPortHardwareAccess(HAWKHardwareAccessPacket& packet)
{
    // Indexed access uses adjacent selector and data ports. Check the complete pair, including the 32-bit spacing.
    if (packet.Address > MAXUSHORT
     || (packet.Length != sizeof(uint8)
     && packet.Length != sizeof(uint32)))
    {
        return STATUS_INVALID_PARAMETER;
    }

    const auto indexPort = static_cast<uint16>(packet.Address);

    if ((packet.Length == sizeof(uint8)
     && indexPort == MAXUSHORT)
     || (packet.Length == sizeof(uint32)
     && indexPort > MAXUSHORT - sizeof(uint32))
     || !DriverAccessPolicy::IsIndexedIoPortAccessAllowed(indexPort, packet.Length, packet.Operation))
    {
        return STATUS_ACCESS_DENIED;
    }

    // Hold the protocol locks across both writes; releasing after the selector would make the pair non-atomic.
    HardwareAccessSynchronization::Guard superIoGuard(
        HardwareAccessSynchronization::IsSuperIoIndexedPort(indexPort)
      ? HardwareAccessSynchronization::Resource::SuperIo
      : HardwareAccessSynchronization::Resource::None);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    HardwareAccessSynchronization::Guard embeddedControllerGuard(
        HardwareAccessSynchronization::IsEmbeddedControllerIndexedPort(indexPort)
      ? HardwareAccessSynchronization::Resource::EmbeddedController
      : HardwareAccessSynchronization::Resource::None);

    if (!embeddedControllerGuard.IsAcquired())
    {
        return embeddedControllerGuard.Status();
    }

    if (packet.Operation == HAWKHardwareAccessOperation::Read)
    {
        // Eight-bit devices place data at index + 1, while the 32-bit mailbox layout places it at index + 4.
        if (packet.Length == sizeof(uint8))
        {
            uint8 value = 0;

            auto status = WriteIoPortUInt8(indexPort, static_cast<uint8>(packet.Offset));

            if (NT_SUCCESS(status))
            {
                status       = ReadIoPortUInt8(static_cast<uint16>(indexPort + 1), value);
                packet.Value = value;
            }

            return status;
        }

        uint32 value = 0;

        auto status = WriteIoPortUInt32(indexPort, packet.Offset);

        if (NT_SUCCESS(status))
        {
            status       = ReadIoPortUInt32(static_cast<uint16>(indexPort + sizeof(uint32)), value);
            packet.Value = value;
        }

        return status;
    }

    if (packet.Operation == HAWKHardwareAccessOperation::Write)
    {
        // Program the selector before the value and propagate the first failing I/O operation to user mode.
        if (packet.Length == sizeof(uint8))
        {
            auto status = WriteIoPortUInt8(indexPort, static_cast<uint8>(packet.Offset));

            if (NT_SUCCESS(status))
            {
                status = WriteIoPortUInt8(static_cast<uint16>(indexPort + 1), static_cast<uint8>(packet.Value));
            }

            return status;
        }

        auto status = WriteIoPortUInt32(indexPort, packet.Offset);

        if (NT_SUCCESS(status))
        {
            status = WriteIoPortUInt32(static_cast<uint16>(indexPort + sizeof(uint32)), static_cast<uint32>(packet.Value));
        }

        return status;
    }

    return STATUS_INVALID_PARAMETER;
}

/// <inheritdoc/>
NTSTATUS Device::HandleHAWKHardwareAccessIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    information = 0;

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(HAWKHardwareAccessPacket)
     || outputLength < sizeof(HAWKHardwareAccessPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    // Size and version protect the kernel from interpreting a packet emitted for a different ABI revision.
    auto packet = static_cast<HAWKHardwareAccessPacket*>(buffer);

    if (packet->Size < sizeof(HAWKHardwareAccessPacket)
     || packet->Version != HAWK_HARDWARE_ACCESS_VERSION)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (packet->Length != sizeof(uint8)
     && packet->Length != sizeof(uint16)
     && packet->Length != sizeof(uint32)
     && packet->Length != sizeof(uint64))
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Check handle permissions before inspecting the address space; each backend then applies its narrower allowlist.
    auto status = DriverAccessPolicy::ValidateHardwareAccessIoctl(irp, packet->Operation);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = STATUS_INVALID_PARAMETER;

    // Route only the normalized packet. Backend functions never need to reinterpret the raw IRP buffer.
    switch (packet->Space)
    {
        case HAWKHardwareAccessSpace::IoPort:
        {
            status = HandleIoPortHardwareAccess(*packet);
        } break;
        case HAWKHardwareAccessSpace::IndexedIoPort:
        {
            status = HandleIndexedIoPortHardwareAccess(*packet);
        } break;
        case HAWKHardwareAccessSpace::SmiCall:
        {
            status = ExecuteSmiCall(*packet);
        } break;
        case HAWKHardwareAccessSpace::PciConfiguration:
        {
            // PCI policy includes the bus/device/function, register offset, width, and read/write direction.
            if (!DriverAccessPolicy::IsPciConfigurationAccessAllowed(*packet))
            {
                return STATUS_ACCESS_DENIED;
            }

            if (packet->Operation == HAWKHardwareAccessOperation::Read)
            {
                uint64 value = 0;

                status        = PciConfigRead(static_cast<ULONG>(packet->Address), packet->Offset, &value, packet->Length);
                packet->Value = value;
            }
            else if (packet->Operation == HAWKHardwareAccessOperation::Write)
            {
                uint64 value = packet->Value;

                status = PciConfigWrite(static_cast<ULONG>(packet->Address), packet->Offset, &value, packet->Length);
            }
        } break;
        case HAWKHardwareAccessSpace::PhysicalMemory:
        {
            // Physical mappings are more restrictive than ordinary MMIO helpers and may be disabled by policy entirely.
            if (!DriverAccessPolicy::IsPhysicalMemoryAccessAllowed(*packet))
            {
                return STATUS_NOT_SUPPORTED;
            }

            status = AccessPhysicalMemory(*packet);
        } break;
        default:
        {
            status = STATUS_INVALID_PARAMETER;
        } break;
    }

    if (NT_SUCCESS(status))
    {
        information = sizeof(HAWKHardwareAccessPacket);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS Device::ExecuteSmiCall(HAWKHardwareAccessPacket& packet)
{
    // Firmware SMI execution and affinity changes are only safe at PASSIVE_LEVEL.
    if (KeGetCurrentIrql() != PASSIVE_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    if ((packet.Operation != HAWKHardwareAccessOperation::Read
     &&  packet.Operation != HAWKHardwareAccessOperation::Write)
     || packet.Address > DellSmi::MaximumCommand
     || packet.Offset  > DellSmi::MaximumArgument
     || packet.Value   > DellSmi::MaximumExtraValue
     || (packet.Length != sizeof(uint16) && packet.Length != sizeof(uint32)))
    {
        return STATUS_INVALID_PARAMETER;
    }

    const auto   command    = static_cast<uint32>(packet.Address);
    const uint32 argument   = packet.Offset;
    const auto   extraValue = static_cast<uint32>(packet.Value);
    const uint32 smiPort    = packet.Reserved2 != 0 ? packet.Reserved2 : DellSmi::CommandPort;
    const bool   isWrite    = packet.Operation == HAWKHardwareAccessOperation::Write;

    if (!DriverAccessPolicy::IsSupportedSmiCommand(command, isWrite) || !DriverAccessPolicy::IsSupportedSmiPort(smiPort))
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Acquire the shared SMI transaction lock.
    HardwareAccessSynchronization::Guard smiGuard(HardwareAccessSynchronization::Resource::Smi);

    if (!smiGuard.IsAcquired())
    {
        return smiGuard.Status();
    }

    // Bind this transaction to logical processor zero.
    ProcessorZeroAffinityGuard affinityGuard;

    if (!affinityGuard.IsActive())
    {
        return STATUS_DEVICE_NOT_READY;
    }

    if (g_DellSmiPlatformState == DellSmiPlatformState::Unknown)
    {
        // Execute the signature queries and store the platform-support result.
        g_DellSmiPlatformState = ProbeDellSmiPlatform()
                               ? DellSmiPlatformState::Supported
                               : DellSmiPlatformState::Unsupported;
    }

    if (g_DellSmiPlatformState != DellSmiPlatformState::Supported)
    {
        return STATUS_NOT_SUPPORTED;
    }

    // Initialize the firmware register frame from the validated request.
    DellSmi::Registers registers = { 0 };
    registers.Eax                  = command;
    registers.Ebx                  = argument;
    registers.Ecx                  = isWrite ? extraValue : 0;

    const auto request = registers;

    // Enter Dell firmware through the architecture-specific SMI thunk with the validated register frame.
    ::ExecuteSmiCall(&registers);

    switch (DellSmi::GetResponseStatus(request, isWrite, registers))
    {
        case DellSmi::ResponseStatus::UnsupportedCommand:
            return STATUS_NOT_SUPPORTED;
        case DellSmi::ResponseStatus::FirmwareError:
            return STATUS_DEVICE_PROTOCOL_ERROR;
        default:
            break;
    }

    packet.Address   = registers.Eax;
    packet.Offset    = registers.Ebx;
    packet.Reserved2 = registers.Ecx;
    packet.Value     = (static_cast<uint64>(registers.Ebx) << 32) | registers.Eax;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::AccessPhysicalMemory(HAWKHardwareAccessPacket& packet)
{
    // Mapping and unmapping physical memory are PASSIVE_LEVEL operations; never enter this path from elevated IRQL.
    if (KeGetCurrentIrql() != PASSIVE_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    if (packet.Address + packet.Offset < packet.Address)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Offset is checked before addition so a wrapped address cannot alias a low physical page.
    PHYSICAL_ADDRESS physicalAddress = { 0 };
    physicalAddress.QuadPart         = static_cast<LONGLONG>(packet.Address + packet.Offset);

    // Device registers must remain uncached: CPU caching could merge, defer, or replay accesses with side effects.
    auto mapping = MmMapIoSpace(physicalAddress, packet.Length, MmNonCached);

    if (mapping == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Use width-matched WDK register accessors for ordered device transactions.
    switch (packet.Operation)
    {
        case HAWKHardwareAccessOperation::Read:
        {
            switch (packet.Length)
            {
                case sizeof(uint8):
                {
                    // Perform one ordered byte read from the mapped device register.
                    packet.Value = READ_REGISTER_UCHAR(reinterpret_cast<volatile UCHAR*>(mapping));
                } break;
                case sizeof(uint16):
                {
                    // Perform one ordered word read from the mapped device register.
                    packet.Value = READ_REGISTER_USHORT(reinterpret_cast<volatile USHORT*>(mapping));
                } break;
                case sizeof(uint32):
                {
                    // Perform one ordered dword read from the mapped device register.
                    packet.Value = READ_REGISTER_ULONG(reinterpret_cast<volatile ULONG*>(mapping));
                } break;
#ifdef _WIN64
                case sizeof(uint64):
                {
                    packet.Value = READ_REGISTER_ULONG64(reinterpret_cast<volatile ULONG64*>(mapping));
                } break;
#endif
                default:
                {
                    // Release the mapping before rejecting an unsupported physical read width.
                    MmUnmapIoSpace(mapping, packet.Length);

                    return STATUS_INVALID_PARAMETER;
                }
            }
        } break;
        case HAWKHardwareAccessOperation::Write:
        {
            switch (packet.Length)
            {
                case sizeof(uint8):
                {
                    // Perform one ordered byte write to the mapped device register.
                    WRITE_REGISTER_UCHAR(reinterpret_cast<volatile UCHAR*>(mapping), static_cast<UCHAR>(packet.Value));
                } break;
                case sizeof(uint16):
                {
                    // Perform one ordered word write to the mapped device register.
                    WRITE_REGISTER_USHORT(reinterpret_cast<volatile USHORT*>(mapping), static_cast<USHORT>(packet.Value));
                } break;
                case sizeof(uint32):
                {
                    // Perform one ordered dword write to the mapped device register.
                    WRITE_REGISTER_ULONG(reinterpret_cast<volatile ULONG*>(mapping), static_cast<ULONG>(packet.Value));
                } break;
#ifdef _WIN64
                case sizeof(uint64):
                {
                    WRITE_REGISTER_ULONG64(reinterpret_cast<volatile ULONG64*>(mapping), packet.Value);
                } break;
#endif
                default:
                {
                    // Release the mapping before rejecting an unsupported physical write width.
                    MmUnmapIoSpace(mapping, packet.Length);

                    return STATUS_INVALID_PARAMETER;
                }
            }
        } break;
        default:
        {
            // The physical mapping was already established, so an unsupported operation must release it before failing.
            MmUnmapIoSpace(mapping, packet.Length);

            return STATUS_INVALID_PARAMETER;
        }
    }

    // All validated operations converge here so the temporary mapping has one normal-success cleanup point.
    MmUnmapIoSpace(mapping, packet.Length);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::HandleMainboardChipDetectIoctl(PIRP irp, void* buffer, uint32 outputLength, uint64& information)
{
    // Detection enters several vendor configuration modes, so require read access before touching any shared port.
    information = 0;

    auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    if (outputLength < sizeof(uint32) || buffer == nullptr)
    {
        information = sizeof(uint32);

        return STATUS_BUFFER_TOO_SMALL;
    }

    if (g_SuperIOManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    const auto start     = getHighResolutionTimestamp();
    const auto chipCount = g_SuperIOManager->DetectChips();
    const auto elapsedNs = getElapsedNanoseconds(start);

    *static_cast<uint32*>(buffer) = chipCount;
    information                   = sizeof(uint32);

    DRIVER_LOG_INFO(
        "Mainboard chip detection complete. Found %u chip(s). Time: %llu ns (%llu us, %llu ms)\n",
        chipCount,
        static_cast<unsigned long long>(elapsedNs),
        static_cast<unsigned long long>(elapsedNs == 0 ? 0 : elapsedNs / 1'000),
        static_cast<unsigned long long>(elapsedNs == 0 ? 0 : elapsedNs / 1'000'000));

    UNREFERENCED_PARAMETER(elapsedNs);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::HandleEmbeddedControllerCommandIoctl(
    PIRP irp,
    void* buffer,
    uint32 inputLength,
    uint32 outputLength,
    uint64& information)
{
    // Validate the embedded-controller command packet before entering the serialized firmware handshake.
    information = 0;

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(EmbeddedControllerCommandPacket)
     || outputLength < sizeof(EmbeddedControllerCommandPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (g_SuperIOManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    auto packet = static_cast<EmbeddedControllerCommandPacket*>(buffer);

    if (packet->Operation != EmbeddedControllerCommandOperation::Read
     && packet->Operation != EmbeddedControllerCommandOperation::Write)
    {
        return STATUS_INVALID_PARAMETER;
    }

    const ACCESS_MASK requiredAccess = packet->Operation == EmbeddedControllerCommandOperation::Write
                                    ? FILE_WRITE_ACCESS
                                    : FILE_READ_ACCESS;

    auto status = DriverAccessPolicy::ValidateIoctlAccess(irp, requiredAccess);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = g_SuperIOManager->AccessEmbeddedControllerCommand(*packet);

    if (NT_SUCCESS(status))
    {
        information = sizeof(EmbeddedControllerCommandPacket);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS Device::HandleMainboardChipIdentifyIoctl(PIRP irp, void* buffer, uint32 outputLength, uint64& information)
{
    information = 0;

    // Identification is read-only, but the manager still owns buffer sizing and snapshot consistency.
    auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    if (g_SuperIOManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    return g_SuperIOManager->GetChipInfosSnapshot(buffer, outputLength, information);
}

/// <inheritdoc/>
NTSTATUS Device::HandleMainboardChipRegisterAccessIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    // Derive the required handle permission from the requested direction before resolving the stable chip index.
    information = 0;

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(MainboardChipRegisterAccessPacket)
     || outputLength < sizeof(MainboardChipRegisterAccessPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (g_SuperIOManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    auto packet = static_cast<MainboardChipRegisterAccessPacket*>(buffer);

    const ACCESS_MASK requiredAccess = packet->Operation == MainboardChipRegisterOperation::Write
                                    ? FILE_WRITE_ACCESS
                                    : FILE_READ_ACCESS;

    auto status = DriverAccessPolicy::ValidateIoctlAccess(irp, requiredAccess);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = g_SuperIOManager->AccessRegister(*packet);

    if (NT_SUCCESS(status))
    {
        information = sizeof(MainboardChipRegisterAccessPacket);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS Device::HandleMainboardChipConfigurationReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    // Configuration reads temporarily unlock a Super I/O chip; the manager validates the mode and restores its LDN.
    information = 0;

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(MainboardChipConfigurationReadPacket)
     || outputLength < sizeof(MainboardChipConfigurationReadPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (g_SuperIOManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    auto status = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (NT_SUCCESS(status))
    {
        status = g_SuperIOManager->ReadConfiguration(*static_cast<MainboardChipConfigurationReadPacket*>(buffer));
    }

    if (NT_SUCCESS(status))
    {
        information = sizeof(MainboardChipConfigurationReadPacket);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS Device::HandleMainboardChipConfigurationControlIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    // This operation can clear a hardware decode lock, so require write access before live identity verification.
    information = 0;

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(MainboardChipConfigurationControlPacket)
     || outputLength < sizeof(MainboardChipConfigurationControlPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (g_SuperIOManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    auto status = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_WRITE_ACCESS);

    if (NT_SUCCESS(status))
    {
        status = g_SuperIOManager->ControlConfiguration(*static_cast<MainboardChipConfigurationControlPacket*>(buffer));
    }

    if (NT_SUCCESS(status))
    {
        information = sizeof(MainboardChipConfigurationControlPacket);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS Device::HandleMainboardChipRegisterTransportIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    // User-mode transport coordinates are proposals only; SuperIOManager rebuilds them from live configuration data.
    information = 0;

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(MainboardChipTransportRegistrationPacket)
     || outputLength < sizeof(MainboardChipTransportRegistrationPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (g_SuperIOManager == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    auto status = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (NT_SUCCESS(status))
    {
        status = g_SuperIOManager->RegisterTransport(*static_cast<MainboardChipTransportRegistrationPacket*>(buffer));
    }

    if (NT_SUCCESS(status))
    {
        information = sizeof(MainboardChipTransportRegistrationPacket);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS Device::PciConfigRead(ULONG pciAddress, ULONG offset, void* data, uint32 length)
{
    // Decode the packed BDF into the HAL bus/slot representation used for configuration-space access.
    if (length == 0)
    {
        return STATUS_INVALID_PARAMETER_4;
    }

    PCI_SLOT_NUMBER slot       = { 0 };
    slot.u.bits.DeviceNumber   = PciGetDev(pciAddress);
    slot.u.bits.FunctionNumber = PciGetFunc(pciAddress);

    auto busNumber = PciGetBus(pciAddress);

#pragma warning(push)
#pragma warning(disable: 4996)
    // Read only the validated PCI configuration slice and require the HAL to return the complete requested width.
    auto bytesRead = HalGetBusDataByOffset(BUS_DATA_TYPE::PCIConfiguration, busNumber, slot.u.AsULONG, data, offset, length);
#pragma warning(pop)

    if (bytesRead == 0)
    {
        // PCI bus does not exist
        return STATUS_NOT_FOUND;
    }
    else if (length != 2 && bytesRead == 2)
    {
        // PCI device does not exist
        return STATUS_DEVICE_DOES_NOT_EXIST;
    }
    else if (length != bytesRead)
    {
        // PCI read error
        return STATUS_UNSUCCESSFUL;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::PciConfigWrite(ULONG pciAddress, ULONG offset, void* data, uint32 length)
{
    if (length == 0)
    {
        return STATUS_INVALID_PARAMETER_4;
    }

    PCI_SLOT_NUMBER slot       = { 0 };
    slot.u.bits.DeviceNumber   = PciGetDev(pciAddress);
    slot.u.bits.FunctionNumber = PciGetFunc(pciAddress);

    auto busNumber = PciGetBus(pciAddress);

#pragma warning(push)
#pragma warning(disable: 4996)
    // Write only the policy-approved PCI configuration slice and verify that the HAL accepted the complete width.
    auto bytesWritten = HalSetBusDataByOffset(BUS_DATA_TYPE::PCIConfiguration, busNumber, slot.u.AsULONG, data, offset, length);
#pragma warning(pop)

    if (bytesWritten != length)
    {
        // PCI write error
        return STATUS_UNSUCCESSFUL;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::ReadIoPort(void* inBuffer, uint32 inBufferSize, void* outBuffer, uint32 outBufferSize)
{
    // Validate port width and policy before issuing the architecture-specific I/O instruction.
    if (inBuffer == nullptr || inBufferSize < sizeof(uint32))
    {
        return STATUS_INVALID_PARAMETER_1;
    }

    if (outBuffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER_3;
    }

    uint32 port = *static_cast<uint32*>(inBuffer);

    if (outBufferSize != sizeof(uint8)
     && outBufferSize != sizeof(uint16)
     && outBufferSize != sizeof(uint32))
    {
        return STATUS_INVALID_PARAMETER_4;
    }

    if (!HardwareAccessPorts::IsSafeIoPortRange(port, outBufferSize))
    {
        return STATUS_ACCESS_DENIED;
    }

    // Select the width-matched port instruction; the output buffer size is the legacy IOCTL's transfer-width field.
    switch (outBufferSize)
    {
        case sizeof(uint8):
        {
            // Issue an 8-bit IN instruction against the validated I/O port.
            *static_cast<uint8*>(outBuffer) = READ_PORT_UCHAR(reinterpret_cast<PUCHAR>(static_cast<ULONG_PTR>(port)));
        } break;
        case sizeof(uint16):
        {
            // Issue a 16-bit IN instruction against the validated I/O port.
            *static_cast<uint16*>(outBuffer) = READ_PORT_USHORT(reinterpret_cast<PUSHORT>(static_cast<ULONG_PTR>(port)));
        } break;
        case sizeof(uint32):
        {
            // Issue a 32-bit IN instruction against the validated I/O port.
            *static_cast<uint32*>(outBuffer) = READ_PORT_ULONG(reinterpret_cast<PULONG>(static_cast<ULONG_PTR>(port)));
        } break;
        default:
            return STATUS_INVALID_PARAMETER_4;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::WriteIoPort(void* inBuffer, uint32 inBufferSize, void* outBuffer, uint32 outBufferSize)
{
    // Validate port width and policy before issuing the architecture-specific I/O instruction.
    UNREFERENCED_PARAMETER(outBuffer);

    if (inBuffer == nullptr || inBufferSize < sizeof(WriteIoPortInput))
    {
        return STATUS_INVALID_PARAMETER_1;
    }

    auto param = static_cast<WriteIoPortInput*>(inBuffer);

    if (outBufferSize != sizeof(uint8)
     && outBufferSize != sizeof(uint16)
     && outBufferSize != sizeof(uint32))
    {
        return STATUS_INVALID_PARAMETER_4;
    }

    if (!HardwareAccessPorts::IsSafeIoPortRange(param->PortNumber, outBufferSize))
    {
        return STATUS_ACCESS_DENIED;
    }

    // Match the write instruction to the validated width so no part of the union is interpreted with another size.
    switch (outBufferSize)
    {
        case sizeof(uint8):
        {
            // Issue an 8-bit OUT instruction against the validated I/O port.
            WRITE_PORT_UCHAR(reinterpret_cast<PUCHAR>(static_cast<ULONG_PTR>(param->PortNumber)), param->Value8);
        } break;
        case sizeof(uint16):
        {
            // Issue a 16-bit OUT instruction against the validated I/O port.
            WRITE_PORT_USHORT(reinterpret_cast<PUSHORT>(static_cast<ULONG_PTR>(param->PortNumber)), param->Value16);
        } break;
        case sizeof(uint32):
        {
            // Issue a 32-bit OUT instruction against the validated I/O port.
            WRITE_PORT_ULONG(reinterpret_cast<PULONG>(static_cast<ULONG_PTR>(param->PortNumber)), param->Value32);
        } break;
        default:
            return STATUS_INVALID_PARAMETER_4;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS Device::FindPciDeviceByID(uint32& pciAddress, uint16 vendorID, uint16 deviceID, uint8 index)
{
    // Enumerate matching vendor/device functions in BDF order so index selects a deterministic occurrence.
    DWORD bus           = 0;
    DWORD dev           = 0;
    DWORD func          = 0;
    DWORD count         = 0;
    uint32 id           = 0;
    bool  multiFuncFlag = false;
    uint8 type          = 0;

    if (vendorID == 0xFFFF)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Scan the complete PCI bus range because firmware may place the requested bridge outside the usual low buses.
    for (bus = 0; bus <= MaximumBusNumber; ++bus)
    {
        // Scan every PCI device and function until the requested vendor/device occurrence is found.
        for (dev = 0; dev < DeviceCount; ++dev)
        {
            multiFuncFlag = false;

            // Inspect each function belonging to the current PCI device number.
            for (func = 0; func < FunctionCount; ++func)
            {
                if (!multiFuncFlag && func > 0)
                {
                    break;
                }

                pciAddress = PciBusDevFunc(bus, dev, func);

                // Read the vendor/device tuple to test this PCI function against the requested identity.
                if (NT_SUCCESS(ReadPciConfigUInt32(pciAddress, VendorIDOffset, id)))
                {
                    if (func == 0) // Function zero exposes the multifunction bit for the complete PCI device.
                    {
                        // Read function zero's header type to decide whether functions one through seven can exist.
                        if (NT_SUCCESS(ReadPciConfigUInt8(pciAddress, HeaderTypeOffset, type)))
                        {
                            if ((type & 0x80) != 0)
                            {
                                multiFuncFlag = true;
                            }
                        }
                    }

                    if (id == (vendorID | (static_cast<DWORD>(deviceID) << 16)))
                    {
                        if (count == index)
                        {
                            return STATUS_SUCCESS;
                        }

                        ++count;
                        continue;
                    }
                }
            }
        }
    }

    return STATUS_NOT_FOUND;
}

/// <inheritdoc/>
NTSTATUS Device::FindPciDeviceByClass(uint32& pciAddress, uint8 baseClass, uint8 subClass, uint8 programIf, uint8 index)
{
    // Enumerate class-code matches in BDF order while respecting each function-zero multifunction bit.
    DWORD bus           = 0;
    DWORD dev           = 0;
    DWORD func          = 0;
    DWORD count         = 0;
    DWORD conf[3]       = { 0 };
    bool  multiFuncFlag = false;
    uint8 type          = 0;

    // Scan the complete PCI bus range because firmware may place the requested bridge outside the usual low buses.
    for (bus = 0; bus <= MaximumBusNumber; ++bus)
    {
        // Scan every PCI device and function until the requested class occurrence is found.
        for (dev = 0; dev < DeviceCount; ++dev)
        {
            multiFuncFlag = false;

            // Inspect each function of the current PCI device for the requested class tuple.
            for (func = 0; func < FunctionCount; ++func)
            {
                if (!multiFuncFlag && func > 0)
                {
                    break;
                }

                pciAddress = PciBusDevFunc(bus, dev, func);

                // Read identity and class-code dwords together for the current PCI function.
                if (NT_SUCCESS(PciConfigRead(pciAddress, VendorIDOffset, conf, sizeof(conf))))
                {
                    if (func == 0) // Function zero exposes the multifunction bit for the complete PCI device.
                    {
                        // Read function zero's header type to determine whether the remaining functions are valid.
                        if (NT_SUCCESS(ReadPciConfigUInt8(pciAddress, HeaderTypeOffset, type)))
                        {
                            if ((type & 0x80) != 0)
                            {
                                multiFuncFlag = true;
                            }
                        }
                    }

                    const auto expectedClass = (static_cast<DWORD>(baseClass) << 24) | (static_cast<DWORD>(subClass) << 16) | (static_cast<DWORD>(programIf) << 8);

                    if ((conf[2] & 0xFFFFFF00) == expectedClass)
                    {
                        if (count == index)
                        {
                            return STATUS_SUCCESS;
                        }

                        ++count;
                        continue;
                    }
                }
            }
        }
    }

    return STATUS_NOT_FOUND;
}

/// <inheritdoc/>
NTSTATUS Device::HandleSmbGetIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    // Validate controller index, transfer length, and packet direction before resolving the SMBus backend.
    constexpr uint32 HeaderSize = offsetof(SMBusTransferPacket, Data);

    information = 0;

    auto status = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // METHOD_BUFFERED reuses one packet for the request and response, so reserve the complete output ABI.
    if (inputLength < HeaderSize || outputLength < sizeof(SMBusTransferPacket))
    {
        information = sizeof(SMBusTransferPacket);

        return STATUS_BUFFER_TOO_SMALL;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    auto& packet = *static_cast<SMBusTransferPacket*>(buffer);

    if (packet.Length == 0 || packet.Length > SMBUS_TRANSFER_MAX_LENGTH)
    {
        return STATUS_INVALID_BUFFER_SIZE;
    }

    if (g_SMBusManager == nullptr)
    {
        return STATUS_DEVICE_DOES_NOT_EXIST;
    }

    // Resolve the controller after validating the packet's payload length.
    auto* smbus = g_SMBusManager->GetSMBus(packet.Index);

    if (smbus == nullptr || !smbus->Interface)
    {
        return STATUS_NOT_FOUND;
    }

    // Resolves CodeQL's complexity warning.
    const bool receiveByte            = packet.AccessKind == SMBusTransferAccessKind::ReceiveByte;
    const bool validAccessKind        = receiveByte || packet.AccessKind == SMBusTransferAccessKind::Default;
    const bool validAddressAndCommand = packet.Address <= I2C_SMBUS_ADDRESS_MAX && packet.Command <= I2C_SMBUS_COMMAND_MAX;
    const bool noFlags                = packet.Flags == SMBusTransferFlags::None;

    // Receive Byte reads one byte with no command phase. Its command field must be zero.
    const bool validReceiveByte = !receiveByte || (packet.Length == sizeof(uint8) && packet.Command == 0 && noFlags);
    const bool validFlags       = noFlags || (packet.Length == sizeof(uint16) && packet.Flags == SMBusTransferFlags::WordSwap);

    if (!validAccessKind || !validAddressAndCommand || !validReceiveByte || !validFlags)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // The packet's access kind distinguishes Receive Byte from a register read.
    switch (packet.Length)
    {
        case sizeof(uint8):
        {
            uint8 value = 0;

            status = receiveByte
                ? smbus->Interface->i2c_smbus_read_byte(packet.Address, value)
                : smbus->Interface->i2c_smbus_read_byte_data(packet.Address, packet.Command, value);

            if (!NT_SUCCESS(status))
            {
                DRIVER_LOG_TRACE("Failed to read a byte from SMBus device %s. Status: 0x%08X\n", smbus->Identification.Descriptor.Name, status);

                return status;
            }

            packet.Length = sizeof(value);
            status        = kernel_memcpy_s(packet.Data, sizeof(packet.Data), &value, sizeof(value));

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            information = HeaderSize + packet.Length;

            return STATUS_SUCCESS;
        }
        case sizeof(uint16):
        {
            return ReadSmbusWordData(*smbus, packet, information);
        }
        default:
        {
            // Never pass a block length larger than the inline response buffer to the controller.
            if (packet.Length > constArraySize(packet.Data))
            {
                DRIVER_LOG_ERROR("Invalid SMBus transfer length: %u\n", packet.Length);

                return STATUS_INVALID_BUFFER_SIZE;
            }

            status = smbus->Interface->i2c_smbus_read_block_data(packet.Address, packet.Command, static_cast<uint8>(packet.Length), packet.Data);

            if (!NT_SUCCESS(status))
            {
                DRIVER_LOG_TRACE("Failed to read block data from SMBus device %s. Status: 0x%08X\n", smbus->Identification.Descriptor.Name, status);

                return status;
            }

            information = HeaderSize + packet.Length;

            return STATUS_SUCCESS;
        }
    }
}

/// <inheritdoc/>
NTSTATUS Device::HandleSmbSetIoctl(PIRP irp, void* buffer, uint32 inputLength, uint64& information)
{
    // Validate controller index, transfer length, and packet direction before resolving the SMBus backend.
    constexpr ULONG HeaderSize = offsetof(SMBusTransferPacket, Data);

    information = 0;

    auto status = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_WRITE_ACCESS);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (inputLength < HeaderSize)
    {
        information = sizeof(SMBusTransferPacket);

        return STATUS_BUFFER_TOO_SMALL;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    auto& packet = *static_cast<SMBusTransferPacket*>(buffer);

    if (packet.Length == 0 || packet.Length > SMBUS_TRANSFER_MAX_LENGTH)
    {
        return STATUS_INVALID_BUFFER_SIZE;
    }

    // The buffered request must contain every byte that a write or process call sends to the bus.
    if (inputLength < HeaderSize + packet.Length)
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if ((packet.AccessKind != SMBusTransferAccessKind::Default
      && packet.AccessKind != SMBusTransferAccessKind::ProcessCallRead)
     || packet.Address > I2C_SMBUS_ADDRESS_MAX
     || packet.Command > I2C_SMBUS_COMMAND_MAX)
    {
        return STATUS_INVALID_DEVICE_REQUEST;
    }

    const auto isProcessCall = packet.AccessKind == SMBusTransferAccessKind::ProcessCallRead;

    if ((isProcessCall
      && (packet.Length != sizeof(uint16) || packet.Flags != SMBusTransferFlags::None))
     || (!isProcessCall
      && packet.Flags != SMBusTransferFlags::None
      && (packet.Length != sizeof(uint16) || packet.Flags != SMBusTransferFlags::WordSwap)))
    {
        return STATUS_INVALID_PARAMETER;
    }

    // A process call also transmits a request word, so it must pass the same write policy gate.
    if (!DriverAccessPolicy::IsSupportedSmbusWrite(packet))
    {
        return STATUS_ACCESS_DENIED;
    }

    if (g_SMBusManager == nullptr)
    {
        return STATUS_DEVICE_DOES_NOT_EXIST;
    }

    auto* smbus = g_SMBusManager->GetSMBus(packet.Index);

    if (smbus == nullptr || !smbus->Interface)
    {
        return STATUS_NOT_FOUND;
    }

    // Dispatch the combined write/read protocol separately from ordinary width-specific writes.
    if (isProcessCall)
    {
        uint16 value = 0;

        status = kernel_memcpy_s(&value, sizeof(value), packet.Data, sizeof(value));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        return smbus->Interface->i2c_smbus_proc_call(
            packet.Address,
            I2C_SMBUS_READ,
            packet.Command,
            value);
    }

    // Only ordinary writes reach this switch; the word-swap flag affects the 16-bit transaction alone.
    switch (packet.Length)
    {
        case sizeof(uint8):
        {
            return smbus->Interface->i2c_smbus_write_byte_data(packet.Address, packet.Command, packet.Data[0]);
        }
        case sizeof(uint16):
        {
            uint16 value = 0;

            status = kernel_memcpy_s(&value, sizeof(value), packet.Data, sizeof(value));

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (hasFlag(packet.Flags, SMBusTransferFlags::WordSwap))
            {
                return smbus->Interface->i2c_smbus_write_word_data_swapped(packet.Address, packet.Command, value);
            }
            else
            {
                return smbus->Interface->i2c_smbus_write_word_data(packet.Address, packet.Command, value);
            }
        }
        default:
        {
            if (packet.Length > constArraySize(packet.Data))
            {
                DRIVER_LOG_ERROR("Invalid SMBus transfer length: %u\n", packet.Length);

                return STATUS_INVALID_BUFFER_SIZE;
            }

            return smbus->Interface->i2c_smbus_write_block_data(packet.Address, packet.Command, static_cast<uint8>(packet.Length), packet.Data);
        }
    }
}
