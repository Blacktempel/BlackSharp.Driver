// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <new>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <linux/ipmi.h>
#include <poll.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <signal.h>
#include <strings.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "blacksharp_hw_uapi.h"
#include "../../Shared/CPU/AmdCommonHardware.h"
#include "../../Shared/CPU/AmdLegacyHardware.h"
#include "../../Shared/CPU/AmdSmuCommandPolicy.h"
#include "../../Shared/CPU/AmdThermalHardware.h"
#include "../../Shared/CPU/CpuIoctlPackets.h"
#include "../../Shared/Driver/DriverVersion.h"
#include "../../Shared/EmbeddedController/DellSmi.h"
#include "../../Shared/GPU/AmdGpuMemoryTemperature.h"
#include "../../Shared/GPU/AmdCedarGpuTelemetry.h"
#include "../../Shared/GPU/GpuIoctlPackets.h"
#include "../../Shared/GPU/NvidiaGpuHardware.h"
#include "../../Shared/GPU/NvidiaGpuMemoryTemperature.h"
#include "../../Shared/HardwareIoctlIdentifiers.h"
#include "../../Shared/IPMI/H13SRASpdProtocol.h"
#include "../../Shared/IPMI/IPMIPackets.h"
#include "../../Shared/PciVendorIdentifiers.h"
#include "../../Shared/HardwareAccessIoctlPackets.h"
#include "../../Shared/SMBus/SMBusIoctlPackets.h"
#include "../../Shared/SMBus/SMBusSkylakeIMCHardware.h"

#include "AmdLegacyBusCalibration.h"
#include "BackendContext.h"
#include "BlackSharpNativeHardware.h"
#include "DellSmiTransport.h"
#include "SkylakeImcTransport.h"

#if defined(__i386__) || defined(__x86_64__)
#include <cpuid.h>
#include <sys/io.h>
#include <x86intrin.h>
#endif

namespace
{
    #include "NativeHardwareTypes.inc"
    #include "NativeHardwareFileOperations.inc"
    #include "IPMIPlatformOperations.inc"
    #include "H13SRASpdPlatformOperations.inc"
    #include "SkylakeImcPlatformOperations.inc"
    #include "SmbusPlatformOperations.inc"
    #include "MainboardPlatformOperations.inc"
    #include "HardwareAccessPlatformOperations.inc"
    #include "CpuPlatformOperations.inc"
    #include "GpuPlatformOperations.inc"
    #include "AmdGpuPlatformOperations.inc"
}

/// <inheritdoc/>
extern "C" __attribute__((visibility("default")))
int blacksharp_backend_create(void** context, int* error)
{
    if (context != nullptr)
    {
        *context = nullptr;
    }

    if (error == nullptr)
    {
        return 0;
    }

    *error = 0;

    if (context == nullptr)
    {
        *error = EINVAL;

        return 0;
    }

    try
    {
        *context = new BackendContext();

        return 1;
    }
    catch (const std::bad_alloc&)
    {
        *error = ENOMEM;

        return 0;
    }
    catch (...)
    {
        *error = EIO;

        return 0;
    }
}

/// <inheritdoc/>
extern "C" __attribute__((visibility("default")))
int blacksharp_backend_control(
    void* context,
    std::uint32_t controlCode,
    const void* inputBuffer,
    std::uint32_t inputBufferSize,
    void* outputBuffer,
    std::uint32_t outputBufferSize,
    std::uint32_t* bytesReturned,
    int* error)
{
    if (bytesReturned == nullptr || error == nullptr)
    {
        return 0;
    }

    *bytesReturned = 0;
    *error         = 0;

    if (context == nullptr)
    {
        *error = EINVAL;

        return 0;
    }

    try
    {
        auto& backend = *static_cast<BackendContext*>(context);

        switch (controlCode)
        {
            case IoctlGetVersion:
            {
                if (outputBuffer == nullptr
                 || outputBufferSize < sizeof(DriverVersion))
                {
                    *error = ENOBUFS;

                    return 0;
                }

                const DriverVersion version {
                    BLACKSHARP_LINUX_NATIVE_VERSION_MAJOR,
                    BLACKSHARP_LINUX_NATIVE_VERSION_MINOR,
                    BLACKSHARP_LINUX_NATIVE_VERSION_PATCH
                };

                std::memcpy(outputBuffer, &version, sizeof(version));
                *bytesReturned = sizeof(version);

                return 1;
            }

            case IoctlHardwareAccess:
                return handle_hardware_access(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlIPMIRead:
                return handle_ipmi_read(inputBuffer, inputBufferSize, outputBuffer,
                    outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlIPMIH13SraSpdRead:
            case IoctlIPMIH13SraSpdThermalRead:
                return handle_h13sra_spd_read(controlCode == IoctlIPMIH13SraSpdThermalRead,
                    inputBuffer, inputBufferSize, outputBuffer,
                    outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlCpuAmdLegacyThermtripRead:
                return handle_amd_legacy_thermtrip(inputBuffer, inputBufferSize, outputBuffer,
                    outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlCpuAmdLegacyCstateRead:
                return handle_amd_legacy_cstate(inputBuffer, inputBufferSize, outputBuffer,
                    outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlMainboardConfigurationRead:
                return handle_blacksharp_kernel_packet<blacksharp_sio_configuration_read>(
                    backend,
                    BLACKSHARP_HW_IOC_SIO_CONFIGURATION_READ, inputBuffer, inputBufferSize,
                    outputBuffer, outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlMainboardConfigurationControl:
                return handle_blacksharp_kernel_packet<blacksharp_sio_configuration_control>(
                    backend,
                    BLACKSHARP_HW_IOC_SIO_CONFIGURATION_CONTROL, inputBuffer, inputBufferSize,
                    outputBuffer, outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlMainboardTransportRegister:
                return handle_blacksharp_kernel_packet<blacksharp_sio_transport_registration>(
                    backend,
                    BLACKSHARP_HW_IOC_SIO_TRANSPORT_REGISTER, inputBuffer, inputBufferSize,
                    outputBuffer, outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlGpuAmdMemoryTemperatureRead:
                return handle_amd_memory_temperature_read(inputBuffer, inputBufferSize, outputBuffer,
                    outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlGpuAmdCedarTelemetryRead:
                return handle_amd_cedar_telemetry_read(inputBuffer, inputBufferSize, outputBuffer,
                    outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlCpuAmdFchRead:
                return handle_amd_fch(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuAmdFchWrite:
                return handle_amd_fch(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuAmdPciConfigRead:
                return handle_amd_pci_config_read(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuAmdPmtConfiguration:
                return handle_amd_pmt_configuration(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuAmdPmtRead:
                return handle_amd_pmt_read(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuAmdSmnRead:
                return handle_amd_smn(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuAmdSmnWrite:
                return handle_amd_smn(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuAmdSmuCommand:
                return handle_amd_smu(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuCpuid:
                return handle_cpuid(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelBiosMailboxRead:
                return handle_intel_bios_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelBiosMailboxWrite:
                return handle_intel_bios_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelDmrMailboxRead:
                return handle_intel_dmr_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelDmrMailboxWrite:
                return handle_intel_dmr_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelMchbarMailboxRead:
                return handle_intel_mchbar_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelMchbarMailboxWrite:
                return handle_intel_mchbar_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelMchbarRead:
                return handle_intel_mchbar_read(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelOcMailboxRead:
                return handle_intel_oc_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelOcMailboxWrite:
                return handle_intel_oc_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelPciMailboxRead:
                return handle_intel_pci_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelPciMailboxWrite:
                return handle_intel_pci_mailbox(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuIntelSidebandRead:
                return handle_intel_sideband(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuMeasureClock:
                return handle_clock_measurement(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuPcctRead:
                return handle_pcct_read(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuReadMsr:
                return handle_msr(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuReadMsrBatch:
                return handle_msr_read_batch(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuTpmiClear:
                return handle_tpmi_plr(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuTpmiRead:
                return handle_tpmi_plr(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlCpuWriteMsr:
                return handle_msr(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlMainboardDetect:
                return handle_mainboard_detect(backend, outputBuffer, outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlMainboardIdentify:
                return handle_mainboard_identify(backend, outputBuffer, outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlMainboardRegister:
                return handle_blacksharp_kernel_packet<blacksharp_mainboard_register_access>(
                    backend,
                    BLACKSHARP_HW_IOC_SIO_REGISTER,
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlEcMmioRead:
                return handle_blacksharp_kernel_packet<blacksharp_ec_mmio_read>(
                    backend,
                    BLACKSHARP_HW_IOC_EC_MMIO_READ,
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlEcCommand:
                return handle_blacksharp_kernel_packet<blacksharp_ec_command>(
                    backend,
                    BLACKSHARP_HW_IOC_EC_COMMAND,
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlEcGigabyteIteControl:
                return handle_blacksharp_kernel_packet<blacksharp_gigabyte_ite_packet>(
                    backend,
                    BLACKSHARP_HW_IOC_GIGABYTE_ITE,
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlEcLenovoLegionControl:
                return handle_blacksharp_kernel_packet<legion_ec_packet>(
                    backend,
                    BLACKSHARP_HW_IOC_LEGION_EC,
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlGpuNvidiaThermalRegistersRead:
                return handle_nvidia_thermal_register_read(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlGpuNvidiaI2CRead:
                return handle_nvidia_i2c_read(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlGpuNvidiaMemoryTemperatureRead:
                return handle_nvidia_memory_temperature_read(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlSmbusIdentify:
                return handle_smbus_identify(outputBuffer, outputBufferSize, *bytesReturned, *error) ? 1 : 0;

            case IoctlSmbusRead:
                return handle_smbus_transfer(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    false,
                    *bytesReturned,
                    *error) ? 1 : 0;

            case IoctlSmbusWrite:
                return handle_smbus_transfer(
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    true,
                    *bytesReturned,
                    *error) ? 1 : 0;

            default:
            {
                // Preserve a useful failure reason when managed code requests an unsupported native operation.
                *error = ENOTSUP;

                return 0;
            }
        }
    }
    catch (...)
    {
        *error = EIO;

        return 0;
    }
}

/// <inheritdoc/>
extern "C" __attribute__((visibility("default")))
void blacksharp_backend_destroy(void* context)
{
    try
    {
        delete static_cast<BackendContext*>(context);
    }
    catch (...)
    {
        // Keep native exceptions inside the C entry point.
    }
}
