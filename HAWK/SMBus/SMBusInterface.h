// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <KernelString.h>
#include <Limits.h>
#include <PciVendorIdentifiers.h>

/// <summary>
/// Maximum SMBus block payload defined by the protocol.
/// </summary>
constexpr auto I2C_SMBUS_BLOCK_MAX = 32;

/// <summary>
/// Largest valid 7-bit SMBus target address.
/// </summary>
constexpr auto I2C_SMBUS_ADDRESS_MAX = 0x7F;

/// <summary>
/// Largest command value representable by an SMBus command byte.
/// </summary>
constexpr auto I2C_SMBUS_COMMAND_MAX = 0xFF;

/// <summary>
/// Transfer-direction selector for reads.
/// </summary>
constexpr auto I2C_SMBUS_READ  = 1;

/// <summary>
/// Transfer-direction selector for writes.
/// </summary>
constexpr auto I2C_SMBUS_WRITE = 0;

/// <summary>
/// Common upper bound for controller polling loops.
/// </summary>
constexpr auto MAX_RETRIES = 450;

/// <summary>
/// Identifies the SMBus transaction shape using the existing numeric protocol selectors.
/// </summary>
enum class SMBusProtocol : int32
{
    /// <summary>
    /// Protocol selector for a payload-free quick command.
    /// </summary>
    Quick            = 0,

    /// <summary>
    /// Protocol selector for a send/receive-byte transaction.
    /// </summary>
    Byte             = 1,

    /// <summary>
    /// Protocol selector for a command plus one data byte.
    /// </summary>
    ByteData         = 2,

    /// <summary>
    /// Protocol selector for a command plus one data word.
    /// </summary>
    WordData         = 3,

    /// <summary>
    /// Protocol selector for a write-word/read-word process call.
    /// </summary>
    ProcessCall      = 4,

    /// <summary>
    /// Protocol selector for a variable-length SMBus block transaction.
    /// </summary>
    BlockData        = 5,

    /// <summary>
    /// Legacy protocol selector for an incompatible I2C block implementation.
    /// </summary>
    I2CBlockBroken   = 6,

    /// <summary>
    /// SMBus 2.0 protocol selector for a block process call.
    /// </summary>
    BlockProcessCall = 7,

    /// <summary>
    /// Protocol selector for a fixed-length I2C block transaction.
    /// </summary>
    I2CBlockData     = 8
};

/// <summary>
/// Stores the byte, word, or length-prefixed block payload of one SMBus transaction.
/// </summary>
union SMBusData
{
    /// <summary>
    /// Single-byte payload.
    /// </summary>
    uint8  Byte;

    /// <summary>
    /// Little-endian word payload.
    /// </summary>
    uint16 Word;

    /// <summary>
    /// Length-prefixed block payload with controller working space.
    /// </summary>
    uint8  Block[I2C_SMBUS_BLOCK_MAX + 2];
};

/// <summary>
/// Defines the native contract for SMBus operations.
/// </summary>
class SMBusInterface
{
protected:
    /// <summary>
    /// Initializes a new <c>SMBusInterface</c> instance.
    /// </summary>
    SMBusInterface();

public:
    /// <summary>
    /// Releases resources held by the <c>SMBusInterface</c> instance.
    /// </summary>
    virtual ~SMBusInterface() = default;

public:
    /// <summary>
    /// Reports whether firmware has enabled controller-level SPD write protection.
    /// </summary>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    FORCEINLINE bool HasSPDWriteProtectionEnabled() const
    {
        return HasSPDWriteProtection;
    }

    /// <summary>
    /// Sends an SMBus quick command carrying only the direction bit.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_write_quick(uint16 addr, uint8 value);

    /// <summary>
    /// Receives one byte through the SMBus byte protocol.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_read_byte(uint16 addr, uint8& value);

    /// <summary>
    /// Sends one byte in the command position through the SMBus byte protocol.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_write_byte(uint16 addr, uint8 value);

    /// <summary>
    /// Reads one byte from a target command/register.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_read_byte_data(uint16 addr, uint16 command, uint8& value);

    /// <summary>
    /// Writes one byte to a target command/register.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_write_byte_data(uint16 addr, uint16 command, uint8 value);

    /// <summary>
    /// Reads one little-endian word from a target command/register.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_read_word_data(uint16 addr, uint16 command, uint16& value);

    /// <summary>
    /// Reads one word and swaps its byte order for big-endian device registers.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_read_word_data_swapped(uint16 addr, uint16 command, uint16& value);

    /// <summary>
    /// Writes one little-endian word to a target command/register.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_write_word_data(uint16 addr, uint16 command, uint16 value);

    /// <summary>
    /// Byte-swaps and writes one word to a big-endian device register.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_write_word_data_swapped(uint16 addr, uint16 command, uint16 value);

    /// <summary>
    /// Writes one word and reads the target's word response as a single SMBus process call.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <param name="valueOut">The value out used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_proc_call(uint16 addr, uint8 read_write, uint16 command, uint16 value, uint16* valueOut = nullptr);

    /// <summary>
    /// Reads an SMBus block through the controller-specific implementation.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="values">The values used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    virtual NTSTATUS i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8 *values) = 0;

    /// <summary>
    /// Validates a one-to-32-byte payload and sends it as a length-prefixed SMBus block.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="values">The values used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_write_block_data(uint16 addr, uint16 command, uint8 length, const uint8* values);

protected:
    /// <summary>
    /// Executes one controller-specific SMBus protocol transaction.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    virtual NTSTATUS I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data) = 0;

    /// <summary>
    /// Checks the seven-bit device address, read/write direction and one-byte command value.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ValidateTransferParameters(uint16 addr, uint8 read_write, uint16 command);

    /// <summary>
    /// Validates the requested one-to-32-byte block and reads it through the selected controller protocol.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="values">The values used by the operation.</param>
    /// <param name="protocol">The protocol used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadBlockDataUsingProtocol(uint16 addr, uint16 command, uint8 length, uint8* values, SMBusProtocol protocol);

    /// <summary>
    /// Emulates a block read by issuing consecutive word reads where native block reads are unavailable.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="values">The values used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadBlockDataByWord(uint16 addr, uint16 command, uint8 length, uint8* values);

private:
    /// <summary>
    /// Serializes a complete controller-specific transaction on this interface.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i2c_smbus_xfer_call(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data);

protected:
    /// <summary>
    /// Human-readable controller name.
    /// </summary>
    wstring DeviceName;

    /// <summary>
    /// Logical controller or channel identifier.
    /// </summary>
    int32   PortID;

    /// <summary>
    /// PCI device identifier reported during discovery.
    /// </summary>
    int32   PCIDevice;

    /// <summary>
    /// PCI vendor identifier reported during discovery.
    /// </summary>
    int32   PCIVendor;

    /// <summary>
    /// PCI subsystem device identifier reported during discovery.
    /// </summary>
    int32   PCISubsystemDevice;

    /// <summary>
    /// PCI subsystem vendor identifier reported during discovery.
    /// </summary>
    int32   PCISubsystemVendor;

    /// <summary>
    /// Validated base port of the controller's I/O register window.
    /// </summary>
    uint16  SMBusBaseAddress;

    /// <summary>
    /// Whether controller-level SPD writes are disabled by firmware.
    /// </summary>
    bool HasSPDWriteProtection;

private:
    /// <summary>
    /// Serializes complete register-programming and polling sequences on this controller.
    /// </summary>
    FAST_MUTEX SMBusMutex;
};
