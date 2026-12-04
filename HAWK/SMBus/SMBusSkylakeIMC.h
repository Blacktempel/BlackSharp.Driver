// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <SMBusInterface.h>

/// <summary>
/// Implements Intel Skylake-family integrated-memory-controller TSOD mailbox transactions.
/// </summary>
class SMBusSkylakeIMC : public SMBusInterface
{
public:
    /// <summary>
    /// Initializes a new <c>SMBusSkylakeIMC</c> instance.
    /// </summary>
    /// <param name="pciAddress">The packed PCI address of the validated IMC function.</param>
    /// <param name="smbusIndex">The IMC channel whose command/status/data register set is used.</param>
    SMBusSkylakeIMC(uint32 pciAddress, uint8 smbusIndex);

    /// <inheritdoc/>
    NTSTATUS i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values) override;

private:
    /// <inheritdoc/>
    NTSTATUS I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data) override;

    /// <summary>
    /// Returns the channel-specific PCI configuration offset of the TSOD command register.
    /// </summary>
    /// <returns>The command register offset in bytes.</returns>
    uint32 GetCmdReg() const;

    /// <summary>
    /// Returns the channel-specific PCI configuration offset of the TSOD status register.
    /// </summary>
    /// <returns>The status register offset in bytes.</returns>
    uint32 GetStsReg() const;

    /// <summary>
    /// Returns the channel-specific PCI configuration offset of the TSOD data register.
    /// </summary>
    /// <returns>The data register offset in bytes.</returns>
    uint32 GetDatReg() const;

    /// <summary>
    /// Transfers a byte or word through the selected IMC mailbox.
    /// </summary>
    /// <param name="command">The SMBus command byte.</param>
    /// <param name="read_write">The read or write direction.</param>
    /// <param name="addr">The 7-bit SMBus device address.</param>
    /// <param name="size">The byte, byte-data, or word-data protocol.</param>
    /// <param name="data">The payload buffer. A byte write accepts a null pointer.</param>
    /// <returns>STATUS_SUCCESS or the first preparation or transfer error.
    /// Returns a restoration error if the transfer succeeds but restoration fails.</returns>
    NTSTATUS imcAccess(uint16 command, uint8 read_write, uint16 addr, SMBusProtocol size, SMBusData* data);

    /// <summary>
    /// Waits for BUSY to clear.
    /// Clears TSOD_ACTIVE and GO when the saved command has TSOD_ACTIVE set.
    /// </summary>
    /// <param name="oldCommand">The saved command register value.</param>
    /// <returns>STATUS_SUCCESS if the mailbox is ready.
    /// Returns STATUS_IO_TIMEOUT if BUSY persists or the prepared fields fail to appear.
    /// Returns STATUS_DEVICE_NOT_READY for an all-ones saved command or status sample.
    /// Propagates PCI access errors or command comparison failures.</returns>
    NTSTATUS ClearTsodStateIfNeeded(uint32 oldCommand);

    /// <summary>
    /// Reads the command register.
    /// Compares its software-controlled fields with the expected fields.
    /// </summary>
    /// <param name="expectedCommand">The reference value for the field comparison.</param>
    /// <param name="command">Receives the value read from the command register.</param>
    /// <returns>STATUS_SUCCESS for matching fields, STATUS_DEVICE_BUSY for a mismatch, or STATUS_DEVICE_NOT_READY for an all-ones register.
    /// Propagates PCI read errors.</returns>
    NTSTATUS ReadMatchingCommand(uint32 expectedCommand, uint32& command) const;

    /// <summary>
    /// Writes the saved command with GO clear if the current command fields match and the mailbox is idle.
    /// </summary>
    /// <param name="expectedCommand">The reference value for the comparison with the current command fields.</param>
    /// <param name="savedCommand">The command register value to restore with GO clear.</param>
    /// <returns>STATUS_SUCCESS if the write succeeds.
    /// Returns STATUS_DEVICE_BUSY for active BUSY or GO bits or a command field mismatch.
    /// Propagates PCI access errors or an unavailable command register.</returns>
    NTSTATUS RestoreCommand(uint32 expectedCommand, uint32 savedCommand) const;

    /// <summary>
    /// Polls for completion with BUSY and GO clear.
    /// Compares the command fields when an idle status reports completion or an error.
    /// </summary>
    /// <param name="submittedCommand">The reference value for the command field comparison.</param>
    /// <param name="expectedDoneBit">The read or write completion bit to check.</param>
    /// <param name="retries">The maximum number of status polls.</param>
    /// <param name="lastStatus">Receives the last status register sample.</param>
    /// <returns>STATUS_SUCCESS for completion or STATUS_NO_SUCH_DEVICE for a transfer error.
    /// Returns STATUS_IO_TIMEOUT when the poll limit is reached.
    /// Returns STATUS_DEVICE_NOT_READY for an all-ones status sample.
    /// Propagates PCI read errors or command comparison failures.</returns>
    NTSTATUS PollTransfer(uint32 submittedCommand, uint32 expectedDoneBit, int retries, uint32& lastStatus) const;

    /// <summary>
    /// Polls for transfer completion.
    /// Attempts one recovery toggle after a timeout with BUSY set and the transfer-error bit clear.
    /// </summary>
    /// <param name="submittedCommand">The issued command. Receives the updated command after a successful recovery write.</param>
    /// <param name="expectedDoneBit">The read or write completion bit to check.</param>
    /// <returns>The result of the last poll or the command verification or write error from recovery.</returns>
    NTSTATUS WaitTransferComplete(uint32& submittedCommand, uint32 expectedDoneBit) const;

public:
    /// <summary>
    /// IMC channel index used to select the channel-specific mailbox register set.
    /// </summary>
    uint8 SMBusIndex;

private:
    /// <summary>
    /// Packed PCI address of the validated IMC function.
    /// </summary>
    uint32 _PCIAddress;
};
