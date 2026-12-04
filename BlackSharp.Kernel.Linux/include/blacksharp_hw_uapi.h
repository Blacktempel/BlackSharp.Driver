// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#ifndef BLACKSHARP_HW_UAPI_H
#define BLACKSHARP_HW_UAPI_H

#include <linux/ioctl.h>
#include <linux/types.h>

#include "lenovo_legion_ec_packet.h"

/** Version of the binary user/kernel contract defined by this header. */
#define BLACKSHARP_HW_ABI_VERSION 1U

/** Maximum number of Super I/O devices returned in one snapshot. */
#define BLACKSHARP_HW_MAX_CHIPS 32U

/** Private ioctl type used to distinguish BlackSharp commands from other devices. */
#define BLACKSHARP_HW_IOC_MAGIC 0xB5

/** Identifies the vendor family that owns a detected mainboard controller. */
enum blacksharp_mainboard_chip_vendor
{
    /** The detector could not assign the controller to a supported vendor. */
    BLACKSHARP_VENDOR_UNKNOWN = 0,

    /** National Semiconductor controller. */
    BLACKSHARP_VENDOR_NATIONAL = 1,

    /** Standard Microsystems Corporation controller. */
    BLACKSHARP_VENDOR_SMSC = 2,

    /** Nuvoton or legacy Winbond controller. */
    BLACKSHARP_VENDOR_NUVOTON_WINBOND = 3,

    /** ITE controller. */
    BLACKSHARP_VENDOR_ITE = 4,

    /** Fintek controller. */
    BLACKSHARP_VENDOR_FINTEK = 5,

    /** VIA controller. */
    BLACKSHARP_VENDOR_VIA = 6,

    /** ASUS-compatible embedded controller. */
    BLACKSHARP_VENDOR_ASUS_EC = 7,

    /** Dell BIOS-mediated embedded controller. */
    BLACKSHARP_VENDOR_DELL_BIOS_EC = 8,

    /** ASPEED baseboard-management controller. */
    BLACKSHARP_VENDOR_ASPEED = 9,

    /** Embedded controller exposed through the ACPI EC interface. */
    BLACKSHARP_VENDOR_ACPI_EC = 10,
};

/** Describes the transport required to access a detected mainboard controller. */
enum blacksharp_mainboard_access_kind
{
    /** No usable access transport was identified. */
    BLACKSHARP_ACCESS_UNKNOWN = 0,

    /** Only the Super I/O configuration register space is available. */
    BLACKSHARP_ACCESS_SUPERIO_CONFIG_ONLY = 1,

    /** Runtime registers use a direct index/data port pair. */
    BLACKSHARP_ACCESS_SUPERIO_INDEXED = 2,

    /** Runtime registers require a bank selector in addition to index/data ports. */
    BLACKSHARP_ACCESS_SUPERIO_BANKED = 3,

    /** Commands are routed through the ACPI embedded-controller interface. */
    BLACKSHARP_ACCESS_ACPI_EC = 4,

    /** Commands require a vendor BIOS interface. */
    BLACKSHARP_ACCESS_BIOS = 5,

    /** Registers are reachable through SMBus. */
    BLACKSHARP_ACCESS_SMBUS = 6,
};

/** Capability and state bits reported for a detected mainboard controller. */
enum blacksharp_mainboard_chip_flags
{
    /** Configuration-mode index and data ports are valid. */
    BLACKSHARP_CHIP_HAS_CONFIG_PORT = 0x00000001U,

    /** A runtime index/data register window is valid. */
    BLACKSHARP_CHIP_HAS_RUNTIME_IO = 0x00000002U,

    /** Runtime access includes a bank-select register. */
    BLACKSHARP_CHIP_HAS_BANKED_RUNTIME_IO = 0x00000004U,

    /** Firmware reported a runtime base that failed validation. */
    BLACKSHARP_CHIP_RUNTIME_BASE_INVALID = 0x00000008U,

    /** Runtime transport initialization completed successfully. */
    BLACKSHARP_CHIP_RUNTIME_INITIALIZED = 0x00000010U,

    /** Runtime transactions must participate in the shared eSPI synchronization domain. */
    BLACKSHARP_CHIP_RUNTIME_USES_ESIO_MUTEX = 0x00000020U,

    /** Runtime registers are accessed directly through I/O ports. */
    BLACKSHARP_CHIP_RUNTIME_USES_DIRECT_IO = 0x00000040U,
};

/** Selects the register window used by a mainboard-register request. */
enum blacksharp_register_space
{
    /** Hardware-monitor or embedded-controller runtime register space. */
    BLACKSHARP_REGISTER_RUNTIME = 0,

    /** Super I/O configuration register space. */
    BLACKSHARP_REGISTER_CONFIGURATION = 1,
};

/** Selects the direction of a mainboard-register transaction. */
enum blacksharp_register_operation
{
    /** Read one register and return its value in the request packet. */
    BLACKSHARP_REGISTER_READ = 0,

    /** Write the value carried by the request packet. */
    BLACKSHARP_REGISTER_WRITE = 1,
};

/** Optional register-access behavior requested by user space. */
enum blacksharp_register_flags
{
    /** Program the packet's bank before accessing the register. */
    BLACKSHARP_REGISTER_USE_BANK = 0x0001U,

    /** Serialize the transaction with the shared eSPI controller mutex. */
    BLACKSHARP_REGISTER_USE_ESIO_MUTEX = 0x0002U,

    /** Include an additional index byte required by the selected transport. */
    BLACKSHARP_REGISTER_USE_INDEX_BYTE = 0x0004U,
};

/** Identifies the platform mechanism used to resolve an embedded-controller MMIO window. */
enum blacksharp_ec_mmio_kind
{
    /** No supported MMIO resolution mechanism was selected. */
    BLACKSHARP_EC_MMIO_UNKNOWN = 0,

    /** Resolve the window from a single Intel PCI BAR. */
    BLACKSHARP_EC_MMIO_INTEL_PCI_BAR = 1,

    /** Resolve an AMD PCI base/limit register pair. */
    BLACKSHARP_EC_MMIO_AMD_PCI_RANGE = 2,

    /** Resolve the Intel firmware-provided controller BAR. */
    BLACKSHARP_EC_MMIO_INTEL_FIRMWARE_BAR = 3,

    /** Resolve the ITE host-to-RAM communication window. */
    BLACKSHARP_EC_MMIO_ITE_H2RAM = 4,

    /** Resolve the Intel CS1/GIR1 register window. */
    BLACKSHARP_EC_MMIO_INTEL_CS1_GIR1 = 5,
};

/** Reports kernel-module and ABI capabilities to user space. */
struct blacksharp_hw_abi_info
{
    /** Size of this structure in bytes. */
    __u32 size;

    /** ABI version implemented by the loaded module. */
    __u32 abi_version;

    /** Major component of the module version. */
    __u32 module_version_major;

    /** Minor component of the module version. */
    __u32 module_version_minor;

    /** Patch component of the module version. */
    __u32 module_version_patch;

    /** Bit mask of hardware-access features available in this build. */
    __u32 features;

    /** Reserved for future ABI-compatible fields and required to be zero. */
    __u32 reserved[2];
};

/** Describes one detected mainboard controller and its validated transport. */
struct blacksharp_mainboard_chip_info
{
    /** Size of this structure in bytes. */
    __u32 size;

    /** Version of this structure's payload. */
    __u32 version;

    /** Vendor value from enum blacksharp_mainboard_chip_vendor. */
    __u16 vendor;

    /** Transport value from enum blacksharp_mainboard_access_kind. */
    __u16 access_kind;

    /** Unmodified chip identifier returned by the controller. */
    __u32 raw_chip_id;

    /** Unmodified revision value returned by the controller. */
    __u32 raw_revision;

    /** Capability bits from enum blacksharp_mainboard_chip_flags. */
    __u32 flags;

    /** Super I/O configuration index port. */
    __u16 config_index_port;

    /** Super I/O configuration data port. */
    __u16 config_data_port;

    /** Runtime register index port. */
    __u16 runtime_index_port;

    /** Runtime register data port. */
    __u16 runtime_data_port;

    /** Runtime bank-select port when banked access is required. */
    __u16 runtime_bank_port;

    /** Validated controller base address. */
    __u16 base_address;

    /** Logical device number selected for runtime hardware monitoring. */
    __u8 logical_device_number;

    /** Logical device number observed when the snapshot was taken. */
    __u8 current_logical_device_number;

    /** Register index used to select a runtime bank. */
    __u8 bank_select_register;

    /** Configuration register that contains the runtime base address. */
    __u8 runtime_address_register;

    /** Reserved for future ABI-compatible fields and required to be zero. */
    __u32 reserved;
};

/** Requests a fresh Super I/O scan and returns the number of detected controllers. */
struct blacksharp_sio_detect
{
    /** Size supplied by user space and validated by the kernel. */
    __u32 size;

    /** ABI version supplied by user space. */
    __u32 version;

    /** Number of controllers retained in the kernel snapshot. */
    __u32 chip_count;

    /** Reserved for future ABI-compatible fields and required to be zero. */
    __u32 reserved;
};

/** Returns the controller descriptions and entry count produced by the latest Super I/O scan. */
struct blacksharp_sio_snapshot
{
    /** Size of this structure in bytes. */
    __u32 size;

    /** ABI version of the returned snapshot. */
    __u32 version;

    /** Number of valid entries in chips. */
    __u32 chip_count;

    /** Reserved for future ABI-compatible fields and required to be zero. */
    __u32 reserved;

    /** Fixed-capacity array containing chip_count controller descriptions. */
    struct blacksharp_mainboard_chip_info chips[BLACKSHARP_HW_MAX_CHIPS];
};

/** Carries one allowlisted Super I/O configuration or runtime register transaction. */
struct blacksharp_mainboard_register_access
{
    /** Size supplied by user space and validated by the kernel. */
    __u32 size;

    /** ABI version supplied by user space. */
    __u32 version;

    /** Index into the current kernel Super I/O snapshot. */
    __u32 chip_index;

    /** Register window from enum blacksharp_register_space. */
    __u8 space;

    /** Transaction direction from enum blacksharp_register_operation. */
    __u8 operation;

    /** Optional behavior from enum blacksharp_register_flags. */
    __u16 flags;

    /** Runtime bank selected when BLACKSHARP_REGISTER_USE_BANK is set. */
    __u8 bank;

    /** Register index to read or write. */
    __u8 register_index;

    /** Reserved for alignment and required to be zero. */
    __u16 reserved;

    /** Write input or zero-extended read result. */
    __u32 value;
};

/** Requests a scalar read at an offset within a kernel-resolved embedded-controller MMIO window. */
struct blacksharp_ec_mmio_read
{
    /** Size supplied by user space and validated by the kernel. */
    __u32 size;

    /** ABI version supplied by user space. */
    __u32 version;

    /** Resolution mechanism from enum blacksharp_ec_mmio_kind. */
    __u16 kind;

    /** PCI segment containing the controller. */
    __u16 segment;

    /** PCI bus containing the controller. */
    __u8 bus;

    /** PCI device containing the controller. */
    __u8 device;

    /** PCI function containing the controller. */
    __u8 function;

    /** Requested access width in bytes. */
    __u8 width;

    /** Reserved for alignment and required to be zero. */
    __u32 reserved;

    /** Byte offset within the resolved MMIO window. */
    __u32 register_offset;

    /** Zero-extended value returned by the MMIO read. */
    __u64 value;

    /** Physical base address resolved by the kernel. */
    __u64 resolved_base_address;

    /** Validated length of the resolved MMIO window. */
    __u32 resolved_length;

    /** Reserved for future ABI-compatible fields and required to be zero. */
    __u32 reserved2;
};

/** Carries one allowlisted embedded-controller command transaction. */
struct blacksharp_ec_command
{
    /** Size supplied by user space and validated by the kernel. */
    __u32 size;

    /** ABI version supplied by user space. */
    __u32 version;

    /** Index into the current kernel mainboard-controller snapshot. */
    __u32 chip_index;

    /** Command direction from enum blacksharp_register_operation. */
    __u8 operation;

    /** Embedded-controller command byte. */
    __u8 command;

    /** Register or mailbox index interpreted by the selected controller. */
    __u8 index;

    /** Write input or read result. */
    __u8 value;

    /** Reserved for future ABI-compatible fields and required to be zero. */
    __u32 reserved;
};

/** Selects a Gigabyte ITE controller session operation. */
enum blacksharp_gigabyte_ite_operation
{
    /** Captures the original controller state for the calling file. */
    BLACKSHARP_GIGABYTE_ITE_ACQUIRE = 0,

    /** Sets the controller enable state for the owning file. */
    BLACKSHARP_GIGABYTE_ITE_SET_ENABLED = 1,

    /** Restores the original controller state and releases the session. */
    BLACKSHARP_GIGABYTE_ITE_RELEASE = 2,
};

/** Exchanges the state of a file-owned Gigabyte ITE controller session. */
struct blacksharp_gigabyte_ite_packet
{
    /** Size of this packet in bytes. */
    __u32 size;

    /** Version of the managed/native packet contract. */
    __u32 version;

    /** Operation selected from enum blacksharp_gigabyte_ite_operation. */
    __u8 operation;

    /** Requested or returned enable state. */
    __u8 enabled;

    /** Enable state captured by the acquire operation. */
    __u8 original_enabled;

    /** Indicates whether the calling file owns an active session. */
    __u8 session_active;

    /** Must be zero. */
    __u32 reserved;
};

/** Queries the loaded module's ABI version and feature mask. */
#define BLACKSHARP_HW_IOC_GET_ABI _IOR(BLACKSHARP_HW_IOC_MAGIC, 0x00, struct blacksharp_hw_abi_info)

/** Reads one configuration byte while optionally preserving a selected logical device. */
struct blacksharp_sio_configuration_read
{
    /** Packet capacity in bytes. */
    __u32 size;

    /** Version of the managed/native packet contract. */
    __u32 version;

    /** Primary or secondary Super I/O configuration port. */
    __u16 config_index_port;

    /** Entry protocol: 0 = Winbond/Nuvoton/Fintek, 1 = ITE legacy, 2 = SMSC. */
    __u16 mode;

    /** Bit zero requests temporary logical-device selection; other bits must be zero. */
    __u16 flags;

    /** Optional logical device selected for this read. */
    __u8 logical_device_number;

    /** Configuration register to read. */
    __u8 register_index;

    /** Returned configuration byte. */
    __u8 value;

    /** Must be zero. */
    __u8 reserved0;

    /** Must be zero. */
    __u16 reserved1;
};

/** Selects a fixed Nuvoton hardware-monitor configuration operation. */
enum blacksharp_sio_configuration_control_operation
{
    /** Clears the I/O-space lock on a supported Nuvoton chip. */
    BLACKSHARP_SIO_CONTROL_DISABLE_NUVOTON_HWM_IO_SPACE_LOCK = 1,

    /** Enables hardware-monitor decoding on an NCT6701D. */
    BLACKSHARP_SIO_CONTROL_ENABLE_NCT6701D_HWM = 2,
};

/** Identifies the operation and the expected controller for a Super I/O configuration request. */
struct blacksharp_sio_configuration_control
{
    /** Packet capacity in bytes. */
    __u32 size;

    /** Version of the managed/native packet contract. */
    __u32 version;

    /** Primary or secondary Super I/O configuration port. */
    __u16 config_index_port;

    /** Must select the Winbond/Nuvoton/Fintek protocol (zero). */
    __u16 mode;

    /** Selects a blacksharp_sio_configuration_control_operation value. */
    __u16 operation;

    /** Exact chip ID that must match the live configuration registers. */
    __u16 expected_chip_id;

    /** Must be zero. */
    __u32 reserved;
};

/** Returns the kernel-authored transport after validating the requested identity on live hardware. */
struct blacksharp_sio_transport_registration
{
    /** Packet capacity in bytes. */
    __u32 size;

    /** Version of the managed/native packet contract. */
    __u32 version;

    /** Receives the registered kernel snapshot slot. */
    __u32 chip_index;

    /** Must be zero. */
    __u32 reserved;

    /** Identifies the controller; derived transport fields are verified against the kernel snapshot. */
    struct blacksharp_mainboard_chip_info chip;
};

/** Reads one byte without exposing arbitrary configuration writes. */
#define BLACKSHARP_HW_IOC_SIO_CONFIGURATION_READ _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x13, struct blacksharp_sio_configuration_read)

/** Performs the exact-chip runtime-lock control operation. */
#define BLACKSHARP_HW_IOC_SIO_CONFIGURATION_CONTROL _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x14, struct blacksharp_sio_configuration_control)

/** Validates and returns a kernel-owned mainboard transport. */
#define BLACKSHARP_HW_IOC_SIO_TRANSPORT_REGISTER _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x15, struct blacksharp_sio_transport_registration)

/** Performs a fresh allowlisted Super I/O detection pass. */
#define BLACKSHARP_HW_IOC_SIO_DETECT _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x10, struct blacksharp_sio_detect)

/** Retrieves the controller descriptions retained by Super I/O detection. */
#define BLACKSHARP_HW_IOC_SIO_SNAPSHOT _IOR(BLACKSHARP_HW_IOC_MAGIC, 0x11, struct blacksharp_sio_snapshot)

/** Reads or writes one validated Super I/O register. */
#define BLACKSHARP_HW_IOC_SIO_REGISTER _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x12, struct blacksharp_mainboard_register_access)

/** Reads a value from a validated embedded-controller MMIO window. */
#define BLACKSHARP_HW_IOC_EC_MMIO_READ _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x20, struct blacksharp_ec_mmio_read)

/** Executes an allowlisted embedded-controller command. */
#define BLACKSHARP_HW_IOC_EC_COMMAND _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x21, struct blacksharp_ec_command)

/** Queries or controls the allowlisted Legion EC through a file-owned session. */
#define BLACKSHARP_HW_IOC_LEGION_EC _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x22, struct legion_ec_packet)

/** Controls the allowlisted Gigabyte ITE controller through a file-owned session. */
#define BLACKSHARP_HW_IOC_GIGABYTE_ITE _IOWR(BLACKSHARP_HW_IOC_MAGIC, 0x23, struct blacksharp_gigabyte_ite_packet)

#endif // BLACKSHARP_HW_UAPI_H
