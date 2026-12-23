// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <stddef.h>
#include <ntddk.h>

#include <Limits.h>
#include <CPU/AmdLegacyHardware.h>
#include <CPU/CpuIoctlPackets.h>
#include <GPU/GpuIoctlPackets.h>
#include <HardwareAccessIoctlPackets.h>
#include <HardwareIoctlIdentifiers.h>
#include <Network/AquantiaThermalPacket.h>
#include <SMBus/SMBusIoctlPackets.h>
#include <Storage/StorageSmartPacket.h>

/// <summary>
/// Defines the device I/O control code for HAWK echo.
/// </summary>
#define IOCTL_HAWK_ECHO             CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CORE_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for HAWK get version.
/// </summary>
#define IOCTL_HAWK_GET_VERSION      CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CORE_BASE + 0x01, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for HAWK initialization.
/// </summary>
#define IOCTL_HAWK_INITIALIZE       CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CORE_BASE + 0x02, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for HAWK hardware access.
/// </summary>
#define IOCTL_HAWK_HARDWARE_ACCESS  CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CORE_BASE + 0x03, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the request that temporarily closes admission to an idle HAWK device.
/// </summary>
#define IOCTL_HAWK_PREPARE_FOR_STOP CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CORE_BASE + 0x04, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD FCH read.
/// </summary>
#define IOCTL_CPU_AMD_FCH_READ                 CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD FCH write.
/// </summary>
#define IOCTL_CPU_AMD_FCH_WRITE                CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x01, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD PCI config read.
/// </summary>
#define IOCTL_CPU_AMD_PCI_CONFIG_READ          CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x02, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD PMT configuration.
/// </summary>
#define IOCTL_CPU_AMD_PMT_CONFIGURATION        CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x03, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD PMT read.
/// </summary>
#define IOCTL_CPU_AMD_PMT_READ                 CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x04, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD SMN read.
/// </summary>
#define IOCTL_CPU_AMD_SMN_READ                 CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x05, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD SMN write.
/// </summary>
#define IOCTL_CPU_AMD_SMN_WRITE                CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x06, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD SMU command.
/// </summary>
#define IOCTL_CPU_AMD_SMU_COMMAND              CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x07, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU CPUID.
/// </summary>
#define IOCTL_CPU_CPUID                        CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x08, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel BIOS mailbox read.
/// </summary>
#define IOCTL_CPU_INTEL_BIOS_MAILBOX_READ      CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x09, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel BIOS mailbox write.
/// </summary>
#define IOCTL_CPU_INTEL_BIOS_MAILBOX_WRITE     CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x0A, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel dmr mailbox read.
/// </summary>
#define IOCTL_CPU_INTEL_DMR_MAILBOX_READ       CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x0B, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel dmr mailbox write.
/// </summary>
#define IOCTL_CPU_INTEL_DMR_MAILBOX_WRITE      CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x0C, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel MCHBAR mailbox read.
/// </summary>
#define IOCTL_CPU_INTEL_MCHBAR_MAILBOX_READ    CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x0D, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel MCHBAR mailbox write.
/// </summary>
#define IOCTL_CPU_INTEL_MCHBAR_MAILBOX_WRITE   CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x0E, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel MCHBAR read.
/// </summary>
#define IOCTL_CPU_INTEL_MCHBAR_READ            CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x0F, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel oc mailbox read.
/// </summary>
#define IOCTL_CPU_INTEL_OC_MAILBOX_READ        CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x10, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel oc mailbox write.
/// </summary>
#define IOCTL_CPU_INTEL_OC_MAILBOX_WRITE       CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x11, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel PCI mailbox read.
/// </summary>
#define IOCTL_CPU_INTEL_PCI_MAILBOX_READ       CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x12, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel PCI mailbox write.
/// </summary>
#define IOCTL_CPU_INTEL_PCI_MAILBOX_WRITE      CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x13, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU Intel sideband read.
/// </summary>
#define IOCTL_CPU_INTEL_SIDEBAND_READ          CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x14, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU measure clock.
/// </summary>
#define IOCTL_CPU_MEASURE_CLOCK                CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x15, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU pcct read.
/// </summary>
#define IOCTL_CPU_PCCT_READ                    CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x16, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD legacy thermtrip read.
/// </summary>
#define IOCTL_CPU_AMD_LEGACY_THERMTRIP_READ    CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x17, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU read MSR.
/// </summary>
#define IOCTL_CPU_READ_MSR                     CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x18, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU tpmi clear.
/// </summary>
#define IOCTL_CPU_TPMI_CLEAR                   CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x19, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU tpmi read.
/// </summary>
#define IOCTL_CPU_TPMI_READ                    CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x1A, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU write MSR.
/// </summary>
#define IOCTL_CPU_WRITE_MSR                    CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x1B, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for CPU AMD legacy cstate read.
/// </summary>
#define IOCTL_CPU_AMD_LEGACY_CSTATE_READ       CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x1C, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Reads the temperature register of a recognized Intel PCH through its validated MMIO mapping.
/// </summary>
#define IOCTL_CPU_INTEL_PCH_TEMPERATURE_READ   CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x1D, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Reads a set of model-specific registers on one logical processor.
/// </summary>
#define IOCTL_CPU_READ_MSR_BATCH                CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_CPU_BASE + 0x1E, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for embedded controller MMIO read.
/// </summary>
#define IOCTL_EMBEDDED_CONTROLLER_MMIO_READ     CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for embedded controller command.
/// </summary>
#define IOCTL_EMBEDDED_CONTROLLER_COMMAND       CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x01, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for the dedicated GIGABYTE ITE controller operation.
/// </summary>
#define IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x02, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Reads ChromeOS embedded-controller temperature and fan telemetry.
/// </summary>
#define IOCTL_EMBEDDED_CONTROLLER_CHROMEOS_READ CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x03, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Executes an allowlisted read-only IPMI monitoring command.
/// </summary>
#define IOCTL_IPMI_READ                         CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x04, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Identifies raw Lenovo Legion register reads and fan target-table operations.
/// </summary>
#define IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x05, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Reads one SPD page through the Supermicro H13SRA-TF BMC.
/// </summary>
#define IOCTL_IPMI_H13SRA_SPD_READ              CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x06, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Reads an SPD hub thermal register through the Supermicro H13SRA-TF BMC.
/// </summary>
#define IOCTL_IPMI_H13SRA_SPD_THERMAL_READ      CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x07, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for mainboard chip detect.
/// </summary>
#define IOCTL_MAINBOARD_CHIP_DETECT             CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for mainboard chip identify.
/// </summary>
#define IOCTL_MAINBOARD_CHIP_IDENTIFY           CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x01, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for mainboard chip register access.
/// </summary>
#define IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS    CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x02, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for mainboard chip configuration read.
/// </summary>
#define IOCTL_MAINBOARD_CHIP_CONFIGURATION_READ CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x03, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for mainboard chip configuration ctrl.
/// </summary>
#define IOCTL_MAINBOARD_CHIP_CONFIGURATION_CTRL CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x04, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for mainboard chip register transport.
/// </summary>
#define IOCTL_MAINBOARD_CHIP_REGISTER_TRANSPORT CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x05, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for smb get.
/// </summary>
#define IOCTL_SMB_GET                   CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_SMBUS_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for smb identify.
/// </summary>
#define IOCTL_SMB_IDENTIFY              CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_SMBUS_BASE + 0x01, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for smb set.
/// </summary>
#define IOCTL_SMB_SET                   CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_SMBUS_BASE + 0x02, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Reads the passive PCI SMBus inventory, including unsupported and unknown controllers.
/// </summary>
#define IOCTL_SMB_CANDIDATES            CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_SMBUS_BASE + 0x03, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Explicitly activates unknown Intel and AMD SMBus hosts for experimental memory access.
/// </summary>
#define IOCTL_SMB_ACTIVATE_EXPERIMENTAL CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_SMBUS_BASE + 0x04, METHOD_BUFFERED, FILE_WRITE_ACCESS)

/// <summary>
/// Defines the device I/O control code for GPU NVIDIA thermal registers read.
/// </summary>
#define IOCTL_GPU_NVIDIA_THERMAL_REGISTERS_READ  CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_GPU_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for GPU NVIDIA i2 c read.
/// </summary>
#define IOCTL_GPU_NVIDIA_I2C_READ                CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_GPU_BASE + 0x01, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for GPU NVIDIA memory temperature read.
/// </summary>
#define IOCTL_GPU_NVIDIA_MEMORY_TEMPERATURE_READ CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_GPU_BASE + 0x02, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the device I/O control code for GPU AMD memory temperature read.
/// </summary>
#define IOCTL_GPU_AMD_MEMORY_TEMPERATURE_READ    CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_GPU_BASE + 0x03, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Reads Cedar GPU telemetry.
/// </summary>
#define IOCTL_GPU_AMD_CEDAR_TELEMETRY_READ       CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_GPU_BASE + 0x04, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Reads one ACPI thermal-zone temperature through the native device stack.
/// </summary>
#define IOCTL_ACPI_THERMAL_TEMPERATURE_READ CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_ACPI_THERMAL_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Reads the Atlantic-2 firmware's network-adapter temperature.
/// </summary>
#define IOCTL_NETWORK_AQUANTIA_TEMPERATURE_READ CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_NETWORK_THERMAL_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Reads one ATA SMART page through an internal storage request.
/// </summary>
#define IOCTL_STORAGE_SMART_READ CTL_CODE(HAWK_DEVICE_TYPE, HAWK_IOCTL_STORAGE_BASE + 0x00, METHOD_BUFFERED, FILE_READ_ACCESS)

/// <summary>
/// Defines the fixed HAWK hardware access version value used by the native driver.
/// </summary>
static constexpr uint32 HAWK_HARDWARE_ACCESS_VERSION           = 1;

/// <summary>
/// Defines the fixed HAWK initialization result version value used by the native driver.
/// </summary>
static constexpr uint32 HAWK_INITIALIZATION_RESULT_VERSION     = 1;

/// <summary>
/// Defines the fixed mainboard chip info version value used by the native driver.
/// </summary>
static constexpr uint32 MAINBOARD_CHIP_INFO_VERSION            = 1;

/// <summary>
/// Defines the fixed mainboard chip register access version value used by the native driver.
/// </summary>
static constexpr uint32 MAINBOARD_CHIP_REGISTER_ACCESS_VERSION = 1;

/// <summary>
/// Defines the fixed mainboard chip configuration version value used by the native driver.
/// </summary>
static constexpr uint32 MAINBOARD_CHIP_CONFIGURATION_VERSION   = 1;

/// <summary>
/// Defines the fixed mainboard chip transport version value used by the native driver.
/// </summary>
static constexpr uint32 MAINBOARD_CHIP_TRANSPORT_VERSION       = 1;

/// <summary>
/// Defines the fixed CPU access version value used by the native driver.
/// </summary>
static constexpr uint32 CPU_ACCESS_VERSION                     = 1;

/// <summary>
/// Defines the fixed embedded controller access version value used by the native driver.
/// </summary>
static constexpr uint32 EMBEDDED_CONTROLLER_ACCESS_VERSION     = 1;

/// <summary>
/// Defines the fixed GPU access version value used by the native driver.
/// </summary>
static constexpr uint32 GPU_ACCESS_VERSION                     = 1;

/// <summary>
/// Defines the supported HAWK initialization state values.
/// </summary>
enum class HAWKInitializationState : uint32
{
    /// <summary>
    /// Indicates that initialization has not been attempted.
    /// </summary>
    Uninitialized = 0,

    /// <summary>
    /// Indicates that initialization is currently executing.
    /// </summary>
    Initializing = 1,

    /// <summary>
    /// Indicates that initialization completed successfully.
    /// </summary>
    Initialized = 2,

    /// <summary>
    /// Indicates that the last initialization attempt failed.
    /// </summary>
    Failed = 3,

    /// <summary>
    /// Indicates that the driver is unloading.
    /// </summary>
    Unloading = 4,
};

/// <summary>
/// Defines the supported HAWK initialization stage values.
/// </summary>
enum class HAWKInitializationStage : uint32
{
    /// <summary>
    /// Indicates that no initialization stage has executed.
    /// </summary>
    None = 0,

    /// <summary>
    /// Selects the control device creation stage.
    /// </summary>
    CreateDevice = 1,

    /// <summary>
    /// Selects the symbolic link creation stage.
    /// </summary>
    CreateSymbolicLink = 2,

    /// <summary>
    /// Selects the NVIDIA GPU initialization stage.
    /// </summary>
    NvidiaInitialize = 3,

    /// <summary>
    /// Selects the SMBus manager allocation stage.
    /// </summary>
    AllocateSMBusManager = 4,

    /// <summary>
    /// Selects the Super I/O manager allocation stage.
    /// </summary>
    AllocateSuperIOManager = 5,

    /// <summary>
    /// Selects the NVIDIA monitoring session stage.
    /// </summary>
    NvidiaOpenSession = 6,

    /// <summary>
    /// Indicates that every initialization stage completed successfully.
    /// </summary>
    Complete = 7,
};

/// <summary>
/// Carries the HAWK initialization result across the driver I/O control boundary.
/// </summary>
struct HAWKInitializationResult
{
    /// <summary>
    /// Carries the structure size exchanged through the driver I/O control contract.
    /// </summary>
    uint32                  Size;

    /// <summary>
    /// Carries the structure version exchanged through the driver I/O control contract.
    /// </summary>
    uint32                  Version;

    /// <summary>
    /// Carries the current initialization state.
    /// </summary>
    HAWKInitializationState State;

    /// <summary>
    /// Carries the stage that completed or failed most recently.
    /// </summary>
    HAWKInitializationStage Stage;

    /// <summary>
    /// Carries the native status returned by the initialization attempt.
    /// </summary>
    int32                   Status;

    /// <summary>
    /// Carries the number of full initialization attempts made by the driver.
    /// </summary>
    uint32                  Attempt;
};

static_assert(sizeof(HAWKInitializationResult) == 24, "Unexpected HAWK initialization result layout.");

/// <summary>
/// Defines the supported mainboard chip vendor values.
/// </summary>
enum class MainboardChipVendor : uint16
{
    /// <summary>
    /// Indicates that the mainboard chip vendor value is unknown.
    /// </summary>
    Unknown                    = 0,

    /// <summary>
    /// Selects the national mainboard chip vendor option.
    /// </summary>
    National                   = 1,

    /// <summary>
    /// Selects the SMSC mainboard chip vendor option.
    /// </summary>
    Smsc                       = 2,

    /// <summary>
    /// Selects the Nuvoton Winbond mainboard chip vendor option.
    /// </summary>
    NuvotonWinbond             = 3,

    /// <summary>
    /// Selects the ITE mainboard chip vendor option.
    /// </summary>
    Ite                        = 4,

    /// <summary>
    /// Selects the Fintek mainboard chip vendor option.
    /// </summary>
    Fintek                     = 5,

    /// <summary>
    /// Selects the VIA mainboard chip vendor option.
    /// </summary>
    Via                        = 6,

    /// <summary>
    /// Selects the ASUS embedded controller mainboard chip vendor option.
    /// </summary>
    AsusEmbeddedController     = 7,

    /// <summary>
    /// Selects the Dell BIOS embedded controller mainboard chip vendor option.
    /// </summary>
    DellBiosEmbeddedController = 8,

    /// <summary>
    /// Selects the aspeed mainboard chip vendor option.
    /// </summary>
    Aspeed                     = 9,

    /// <summary>
    /// Selects the ACPI embedded controller mainboard chip vendor option.
    /// </summary>
    AcpiEmbeddedController     = 10,
};

/// <summary>
/// Defines the supported mainboard chip access kind values.
/// </summary>
enum class MainboardChipAccessKind : uint16
{
    /// <summary>
    /// Indicates that the mainboard chip access kind value is unknown.
    /// </summary>
    Unknown                = 0,

    /// <summary>
    /// Selects the super I/O config only mainboard chip access kind option.
    /// </summary>
    SuperIoConfigOnly      = 1,

    /// <summary>
    /// Selects the super I/O indexed I/O mainboard chip access kind option.
    /// </summary>
    SuperIoIndexedIo       = 2,

    /// <summary>
    /// Selects the super I/O banked indexed I/O mainboard chip access kind option.
    /// </summary>
    SuperIoBankedIndexedIo = 3,

    /// <summary>
    /// Selects the ACPI EC mainboard chip access kind option.
    /// </summary>
    AcpiEc                 = 4,

    /// <summary>
    /// Selects the BIOS interface mainboard chip access kind option.
    /// </summary>
    BiosInterface          = 5,

    /// <summary>
    /// Selects the SMBus mainboard chip access kind option.
    /// </summary>
    SMBus                  = 6,
};

/// <summary>
/// Defines the supported mainboard chip flags values.
/// </summary>
enum MainboardChipFlags : uint32
{
    /// <summary>
    /// Selects the mainboard chip flag none mainboard chip flags option.
    /// </summary>
    MainboardChipFlagNone                     = 0x00000000,

    /// <summary>
    /// Selects the mainboard chip flag has config port mainboard chip flags option.
    /// </summary>
    MainboardChipFlagHasConfigPort            = 0x00000001,

    /// <summary>
    /// Selects the mainboard chip flag has runtime I/O mainboard chip flags option.
    /// </summary>
    MainboardChipFlagHasRuntimeIo             = 0x00000002,

    /// <summary>
    /// Selects the mainboard chip flag has banked runtime I/O mainboard chip flags option.
    /// </summary>
    MainboardChipFlagHasBankedRuntimeIo       = 0x00000004,

    /// <summary>
    /// Selects the mainboard chip flag runtime base invalid mainboard chip flags option.
    /// </summary>
    MainboardChipFlagRuntimeBaseInvalid       = 0x00000008,

    /// <summary>
    /// Selects the mainboard chip flag runtime initialized mainboard chip flags option.
    /// </summary>
    MainboardChipFlagRuntimeInitialized       = 0x00000010,

    /// <summary>
    /// Selects the mainboard chip flag runtime uses esio page mutex mainboard chip flags option.
    /// </summary>
    MainboardChipFlagRuntimeUsesEsioPageMutex = 0x00000020,

    /// <summary>
    /// Selects the mainboard chip flag runtime uses direct I/O mainboard chip flags option.
    /// </summary>
    MainboardChipFlagRuntimeUsesDirectIo      = 0x00000040,
};

/// <summary>
/// Defines the supported mainboard chip register space values.
/// </summary>
enum class MainboardChipRegisterSpace : uint8
{
    /// <summary>
    /// Selects the runtime mainboard chip register space option.
    /// </summary>
    Runtime       = 0,

    /// <summary>
    /// Selects the configuration mainboard chip register space option.
    /// </summary>
    Configuration = 1,
};

/// <summary>
/// Defines the supported mainboard chip register operation values.
/// </summary>
enum class MainboardChipRegisterOperation : uint8
{
    /// <summary>
    /// Selects the read mainboard chip register operation option.
    /// </summary>
    Read  = 0,

    /// <summary>
    /// Selects the write mainboard chip register operation option.
    /// </summary>
    Write = 1,
};

/// <summary>
/// Defines the supported mainboard chip configuration mode values.
/// </summary>
enum class MainboardChipConfigurationMode : uint16
{
    /// <summary>
    /// Selects the Winbond Nuvoton Fintek mainboard chip configuration mode option.
    /// </summary>
    WinbondNuvotonFintek    = 0,

    /// <summary>
    /// Selects the ITE legacy mainboard chip configuration mode option.
    /// </summary>
    IteLegacy               = 1,

    /// <summary>
    /// Selects the SMSC mainboard chip configuration mode option.
    /// </summary>
    Smsc                    = 2,
};

/// <summary>
/// Defines the supported mainboard chip configuration read flags values.
/// </summary>
enum MainboardChipConfigurationReadFlags : uint16
{
    /// <summary>
    /// Selects the mainboard chip configuration read flag none mainboard chip configuration read flags option.
    /// </summary>
    MainboardChipConfigurationReadFlagNone             = 0x0000,

    /// <summary>
    /// Selects the mainboard chip configuration read flag use logical device mainboard chip configuration read flags
    /// option.
    /// </summary>
    MainboardChipConfigurationReadFlagUseLogicalDevice = 0x0001,
};

/// <summary>
/// Defines the supported mainboard chip configuration control operation values.
/// </summary>
enum class MainboardChipConfigurationControlOperation : uint16
{
    /// <summary>
    /// Selects the disable Nuvoton hardware monitor I/O space lock mainboard chip configuration control operation
    /// option.
    /// </summary>
    DisableNuvotonHardwareMonitorIoSpaceLock = 1,

    /// <summary>
    /// Enables the hardware-monitor logical device on a Nuvoton NCT6701D.
    /// </summary>
    EnableNct6701DHardwareMonitor = 2,
};

/// <summary>
/// Defines the supported embedded controller MMIO read kind values.
/// </summary>
enum class EmbeddedControllerMmioReadKind : uint16
{
    /// <summary>
    /// Indicates that the embedded controller MMIO read kind value is unknown.
    /// </summary>
    Unknown               = 0,

    /// <summary>
    /// Selects the Intel PCI BAR embedded controller MMIO read kind option.
    /// </summary>
    IntelPciBar           = 1,

    /// <summary>
    /// Selects the AMD PCI config range embedded controller MMIO read kind option.
    /// </summary>
    AmdPciConfigRange     = 2,

    /// <summary>
    /// Selects the Intel firmware BAR embedded controller MMIO read kind option.
    /// </summary>
    IntelFirmwareBar      = 3,

    /// <summary>
    /// Selects the ITE H2RAM embedded controller MMIO read kind option.
    /// </summary>
    IteH2Ram              = 4,

    /// <summary>
    /// Selects the Intel cs1 gir1 indexed I/O embedded controller MMIO read kind option.
    /// </summary>
    IntelCs1Gir1IndexedIo = 5,
};

/// <summary>
/// Defines the supported embedded controller command operation values.
/// </summary>
enum class EmbeddedControllerCommandOperation : uint8
{
    /// <summary>
    /// Selects the read embedded controller command operation option.
    /// </summary>
    Read  = 0,

    /// <summary>
    /// Selects the write embedded controller command operation option.
    /// </summary>
    Write = 1,
};

/// <summary>
/// Defines the number of ChromeOS EC temperature-sensor slots.
/// </summary>
constexpr uint32 ChromeOsEcTemperatureSensorCount = 24;

/// <summary>
/// Defines the length of the ChromeOS EC sensor memory map used by monitoring.
/// </summary>
constexpr uint32 ChromeOsEcSensorMemoryMapLength = 32;

/// <summary>
/// Defines the fixed length of a ChromeOS EC temperature-sensor name.
/// </summary>
constexpr uint32 ChromeOsEcTemperatureSensorNameLength = 32;

/// <summary>
/// Selects a read-only ChromeOS embedded-controller operation.
/// </summary>
enum class ChromeOsEcReadOperation : uint32
{
    /// <summary>
    /// Reads the first 32 bytes of the EC memory map.
    /// </summary>
    SensorMemoryMap = 0,

    /// <summary>
    /// Reads the firmware-provided name of one temperature sensor.
    /// </summary>
    TemperatureSensorName = 1,
};

/// <summary>
/// Defines the supported GIGABYTE ITE controller operation values.
/// </summary>
enum class GigabyteIteControllerOperation : uint8
{
    /// <summary>
    /// Acquires exclusive ownership and captures the original controller state.
    /// </summary>
    Acquire    = 0,

    /// <summary>
    /// Changes the controller enable state for the owning file handle.
    /// </summary>
    SetEnabled = 1,

    /// <summary>
    /// Restores the captured state and releases ownership.
    /// </summary>
    Release    = 2,
};

/// <summary>
/// Defines the supported mainboard chip register access flags values.
/// </summary>
enum MainboardChipRegisterAccessFlags : uint16
{
    /// <summary>
    /// Selects the mainboard chip register access flag none mainboard chip register access flags option.
    /// </summary>
    MainboardChipRegisterAccessFlagNone             = 0x0000,

    /// <summary>
    /// Selects the mainboard chip register access flag use bank mainboard chip register access flags option.
    /// </summary>
    MainboardChipRegisterAccessFlagUseBank          = 0x0001,

    /// <summary>
    /// Selects the mainboard chip register access flag use esio page mutex mainboard chip register access flags option.
    /// </summary>
    MainboardChipRegisterAccessFlagUseEsioPageMutex = 0x0002,

    /// <summary>
    /// Selects the mainboard chip register access flag use index byte mainboard chip register access flags option.
    /// </summary>
    MainboardChipRegisterAccessFlagUseIndexByte     = 0x0004,
};

#pragma warning(push)
#pragma warning(disable: 4121)
#pragma pack(push, 4)

/// <summary>
/// Represents mainboard chip info state used by the kernel driver.
/// </summary>
struct MainboardChipInfo
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the vendor value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipVendor     Vendor;

    /// <summary>
    /// Carries the access kind value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipAccessKind AccessKind;

    /// <summary>
    /// Carries the raw chip ID value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 RawChipID;

    /// <summary>
    /// Carries the raw revision value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 RawRevision;

    /// <summary>
    /// Carries the flags value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Flags;

    /// <summary>
    /// Carries the config index port value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 ConfigIndexPort;

    /// <summary>
    /// Carries the config data port value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 ConfigDataPort;

    /// <summary>
    /// Carries the runtime index port value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 RuntimeIndexPort;

    /// <summary>
    /// Carries the runtime data port value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 RuntimeDataPort;

    /// <summary>
    /// Carries the runtime bank port value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 RuntimeBankPort;

    /// <summary>
    /// Carries the base address value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 BaseAddress;

    /// <summary>
    /// Carries the logical device number value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 LogicalDeviceNumber;

    /// <summary>
    /// Carries the current logical device number value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 CurrentLogicalDeviceNumber;

    /// <summary>
    /// Carries the bank select register value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 BankSelectRegister;

    /// <summary>
    /// Carries the runtime address register value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 RuntimeAddressRegister;

    /// <summary>
    /// Carries the generation-bound chip handle exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ChipHandle;
};

static_assert(sizeof(MainboardChipInfo) == 44, "Unexpected MainboardChipInfo layout.");

/// <summary>
/// Carries mainboard chip register access data across the driver I/O control boundary.
/// </summary>
struct MainboardChipRegisterAccessPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the generation-bound chip handle returned by IOCTL_MAINBOARD_CHIP_IDENTIFY.
    /// </summary>
    /// <remarks>
    /// This value becomes invalid after the chip inventory is rebuilt.
    /// </remarks>
    uint32 ChipIndex;

    /// <summary>
    /// Carries the space value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipRegisterSpace Space;

    /// <summary>
    /// Carries the operation value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipRegisterOperation Operation;

    /// <summary>
    /// Carries the flags value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Flags;

    /// <summary>
    /// Carries the bank value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Bank;

    /// <summary>
    /// Carries the register index value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  RegisterIndex;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Reserved;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Low byte is used by SuperIO register accesses.
    /// The field is intentionally 32-bit to keep the packet extensible.
    /// </remarks>
    uint32 Value;
};

static_assert(sizeof(MainboardChipRegisterAccessPacket) == 24, "Unexpected MainboardChipRegisterAccessPacket layout.");

/// <summary>
/// Carries mainboard chip configuration read data across the driver I/O control boundary.
/// </summary>
struct MainboardChipConfigurationReadPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the config index port value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 ConfigIndexPort;

    /// <summary>
    /// Carries the mode value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipConfigurationMode Mode;

    /// <summary>
    /// Carries the flags value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Flags;

    /// <summary>
    /// Carries the logical device number value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  LogicalDeviceNumber;

    /// <summary>
    /// Carries the register index value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  RegisterIndex;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Value;

    /// <summary>
    /// Carries the reserved0 value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Reserved0;

    /// <summary>
    /// Carries the reserved1 value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Reserved1;
};

static_assert(sizeof(MainboardChipConfigurationReadPacket) == 20, "Unexpected MainboardChipConfigurationReadPacket layout.");

/// <summary>
/// Carries mainboard chip configuration control data across the driver I/O control boundary.
/// </summary>
struct MainboardChipConfigurationControlPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the config index port value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 ConfigIndexPort;

    /// <summary>
    /// Carries the mode value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipConfigurationMode Mode;

    /// <summary>
    /// Carries the operation value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipConfigurationControlOperation Operation;

    /// <summary>
    /// Carries the expected chip ID value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 ExpectedChipID;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Reserved;
};

static_assert(sizeof(MainboardChipConfigurationControlPacket) == 20, "Unexpected MainboardChipConfigurationControlPacket layout.");

/// <summary>
/// Carries mainboard chip transport registration data across the driver I/O control boundary.
/// </summary>
struct MainboardChipTransportRegistrationPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the generation-bound chip handle assigned by the driver.
    /// </summary>
    uint32 ChipIndex;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Reserved;

    /// <summary>
    /// Carries the chip value exchanged through the driver I/O control contract.
    /// </summary>
    MainboardChipInfo Chip;
};

static_assert(sizeof(MainboardChipTransportRegistrationPacket) == 60, "Unexpected MainboardChipTransportRegistrationPacket layout.");

/// <summary>
/// Carries embedded controller MMIO read data across the driver I/O control boundary.
/// </summary>
struct EmbeddedControllerMmioReadPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32                         Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                         Version;

    /// <summary>
    /// Carries the kind value exchanged through the driver I/O control contract.
    /// </summary>
    EmbeddedControllerMmioReadKind Kind;

    /// <summary>
    /// Carries the segment value exchanged through the driver I/O control contract.
    /// </summary>
    uint16                         Segment;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                          Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                          Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                          Function;

    /// <summary>
    /// Carries the width value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                          Width;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                         Reserved;

    /// <summary>
    /// Carries the register offset value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                         RegisterOffset;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint64                         Value;

    /// <summary>
    /// Carries the resolved base address value exchanged through the driver I/O control contract.
    /// </summary>
    uint64                         ResolvedBaseAddress;

    /// <summary>
    /// Carries the resolved length value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                         ResolvedLength;

    /// <summary>
    /// Carries the reserved2 value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                         Reserved2;
};

static_assert(sizeof(EmbeddedControllerMmioReadPacket) == 48, "Unexpected EmbeddedControllerMmioReadPacket layout.");
static_assert(offsetof(EmbeddedControllerMmioReadPacket, RegisterOffset) == 20, "Unexpected EmbeddedControllerMmioReadPacket.RegisterOffset offset.");
static_assert(offsetof(EmbeddedControllerMmioReadPacket, Value) == 24, "Unexpected EmbeddedControllerMmioReadPacket.Value offset.");

/// <summary>
/// Carries embedded controller command data across the driver I/O control boundary.
/// </summary>
struct EmbeddedControllerCommandPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32                             Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                             Version;

    /// <summary>
    /// Carries the generation-bound chip handle returned by IOCTL_MAINBOARD_CHIP_IDENTIFY.
    /// </summary>
    /// <remarks>
    /// This value becomes invalid after the chip inventory is rebuilt.
    /// </remarks>
    uint32                             ChipIndex;

    /// <summary>
    /// Carries the operation value exchanged through the driver I/O control contract.
    /// </summary>
    EmbeddedControllerCommandOperation Operation;

    /// <summary>
    /// Carries the command value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                              Command;

    /// <summary>
    /// Carries the index value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                              Index;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                              Value;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                             Reserved;
};

static_assert(sizeof(EmbeddedControllerCommandPacket) == 20, "Unexpected EmbeddedControllerCommandPacket layout.");
static_assert(offsetof(EmbeddedControllerCommandPacket, Operation) == 12, "Unexpected EmbeddedControllerCommandPacket.Operation offset.");

/// <summary>
/// Exchanges ChromeOS EC sensor data through the read-only validated command interface.
/// </summary>
struct ChromeOsEcReadPacket
{
    /// <summary>
    /// Contains the size of this packet.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Contains the EC access ABI version.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Selects the requested read operation.
    /// </summary>
    ChromeOsEcReadOperation Operation;

    /// <summary>
    /// Selects a temperature sensor for name lookup; otherwise zero.
    /// </summary>
    uint32 SensorIndex;

    /// <summary>
    /// Receives the sensor memory map or a zero-terminated ASCII sensor name.
    /// </summary>
    uint8 Data[ChromeOsEcSensorMemoryMapLength];
};

static_assert(sizeof(ChromeOsEcReadPacket) == 48, "Unexpected ChromeOsEcReadPacket layout.");
static_assert(offsetof(ChromeOsEcReadPacket, Data) == 16, "Unexpected ChromeOsEcReadPacket.Data offset.");

/// <summary>
/// Carries a dedicated GIGABYTE ITE controller operation across the driver I/O control boundary.
/// </summary>
struct GigabyteIteControllerPacket
{
    /// <summary>
    /// Stores the size of this structure.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the requested controller operation.
    /// </summary>
    GigabyteIteControllerOperation Operation;

    /// <summary>
    /// Supplies or receives the current controller enable state.
    /// </summary>
    uint8 Enabled;

    /// <summary>
    /// Receives the enable state captured when the session was acquired.
    /// </summary>
    uint8 OriginalEnabled;

    /// <summary>
    /// Receives whether the calling file handle owns an active controller session.
    /// </summary>
    uint8 SessionActive;

    /// <summary>
    /// Must be zero.
    /// </summary>
    uint32 Reserved;
};

static_assert(sizeof(GigabyteIteControllerPacket) == 16, "Unexpected GigabyteIteControllerPacket layout.");
static_assert(offsetof(GigabyteIteControllerPacket, Operation) == 8, "Unexpected GigabyteIteControllerPacket.Operation offset.");

/// <summary>
/// Carries CPU Intel oc mailbox data across the driver I/O control boundary.
/// </summary>
struct CpuIntelOcMailboxPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32                    Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    Version;

    /// <summary>
    /// Carries the target value exchanged through the driver I/O control contract.
    /// </summary>
    CpuLogicalProcessorTarget Target;

    /// <summary>
    /// Carries the command value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Command;

    /// <summary>
    /// Carries the domain value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Domain;

    /// <summary>
    /// Carries the parameter value exchanged through the driver I/O control contract.
    /// </summary>
    uint16                    Parameter;

    /// <summary>
    /// Carries the data value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    Data;

    /// <summary>
    /// Carries the timeout microseconds value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    TimeoutMicroseconds;

    /// <summary>
    /// Carries the completion code value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     CompletionCode;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Reserved[3];
};

static_assert(sizeof(CpuIntelOcMailboxPacket) == 28, "Unexpected CpuIntelOcMailboxPacket layout.");

/// <summary>
/// Carries CPU Intel BIOS mailbox data across the driver I/O control boundary.
/// </summary>
struct CpuIntelBiosMailboxPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32                    Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    Version;

    /// <summary>
    /// Carries the target value exchanged through the driver I/O control contract.
    /// </summary>
    CpuLogicalProcessorTarget Target;

    /// <summary>
    /// Carries the mailbox value exchanged through the driver I/O control contract.
    /// </summary>
    uint16                    Mailbox;

    /// <summary>
    /// Carries the command value exchanged through the driver I/O control contract.
    /// </summary>
    uint16                    Command;

    /// <summary>
    /// Carries the data value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    Data;

    /// <summary>
    /// Carries the timeout microseconds value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    TimeoutMicroseconds;

    /// <summary>
    /// Carries the status value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    Status;
};

static_assert(sizeof(CpuIntelBiosMailboxPacket) == 28, "Unexpected CpuIntelBiosMailboxPacket layout.");

/// <summary>
/// Carries CPU Intel sideband data across the driver I/O control boundary.
/// </summary>
struct CpuIntelSidebandPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32                    Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    Version;

    /// <summary>
    /// Carries the target value exchanged through the driver I/O control contract.
    /// </summary>
    CpuLogicalProcessorTarget Target;

    /// <summary>
    /// Carries the segment value exchanged through the driver I/O control contract.
    /// </summary>
    uint16                    Segment;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Function;

    /// <summary>
    /// Carries the port value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Port;

    /// <summary>
    /// Carries the register value exchanged through the driver I/O control contract.
    /// </summary>
    uint16                    Register;

    /// <summary>
    /// Carries the length value exchanged through the driver I/O control contract.
    /// </summary>
    uint8                     Length;

    /// <summary>
    /// Carries the operation value exchanged through the driver I/O control contract.
    /// </summary>
    CpuRegisterOperation      Operation;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint16                    Reserved;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint32                    Value;
};

static_assert(sizeof(CpuIntelSidebandPacket) == 28, "Unexpected CpuIntelSidebandPacket layout.");

/// <summary>
/// Carries CPU AMD SMU data across the driver I/O control boundary.
/// </summary>
struct CpuAmdSmuPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the host bridge index value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 HostBridgeIndex;

    /// <summary>
    /// Carries the message register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 MessageRegister;

    /// <summary>
    /// Carries the response register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ResponseRegister;

    /// <summary>
    /// Carries the argument register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ArgumentRegister;

    /// <summary>
    /// Carries the message value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Message;

    /// <summary>
    /// Carries the argument count value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ArgumentCount;

    /// <summary>
    /// Carries the result count value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ResultCount;

    /// <summary>
    /// Carries the timeout microseconds value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TimeoutMicroseconds;

    /// <summary>
    /// Carries the arguments value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Arguments[6];

    /// <summary>
    /// Carries the response value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Response;
};

static_assert(sizeof(CpuAmdSmuPacket) == 68, "Unexpected CpuAmdSmuPacket layout.");

/// <summary>
/// Carries CPU AMD PMT read data across the driver I/O control boundary.
/// </summary>
struct CpuAmdPmtReadPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Function;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Reserved;

    /// <summary>
    /// Carries the message register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 MessageRegister;

    /// <summary>
    /// Carries the response register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ResponseRegister;

    /// <summary>
    /// Carries the argument registers value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ArgumentRegisters[6];

    /// <summary>
    /// Carries the enable message value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 EnableMessage;

    /// <summary>
    /// Carries the version message value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 VersionMessage;

    /// <summary>
    /// Carries the transfer message value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TransferMessage;

    /// <summary>
    /// Carries the transfer argument value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TransferArgument;

    /// <summary>
    /// Carries the set message value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 SetMessage;

    /// <summary>
    /// Carries the set argument value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 SetArgument;

    /// <summary>
    /// Carries the address message value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 AddressMessage;

    /// <summary>
    /// Carries the address argument value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 AddressArgument;

    /// <summary>
    /// Carries the table length value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TableLength;

    /// <summary>
    /// Carries the retry count value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 RetryCount;

    /// <summary>
    /// Carries the table version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TableVersion;

    /// <summary>
    /// Carries the physical address value exchanged through the driver I/O control contract.
    /// </summary>
    uint64 PhysicalAddress;

    /// <summary>
    /// Carries the response value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Response;

    /// <summary>
    /// Carries the bytes returned value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 BytesReturned;
};

static_assert(sizeof(CpuAmdPmtReadPacket) == 104, "Unexpected CpuAmdPmtReadPacket layout.");
static_assert(offsetof(CpuAmdPmtReadPacket, TableLength) == 76, "Unexpected CpuAmdPmtReadPacket.TableLength offset.");
static_assert(offsetof(CpuAmdPmtReadPacket, PhysicalAddress) == 88, "Unexpected CpuAmdPmtReadPacket.PhysicalAddress offset.");
static_assert(offsetof(CpuAmdPmtReadPacket, BytesReturned) == 100, "Unexpected CpuAmdPmtReadPacket.BytesReturned offset.");

/// <summary>
/// Carries CPU AMD PMT configuration data across the driver I/O control boundary.
/// </summary>
struct CpuAmdPmtConfigurationPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the host bridge index value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 HostBridgeIndex;

    /// <summary>
    /// Carries the vendor ID value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 VendorID;

    /// <summary>
    /// Carries the device ID value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 DeviceID;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 Function;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint8 Reserved;

    /// <summary>
    /// Carries the message register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 MessageRegister;

    /// <summary>
    /// Carries the response register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ResponseRegister;

    /// <summary>
    /// Carries the argument registers value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 ArgumentRegisters[6];
};

static_assert(sizeof(CpuAmdPmtConfigurationPacket) == 52, "Unexpected CpuAmdPmtConfigurationPacket layout.");
static_assert(offsetof(CpuAmdPmtConfigurationPacket, VendorID) == 12, "Unexpected CpuAmdPmtConfigurationPacket.VendorID offset.");
static_assert(offsetof(CpuAmdPmtConfigurationPacket, Bus) == 16, "Unexpected CpuAmdPmtConfigurationPacket.Bus offset.");
static_assert(offsetof(CpuAmdPmtConfigurationPacket, MessageRegister) == 20, "Unexpected CpuAmdPmtConfigurationPacket.MessageRegister offset.");
static_assert(offsetof(CpuAmdPmtConfigurationPacket, ArgumentRegisters) == 28, "Unexpected CpuAmdPmtConfigurationPacket.ArgumentRegisters offset.");

/// <summary>
/// Carries CPU pcct read data across the driver I/O control boundary.
/// </summary>
struct CpuPcctReadPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the subspace index value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 SubspaceIndex;

    /// <summary>
    /// Carries the region offset value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 RegionOffset;

    /// <summary>
    /// Carries the length value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Length;

    /// <summary>
    /// Carries the bytes returned value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 BytesReturned;
};

static_assert(sizeof(CpuPcctReadPacket) == 24, "Unexpected CpuPcctReadPacket layout.");

/// <summary>
/// Carries CPU tpmi plr data across the driver I/O control boundary.
/// </summary>
struct CpuTpmiPlrPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the segment value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Segment;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Function;

    /// <summary>
    /// Carries the plr index value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  PlrIndex;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Reserved;

    /// <summary>
    /// Carries the timeout microseconds value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TimeoutMicroseconds;

    /// <summary>
    /// Carries the value0 value exchanged through the driver I/O control contract.
    /// </summary>
    uint64 Value0;

    /// <summary>
    /// Carries the value1 value exchanged through the driver I/O control contract.
    /// </summary>
    uint64 Value1;
};

static_assert(sizeof(CpuTpmiPlrPacket) == 36, "Unexpected CpuTpmiPlrPacket layout.");

/// <summary>
/// Carries CPU Intel MCHBAR mailbox data across the driver I/O control boundary.
/// </summary>
struct CpuIntelMchbarMailboxPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the segment value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Segment;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Function;

    /// <summary>
    /// Carries the BAR register value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  BarRegister;

    /// <summary>
    /// Carries the mailbox value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Mailbox;

    /// <summary>
    /// Carries the command value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Command;

    /// <summary>
    /// Carries the data value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Data;

    /// <summary>
    /// Carries the timeout microseconds value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TimeoutMicroseconds;

    /// <summary>
    /// Carries the status value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Status;
};

static_assert(sizeof(CpuIntelMchbarMailboxPacket) == 32, "Unexpected CpuIntelMchbarMailboxPacket layout.");

/// <summary>
/// Carries CPU Intel PCI mailbox data across the driver I/O control boundary.
/// </summary>
struct CpuIntelPciMailboxPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the segment value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Segment;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Function;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint8  Reserved;

    /// <summary>
    /// Carries the data offset value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 DataOffset;

    /// <summary>
    /// Carries the command offset value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 CommandOffset;

    /// <summary>
    /// Carries the mailbox value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Mailbox;

    /// <summary>
    /// Carries the reserved2 value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Reserved2;

    /// <summary>
    /// Carries the command value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Command;

    /// <summary>
    /// Carries the data value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Data;

    /// <summary>
    /// Carries the timeout microseconds value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TimeoutMicroseconds;

    /// <summary>
    /// Carries the status value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Status;
};

static_assert(sizeof(CpuIntelPciMailboxPacket) == 40, "Unexpected CpuIntelPciMailboxPacket layout.");

/// <summary>
/// Carries CPU Intel dmr mailbox data across the driver I/O control boundary.
/// </summary>
struct CpuIntelDmrMailboxPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Carries the drhd index value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 DrhdIndex;

    /// <summary>
    /// Carries the mailbox value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Mailbox;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint16 Reserved;

    /// <summary>
    /// Carries the command value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Command;

    /// <summary>
    /// Carries the data value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Data;

    /// <summary>
    /// Carries the timeout microseconds value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 TimeoutMicroseconds;

    /// <summary>
    /// Carries the status value exchanged through the driver I/O control contract.
    /// </summary>
    uint32 Status;
};

static_assert(sizeof(CpuIntelDmrMailboxPacket) == 32, "Unexpected CpuIntelDmrMailboxPacket layout.");

#pragma pack(pop)
#pragma warning(pop)
