// SPDX-License-Identifier: MPL-2.0

#include <ntifs.h>

#include <GPU/AmdGPUAccess.h>
#include <GPU/AmdCedarGpuTelemetry.h>
#include <GPU/AmdGpuMemoryTemperature.h>

#include <AccessPolicy.h>
#include <Device.h>
#include <IOCTL.h>
#include <PciVendorIdentifiers.h>

using namespace PciConfiguration;
using namespace AmdGpuMemoryTemperature;

namespace
{
    /// <summary>
    /// Acquires the passive-level mutex that protects one complete SMU transaction.
    /// </summary>
    /// <param name="mutex">The initialized kernel mutex to acquire.</param>
    void AcquireMutex(KMUTEX& mutex)
    {
        // Wait indefinitely because the caller performs a short, non-cancelable hardware transaction.
        const auto status = KeWaitForSingleObject(&mutex, Executive, KernelMode, FALSE, nullptr);

        NT_ASSERT(NT_SUCCESS(status));
        UNREFERENCED_PARAMETER(status);
    }

    /// <summary>
    /// Releases the SMU transaction mutex after all mappings and mailbox state are restored.
    /// </summary>
    /// <param name="mutex">The acquired kernel mutex to release.</param>
    void ReleaseMutex(KMUTEX& mutex)
    {
        // Do not immediately reschedule solely because another waiter became ready.
        KeReleaseMutex(&mutex, FALSE);
    }

    /// <summary>
    /// Reads one ordered 32-bit register from a mapped adapter subwindow.
    /// </summary>
    /// <param name="mapping">The beginning of the mapped subwindow.</param>
    /// <param name="mappingBase">The GPU register offset represented by the mapping.</param>
    /// <param name="offset">The absolute GPU register offset to read.</param>
    /// <returns>The 32-bit register value returned by the adapter.</returns>
    uint32 ReadRegister(void* mapping, uint32 mappingBase, uint32 offset)
    {
        auto bytes = static_cast<uint8*>(mapping);

        // READ_REGISTER_ULONG preserves the ordering required for memory-mapped device registers.
        return READ_REGISTER_ULONG(reinterpret_cast<volatile ULONG*>(bytes + offset - mappingBase));
    }

    /// <summary>
    /// Writes one ordered 32-bit register in a mapped adapter subwindow.
    /// </summary>
    /// <param name="mapping">The beginning of the mapped subwindow.</param>
    /// <param name="mappingBase">The GPU register offset represented by the mapping.</param>
    /// <param name="offset">The absolute GPU register offset to write.</param>
    /// <param name="value">The complete 32-bit register value to publish.</param>
    void WriteRegister(void* mapping, uint32 mappingBase, uint32 offset, uint32 value)
    {
        auto bytes = static_cast<uint8*>(mapping);

        // WRITE_REGISTER_ULONG publishes the MMIO write with the WDK's required device ordering.
        WRITE_REGISTER_ULONG(reinterpret_cast<volatile ULONG*>(bytes + offset - mappingBase), value);
    }

    /// <summary>
    /// Determines whether an unsigned physical-address addition would overflow.
    /// </summary>
    /// <param name="first">The first used by the operation.</param>
    /// <param name="second">The second used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool AddOverflows(uint64 first, uint64 second)
    {
        return second > MAXULONGLONG - first;
    }

    /// <summary>
    /// Checks the PCI power-management capability for the D0 state.
    /// </summary>
    /// <param name="pciAddress">The packed bus/device/function address.</param>
    /// <returns>The D0 check result or the PCI configuration read error.</returns>
    NTSTATUS ValidatePciD0(uint32 pciAddress)
    {
        uint16 pciStatus = 0;
        auto status = Device::ReadPciConfigUInt16(pciAddress, FIELD_OFFSET(PCI_COMMON_CONFIG, Status), pciStatus);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((pciStatus & PCI_STATUS_CAPABILITIES_LIST) == 0)
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint8 headerType = 0;
        status = Device::ReadPciConfigUInt8(pciAddress, HeaderTypeOffset, headerType);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((headerType & ~PCI_MULTIFUNCTION) != PCI_DEVICE_TYPE)
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint8 offset = 0;
        status = Device::ReadPciConfigUInt8(pciAddress, FIELD_OFFSET(PCI_COMMON_CONFIG, u.type0.CapabilitiesPtr), offset);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        constexpr uint32 alignment = sizeof(uint32);
        const     uint32 maximumCapabilities = (sizeof(PCI_COMMON_CONFIG) - PCI_COMMON_HDR_LENGTH) / alignment;

        // Read the linked capability headers within conventional PCI configuration space.
        for (uint32 index = 0; index < maximumCapabilities && offset != 0; ++index)
        {
            if (offset < PCI_COMMON_HDR_LENGTH || (offset & (alignment - 1)) != 0)
            {
                return STATUS_DEVICE_CONFIGURATION_ERROR;
            }

            PCI_CAPABILITIES_HEADER capability {};
            status = Device::PciConfigRead(pciAddress, offset, &capability, sizeof(capability));

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (capability.CapabilityID == PCI_CAPABILITY_ID_POWER_MANAGEMENT)
            {
                if (offset > sizeof(PCI_COMMON_CONFIG) - sizeof(PCI_PM_CAPABILITY))
                {
                    return STATUS_DEVICE_CONFIGURATION_ERROR;
                }

                PCI_PM_CAPABILITY power {};
                status = Device::PciConfigRead(pciAddress, offset, &power, sizeof(power));

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                constexpr uint16 pciD0 = 0;

                return power.PMCSR.ControlStatus.PowerState == pciD0
                     ? STATUS_SUCCESS
                     : STATUS_DEVICE_NOT_READY;
            }

            offset = capability.Next;
        }

        return STATUS_NOT_SUPPORTED;
    }
}

/// <inheritdoc/>
KMUTEX AmdGPUAccess::s_accessMutex;

/// <inheritdoc/>
void AmdGPUAccess::Initialize()
{
    // AMD SMU mailboxes and their aperture metadata are shared per adapter, so accesses are globally serialized.
    KeInitializeMutex(&s_accessMutex, 0);
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::HandleMemoryTemperatureReadIoctl(
    PIRP irp,
    void* buffer,
    uint32 inputLength,
    uint32 outputLength,
    uint64& information)
{
    // Validate the fixed ABI and read permission before resolving PCI identity or mapping GPU memory.
    information = 0;

    auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(AmdGpuMemoryTemperaturePacket)
     || outputLength < sizeof(AmdGpuMemoryTemperaturePacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    auto packet = static_cast<AmdGpuMemoryTemperaturePacket*>(buffer);

    if (packet->Size < sizeof(AmdGpuMemoryTemperaturePacket)
     || packet->Version != GPU_ACCESS_VERSION
     || packet->Segment != 0
     || packet->Device >= DeviceCount
     || packet->Function >= FunctionCount)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Clear every output field so failures cannot return caller-supplied bytes as trusted sensor results.
    packet->TableVersion = 0;
    packet->Family       = 0;
    packet->SensorCount  = 0;
    RtlZeroMemory(packet->TemperatureRawValues, sizeof(packet->TemperatureRawValues));

    const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);

    // Keep mailbox discovery, aperture translation, and telemetry-table copying in one serialized transaction.
    AcquireMutex(s_accessMutex);
    const auto status = ReadMemoryTemperatures(pciAddress, *packet);
    ReleaseMutex(s_accessMutex);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    information = sizeof(AmdGpuMemoryTemperaturePacket);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::HandleCedarTelemetryReadIoctl(
    PIRP irp,
    void* buffer,
    uint32 inputLength,
    uint32 outputLength,
    uint64& information)
{
    information = 0;

    if (KeGetCurrentIrql() != PASSIVE_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(AmdCedarGpuTelemetryPacket)
     || outputLength < sizeof(AmdCedarGpuTelemetryPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    auto packet = static_cast<AmdCedarGpuTelemetryPacket*>(buffer);

    if (packet->Size < sizeof(AmdCedarGpuTelemetryPacket) || packet->Version != GPU_ACCESS_VERSION
     || packet->Segment != 0 || packet->Device >= DeviceCount || packet->Function >= FunctionCount
     || packet->Reserved0 != 0 || packet->Reserved1 != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);

    AcquireMutex(s_accessMutex);
    const auto status = ReadCedarTelemetry(pciAddress, *packet);
    ReleaseMutex(s_accessMutex);

    if (NT_SUCCESS(status))
    {
        information = sizeof(AmdCedarGpuTelemetryPacket);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::ReadBarAddress(uint32 pciAddress, uint32 offset, uint64& address)
{
    // Decode only memory BAR forms; an I/O BAR cannot contain the MMIO windows used by this reader.
    address = 0;

    uint32 low    = 0;

    // Read the BAR's low dword, including the address-width and address-space attributes.
    auto   status = Device::ReadPciConfigUInt32(pciAddress, offset, low);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((low & PciBarIoSpace) != 0)
    {
        return STATUS_NOT_SUPPORTED;
    }

    // Combine the high dword only for a 64-bit BAR and strip the standard low attribute bits.
    switch (low & PciBarTypeMask)
    {
        case PciBarType32:
        {
            address = low & 0xFFFFFFF0ull;
        } break;
        case PciBarType64:
        {
            uint32 high = 0;

            // A 64-bit BAR stores its upper address bits in the following configuration dword.
            status = Device::ReadPciConfigUInt32(pciAddress, offset + sizeof(uint32), high);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            address = (static_cast<uint64>(high) << 32)
                    | (low & 0xFFFFFFF0ull);
        } break;
        default:
            return STATUS_NOT_SUPPORTED;
    }

    return address != 0
         ? STATUS_SUCCESS
         : STATUS_DEVICE_CONFIGURATION_ERROR;
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::ValidateGpuIdentity(uint32 pciAddress, bool cedar, uint16& deviceID)
{
    deviceID = 0;
    uint32 vendorDevice = 0;

    // Read vendor and device identifiers in one PCI transaction before using any AMD-specific register layout.
    auto   status       = Device::ReadPciConfigUInt32(pciAddress, PciVendorIDOffset, vendorDevice);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (static_cast<uint16>(vendorDevice & 0xFFFF) != PciVendorIdentifiers::AtiVendorID)
    {
        return STATUS_NOT_SUPPORTED;
    }

    deviceID = static_cast<uint16>(vendorDevice >> 16);

    if (cedar ? deviceID != AmdCedarGpuTelemetry::CedarDeviceID : !IsSupportedDevice(deviceID))
    {
        return STATUS_NOT_SUPPORTED;
    }

    uint32 classRevision = 0;

    // Reject non-display functions even when their vendor/device identifiers resemble a supported adapter.
    status = Device::ReadPciConfigUInt32(pciAddress, PciClassOffset, classRevision);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (static_cast<uint8>(classRevision >> 24) != PciDisplayBaseClass)
    {
        return STATUS_NOT_SUPPORTED;
    }

    uint16 command = 0;

    // The command register indicates whether the adapter decodes memory accesses.
    status = Device::ReadPciConfigUInt16(pciAddress, PciCommandOffset, command);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((command & PciCommandMemory) == 0)
    {
        return STATUS_DEVICE_NOT_READY;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::ResolveGpu(uint32 pciAddress, uint16& deviceID, uint64& vramBar, uint64& registerBar)
{
    vramBar     = 0;
    registerBar = 0;

    auto status = ValidateGpuIdentity(pciAddress, false, deviceID);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // The telemetry address is GPU-virtual within the VRAM aperture; both VRAM and register BARs are required.
    status = ReadBarAddress(pciAddress, PciVramBarOffset, vramBar);

    return NT_SUCCESS(status)
         ? ReadBarAddress(pciAddress, PciRegisterBarOffset, registerBar)
         : status;
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::SendMessage(
    void* mailboxMapping,
    bool alternateMailbox,
    uint32 message,
    bool hasArgument,
    uint32& argument)
{
    // Select the primary or alternate SMU register triplet without changing the mailbox handshake itself.
    if (mailboxMapping == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    const auto result = AmdGpuMemoryTemperature::SendMessage(
        [mailboxMapping](uint32_t offset)
        {
            return ReadRegister(mailboxMapping, MailboxMappingBase, offset);
        },
        [mailboxMapping](uint32_t offset, uint32_t value)
        {
            WriteRegister(mailboxMapping, MailboxMappingBase, offset, value);
        },
        [](uint32_t microseconds)
        {
            KeStallExecutionProcessor(microseconds);
        },
        alternateMailbox, message, hasArgument, argument);

    switch (result)
    {
        case MessageResult::Success: return STATUS_SUCCESS;
        case MessageResult::Timeout: return STATUS_IO_TIMEOUT;
        default:                     return STATUS_DEVICE_PROTOCOL_ERROR;
    }
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::ReadMemoryTemperatures(uint32 pciAddress, AmdGpuMemoryTemperaturePacket& packet)
{
    // Resolve trusted BARs from the target BDF before deriving any mailbox or telemetry addresses.
    uint16 deviceID    = 0;
    uint64 vramBar     = 0;
    uint64 registerBar = 0;

    auto status = ResolveGpu(pciAddress, deviceID, vramBar, registerBar);

    if (!NT_SUCCESS(status)
     || AddOverflows(registerBar, MailboxMappingBase)
     || AddOverflows(registerBar, ApertureMappingBase))
    {
        return NT_SUCCESS(status)
             ? STATUS_INTEGER_OVERFLOW
             : status;
    }

    PHYSICAL_ADDRESS mailboxAddress = { 0 };
    mailboxAddress.QuadPart = static_cast<LONGLONG>(registerBar + MailboxMappingBase);

    // Map only the register-BAR subwindow that contains the two SMU mailbox triplets.
    auto mailboxMapping = MmMapIoSpace(mailboxAddress, MailboxMappingSize, MmNonCached);

    if (mailboxMapping == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Confirm basic SMU responsiveness, then ask the alternate mailbox for the telemetry table version.
    uint32 smuVersion = 0;
    status = SendMessage(mailboxMapping, false, 2, false, smuVersion);

    uint32 tableVersion = 0;

    if (NT_SUCCESS(status))
    {
        status = SendMessage(mailboxMapping, true, GetTableVersionMessage(deviceID), false, tableVersion);
    }

    // Reject unknown revisions before issuing the refresh command; both platforms use this exact layout allowlist.
    TableLayout layout {};

    if (NT_SUCCESS(status) && !TryGetLayout(tableVersion, layout))
    {
        status = STATUS_NOT_SUPPORTED;
    }

    const auto family = layout.Family;

    uint32 tableAddressHigh = 0;
    uint32 tableAddressLow  = 0;

    if (NT_SUCCESS(status))
    {
        // Firmware returns the high and low halves of the GPU-visible table address through separate messages.
        status = SendMessage(mailboxMapping, true, 7, false, tableAddressHigh);
    }

    if (NT_SUCCESS(status))
    {
        status = SendMessage(mailboxMapping, true, 8, false, tableAddressLow);
    }

    if (NT_SUCCESS(status))
    {
        // Request a fresh telemetry-table update; the command argument changed between table families.
        uint32 updateArgument = family <= 6 ? 5 : 4;

        status = SendMessage(mailboxMapping, true, 9, true, updateArgument);
    }

    // Release the mailbox mapping once all firmware commands have completed.
    MmUnmapIoSpace(mailboxMapping, MailboxMappingSize);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Combine the address only after both mailbox commands succeeded.
    const uint64 tableAddress =
        (static_cast<uint64>(tableAddressHigh) << 32)
      | tableAddressLow;

    if (tableAddress == 0)
    {
        return STATUS_DEVICE_DATA_ERROR;
    }

    PHYSICAL_ADDRESS apertureAddress = { 0 };
    apertureAddress.QuadPart = static_cast<LONGLONG>(registerBar + ApertureMappingBase);

    // Aperture registers translate the SMU's GPU address into an offset within the physical VRAM BAR.
    auto apertureMapping = MmMapIoSpace(apertureAddress, ApertureMappingSize, MmNonCached);

    if (apertureMapping == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    uint64 apertureStart = 0;
    uint64 apertureEnd   = 0;

    if (family == 4)
    {
        // Legacy firmware packs aperture start and end into one register with 16-MiB units.
        const auto aperture = ReadRegister(apertureMapping, ApertureMappingBase, ApertureLegacy);

        apertureStart = static_cast<uint64>(aperture & 0xFFFF) << 24;
        apertureEnd   = static_cast<uint64>(aperture >> 16) << 24;
    }
    else
    {
        // Modern families use separate 24-bit start/end registers, with moved offsets for family eight.
        const auto startRegister = family == 8 ? ApertureStarts[1] : ApertureStarts[0];
        const auto endRegister   = family == 8 ? ApertureEnds  [1] : ApertureEnds  [0];

        apertureStart = static_cast<uint64>(ReadRegister(apertureMapping, ApertureMappingBase, startRegister) & 0xFFFFFF) << 24;
        apertureEnd   = static_cast<uint64>(ReadRegister(apertureMapping, ApertureMappingBase, endRegister  ) & 0xFFFFFF) << 24;
    }

    // The aperture boundaries are copied locally, so their register mapping is no longer needed.
    MmUnmapIoSpace(apertureMapping, ApertureMappingSize);

    // Require the complete fixed telemetry mapping to lie inside the decoded VRAM aperture.
    uint64 tableOffset = 0;

    if (!TryGetTableOffset(apertureStart, apertureEnd, tableAddress, tableOffset))
    {
        return STATUS_DEVICE_DATA_ERROR;
    }

    // Convert the validated GPU-visible offset to its physical address inside VRAM BAR0.
    if (AddOverflows(vramBar, tableOffset))
    {
        return STATUS_INTEGER_OVERFLOW;
    }

    PHYSICAL_ADDRESS physicalTableAddress = { 0 };
    physicalTableAddress.QuadPart = static_cast<LONGLONG>(vramBar + tableOffset);

    // Map the small table prefix containing all supported temperature slots, not the entire VRAM aperture.
    auto tableMapping = MmMapIoSpace(physicalTableAddress, TableMappingSize, MmNonCached);

    if (tableMapping == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // The largest allowlisted table exposes 24 temperatures; reject a smaller packet at build time.
    static_assert(AmdGpuMemoryTemperature::SensorCount >= 24, "The packet cannot hold every supported AMD memory temperature.");

    // Copy raw firmware values unchanged; user mode owns scaling and can retain table-version context.
    for (uint32 index = 0; index < layout.Count; ++index)
    {
        packet.TemperatureRawValues[index] = ReadRegister(tableMapping, 0, layout.FirstOffset + layout.Stride * index);
    }

    // Release the VRAM mapping immediately after copying the allowlisted telemetry fields.
    MmUnmapIoSpace(tableMapping, TableMappingSize);

    packet.TableVersion = tableVersion;
    packet.Family       = family;
    packet.SensorCount  = layout.Count;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS AmdGPUAccess::ReadCedarTelemetry(uint32 pciAddress, AmdCedarGpuTelemetryPacket& packet)
{
    using namespace AmdCedarGpuTelemetry;

    uint16 deviceID    = 0;
    uint64 registerBar = 0;

    auto status = ValidateGpuIdentity(pciAddress, true, deviceID);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = ReadBarAddress(pciAddress, RegisterBarOffset, registerBar);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (registerBar > static_cast<uint64>(MAXLONGLONG) - RegisterWindowOffset - RegisterWindowSize)
    {
        return STATUS_INTEGER_OVERFLOW;
    }

    status = ValidatePciD0(pciAddress);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    PHYSICAL_ADDRESS address = { 0 };
    address.QuadPart = static_cast<LONGLONG>(registerBar + RegisterWindowOffset);

    auto mapping = MmMapIoSpaceEx(address, RegisterWindowSize, PAGE_READONLY | PAGE_NOCACHE);

    if (mapping == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    ReadTelemetry([mapping](uint32 offset)
    {
        return ReadRegister(mapping, RegisterWindowOffset, offset);
    }, packet);

    MmUnmapIoSpace(mapping, RegisterWindowSize);

    return STATUS_SUCCESS;
}
