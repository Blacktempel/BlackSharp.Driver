// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stddef.h>
#include <stdint.h>

/// <summary>
/// Identifies a supported SMBus controller implementation.
/// </summary>
enum class SMBusType : uint16_t
{
    /// <summary>
    /// Indicates that the SMBus type value is unknown.
    /// </summary>
    Unknown = 0,

    /// <summary>
    /// Selects the unsupported SMBus type option.
    /// </summary>
    Unsupported = 1,

    /// <summary>
    /// Selects the i801 start SMBus type option.
    /// </summary>
    I801_Start = 10,

    /// <summary>
    /// Selects the i801 any SMBus type option.
    /// </summary>
    I801_Any   = 11,

    /// <summary>
    /// Identifies an unverified Intel controller accessed through the standard I801 register layout.
    /// </summary>
    I801_Experimental = 998,

    /// <summary>
    /// Selects the i801 end SMBus type option.
    /// </summary>
    I801_End = 999,

    /// <summary>
    /// Selects the piix4 start SMBus type option.
    /// </summary>
    Piix4_Start = 1000,

    /// <summary>
    /// Selects the piix4 any SMBus type option.
    /// </summary>
    Piix4_Any   = 1001,

    /// <summary>
    /// Identifies an unverified controller accessed through the legacy PIIX4 register layout.
    /// </summary>
    Piix4_Experimental = 1998,

    /// <summary>
    /// Selects the piix4 end SMBus type option.
    /// </summary>
    Piix4_End = 1999,

    /// <summary>
    /// Selects the skylake imc SMBus type option.
    /// </summary>
    SkylakeIMC = 2000,

    /// <summary>
    /// Selects the Nuvoton nct679x SMBus type option.
    /// </summary>
    NuvotonNct679x = 3000,
};

static_assert(sizeof(SMBusType) == 2, "Unexpected SMBus type layout.");

/// <summary>
/// Defines the maximum payload in a native SMBus transaction.
/// </summary>
static constexpr uint16_t SMBUS_TRANSFER_MAX_LENGTH = 32;

/// <summary>
/// Selects the address direction for a process-call transaction.
/// </summary>
enum class SMBusTransferAccessKind : uint8_t
{
    /// <summary>
    /// Selects the default SMBus transfer access kind option.
    /// </summary>
    Default = 0x00,

    /// <summary>
    /// Selects the process call read SMBus transfer access kind option.
    /// </summary>
    /// <remarks>
    /// Execute an SMBus process call using the read address direction.
    /// </remarks>
    ProcessCallRead = 0x01,

    /// <summary>
    /// Reads one byte directly from the target using the SMBus receive byte protocol.
    /// </summary>
    ReceiveByte = 0x02,
};

static_assert(sizeof(SMBusTransferAccessKind) == 1, "Unexpected SMBus access kind layout.");

/// <summary>
/// Selects optional SMBus transfer behavior.
/// </summary>
enum SMBusTransferFlags : uint8_t
{
    /// <summary>
    /// Indicates that no SMBus transfer flags option is selected.
    /// </summary>
    None = 0x00,

    /// <summary>
    /// Selects the word swap SMBus transfer flags option.
    /// </summary>
    /// <remarks>
    /// Read data is 16-bit and bytes shall be swapped.
    /// </remarks>
    WordSwap = 0x01,
};

static_assert(sizeof(SMBusTransferFlags) == 1, "Unexpected SMBus flags layout.");

#pragma pack(push, 4)

/// <summary>
/// Describes one discovered SMBus controller.
/// </summary>
struct SMBusDescriptor
{
    /// <summary>
    /// Carries the type value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Unique identifier for the SMBus controller type.
    /// This can be used by the driver or calling application to determine
    /// which specific SMBus controller is present and how to interact with it.
    /// </remarks>
    SMBusType Type;

    /// <summary>
    /// Carries the vendor ID value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Vendor ID according to PCI specifications.
    /// </remarks>
    uint16_t VendorID;

    /// <summary>
    /// Carries the device ID value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Device ID according to PCI specifications.
    /// </remarks>
    uint16_t DeviceID;

    /// <summary>
    /// Carries the PCI base offset value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Offset or selector used by the driver&apos;s backend to obtain the SMBus base address.
    /// For PCI-config based controllers this is the PCI config offset, for example
    /// I801 usually uses 0x20 while classic Piix4 uses 0x90. Some backends may
    /// use this as a backend-specific selector, for example an AMD PMIO register.
    /// </remarks>
    uint8_t PCIBaseOffset;

    /// <summary>
    /// Carries the name value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Human-readable name for the SMBus controller.
    /// </remarks>
    char Name[32];
};

static_assert(sizeof(SMBusDescriptor) == 40, "Unexpected SMBus descriptor layout.");

/// <summary>
/// Carries an SMBus controller identity and capabilities.
/// </summary>
struct SMBusIdentificationResult
{
    /// <summary>
    /// Carries the descriptor value exchanged through the driver I/O control contract.
    /// </summary>
    SMBusDescriptor Descriptor;

    /// <summary>
    /// Carries the PCI address value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// PCI address of the SMBus controller.
    /// </remarks>
    uint32_t PCIAddress;

    /// <summary>
    /// Carries the PCI command value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Raw value of the PCI Command register for the SMBus controller.
    /// </remarks>
    uint16_t PCICommand;

    /// <summary>
    /// Carries the is I/O enabled value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Determines if the SMBus controller is enabled and can be accessed through I/O ports.
    /// If disabled, the SMBus controller cannot be accessed through I/O ports and may not function properly.
    /// </remarks>
    bool IsIOEnabled;

    /// <summary>
    /// Carries the has SPD write protection value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Determines if the controller blocks regular writes to SPD device addresses.
    /// </remarks>
    bool HasSPDWriteProtection;

    /// <summary>
    /// Carries the raw SMBus base address value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Base address of the SMBus controller as read from the PCI configuration space.
    /// </remarks>
    uint16_t RawSMBusBaseAddress;

    /// <summary>
    /// Carries the SMBus base address value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Base address of the SMBus controller after masking out the lower bits.
    /// </remarks>
    uint16_t SMBusBaseAddress;

    /// <summary>
    /// Carries the driver index value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Index assigned by the driver.
    /// Use this to address the SMBus controller in IOCTL calls.
    /// </remarks>
    uint32_t DriverIndex;
};

static_assert(sizeof(SMBusIdentificationResult) == 56, "Unexpected SMBus identification result layout.");

/// <summary>
/// Carries a controller index, device address, command, transfer flags and payload length for one SMBus transaction.
/// </summary>
struct SMBusTransferPacket
{
    /// <summary>
    /// Carries the index value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                  Index;   // SMBus index; please refer to SMBusIdentificationResult::DriverIndex

    /// <summary>
    /// Carries the address value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t                  Address; // Slave address of the target device on the SMBus

    /// <summary>
    /// Carries the command value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t                  Command; // Command or register to read from the target device

    /// <summary>
    /// Carries the access kind value exchanged through the driver I/O control contract.
    /// </summary>
    SMBusTransferAccessKind   AccessKind;

    /// <summary>
    /// Carries the flags value exchanged through the driver I/O control contract.
    /// </summary>
    SMBusTransferFlags        Flags;

    /// <summary>
    /// Carries the length value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t                  Length; // Number of bytes to transfer

    /// <summary>
    /// Carries the data value exchanged through the driver I/O control contract.
    /// </summary>
    /// <remarks>
    /// Large buffer for read / write data.
    /// For read operations, the driver will fill in this buffer with the data read from the SMBus device.
    /// For write operations, the caller should fill in this buffer with the data to be written to the SMBus device.
    /// </remarks>
    uint8_t                   Data[SMBUS_TRANSFER_MAX_LENGTH];
};

static_assert(sizeof(SMBusTransferPacket) == 44, "Unexpected SMBus transfer packet layout.");
static_assert(offsetof(SMBusTransferPacket, AccessKind) == 8, "Unexpected SMBus access kind offset.");
static_assert(offsetof(SMBusTransferPacket, Flags) == 9, "Unexpected SMBus flags offset.");

#pragma pack(pop)
