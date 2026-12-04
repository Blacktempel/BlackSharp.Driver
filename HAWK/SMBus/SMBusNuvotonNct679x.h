// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <SMBusInterface.h>

/// <summary>
/// Implements the secondary SMBus controller embedded in supported Nuvoton NCT679x Super I/O chips.
/// </summary>
class SMBusNuvotonNct679x : public SMBusInterface
{
public:
    /// <summary>
    /// Initializes a new <c>SMBusNuvotonNct679x</c> instance.
    /// </summary>
    /// <param name="smbusBaseAddress">The validated base port of the Nuvoton host-controller register block.</param>
    explicit SMBusNuvotonNct679x(uint16 smbusBaseAddress);

    /// <inheritdoc/>
    NTSTATUS i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values) override;

private:
    /// <inheritdoc/>
    NTSTATUS I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data) override;

    /// <summary>
    /// Resets, programs, executes, and collects one supported NCT679x SMBus transaction.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS Nct679xAccess(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data);

    /// <summary>
    /// Programs address, command, payload, and opcode for a word-data transaction.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS PrepareWordDataAccess(uint8 addr, uint8 read_write, uint8 command, SMBusData* data);

    /// <summary>
    /// Validates a one-to-32-byte block and programs its initial FIFO chunk.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="count">The count used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS PrepareBlockWriteAccess(uint8 addr, uint8 read_write, uint8 command, SMBusData* data, uint8& length, uint8& count);

    /// <summary>
    /// Resets the controller after failure while preserving the original operation status.
    /// </summary>
    /// <param name="failureStatus">The failure status used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AbortTransfer(NTSTATUS failureStatus) const;

    /// <summary>
    /// Polls until the controller returns to manual mode or reports an error.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WaitForManualMode();

    /// <summary>
    /// Polls until the transmit FIFO can accept the next block-write chunk.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WaitForFifoEmpty();

private:
    /// <summary>
    /// Returns the host-data FIFO register port.
    /// </summary>
    /// <returns>The value produced by smbhstdat.</returns>
    FORCEINLINE uint16 SMBHSTDAT() const { return 0x00u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the block-size register port.
    /// </summary>
    /// <returns>The value produced by smbblksz.</returns>
    FORCEINLINE uint16 SMBBLKSZ () const { return 0x01u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the host-command register port.
    /// </summary>
    /// <returns>The value produced by smbhstcmd.</returns>
    FORCEINLINE uint16 SMBHSTCMD() const { return 0x02u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the target-register index port.
    /// </summary>
    /// <returns>The value produced by smbhstidx.</returns>
    FORCEINLINE uint16 SMBHSTIDX() const { return 0x03u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the host-control register port.
    /// </summary>
    /// <returns>The value produced by smbhstctl.</returns>
    FORCEINLINE uint16 SMBHSTCTL() const { return 0x04u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the target-address register port.
    /// </summary>
    /// <returns>The value produced by smbhstadd.</returns>
    FORCEINLINE uint16 SMBHSTADD() const { return 0x05u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the controller clock-divider register port.
    /// </summary>
    /// <returns>The value produced by smbhstclk.</returns>
    FORCEINLINE uint16 SMBHSTCLK() const { return 0x06u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the host-error register port.
    /// </summary>
    /// <returns>The value produced by smbhsterr.</returns>
    FORCEINLINE uint16 SMBHSTERR() const { return 0x09u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the host-status register port.
    /// </summary>
    /// <returns>The value produced by smbhststs.</returns>
    FORCEINLINE uint16 SMBHSTSTS() const { return 0x0Eu + SMBusBaseAddress; }

private:
    /// <summary>
    /// Clock-divider value captured during construction and restored after each reset.
    /// </summary>
    uint8 _Clock;
};
