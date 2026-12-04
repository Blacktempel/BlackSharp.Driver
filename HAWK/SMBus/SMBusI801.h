// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <SMBusInterface.h>

/// <summary>
/// Implements Intel I801-compatible SMBus host-controller transactions through an I/O register block.
/// </summary>
class SMBusI801 : public SMBusInterface
{
public:
    /// <summary>
    /// Initializes a new <c>SMBusI801</c> instance.
    /// </summary>
    /// <param name="pciAddress">The packed PCI address of the validated I801 function.</param>
    /// <param name="smbusBaseAddress">The validated base port of the host-controller register block.</param>
    SMBusI801(uint32 pciAddress, uint16 smbusBaseAddress);

    /// <inheritdoc/>
    NTSTATUS i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values) override;

private:
    /// <inheritdoc/>
    NTSTATUS I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data) override;

    /// <summary>
    /// Programs, executes, and collects one supported I801 SMBus protocol transaction.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801Access(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data);

    /// <summary>
    /// Claims or releases the controller's software-ownership status bit.
    /// </summary>
    /// <param name="inUse">The in use used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801InUse(bool inUse);

    /// <summary>
    /// Verifies that the host is idle and clears stale terminal status before a transaction.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801CheckPre();

    /// <summary>
    /// Configures auxiliary control and executes a byte-by-byte I801 block transfer.
    /// </summary>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="hwpec">The hwpec used by the operation.</param>
    /// <param name="hostStatus">The host status used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801BlockTransaction(SMBusData* data, uint8 read_write, SMBusProtocol command, int32 hwpec, uint8& hostStatus);

    /// <summary>
    /// Feeds or drains the block-data register as each BYTE_DONE event pauses the controller.
    /// </summary>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="hostStatus">The host status used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801BlockTransactionByteByByte(SMBusData* data, uint8 read_write, SMBusProtocol command, uint8& hostStatus);

    /// <summary>
    /// Polls until BYTE_DONE or a terminal host status appears.
    /// </summary>
    /// <param name="hostStatus">The host status used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801WaitByteDone(uint8& hostStatus);

    /// <summary>
    /// Aborts a stuck host transaction and clears the resulting recovery status.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801Kill();

    /// <summary>
    /// Converts I801 terminal status bits into a precise NTSTATUS result.
    /// </summary>
    /// <param name="hostStatus">The host status used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801HostStatusToNTStatus(uint8 hostStatus);

    /// <summary>
    /// Polls for transaction completion using a transfer-length-dependent timeout.
    /// </summary>
    /// <param name="hostStatus">The host status used by the operation.</param>
    /// <param name="transferLength">The transfer length used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801WaitIntr(uint8& hostStatus, int32 transferLength);

    /// <summary>
    /// Starts one non-block I801 protocol and restores the previous interrupt-control state.
    /// </summary>
    /// <param name="xact">The xact used by the operation.</param>
    /// <param name="hostStatus">The host status used by the operation.</param>
    /// <param name="transferLength">The transfer length used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS i801Transaction(int32 xact, uint8& hostStatus, int32 transferLength);

private:
    /// <summary>
    /// Returns the host-status register port.
    /// </summary>
    /// <returns>The value produced by smbhststs.</returns>
    FORCEINLINE uint16 SMBHSTSTS () const
    {
        return 0u + SMBusBaseAddress;
    }

    /// <summary>
    /// Returns the host-control register port.
    /// </summary>
    /// <returns>The value produced by smbhstcnt.</returns>
    FORCEINLINE uint16 SMBHSTCNT () const
    {
        return 2u + SMBusBaseAddress;
    }

    /// <summary>
    /// Returns the host-command register port.
    /// </summary>
    /// <returns>The value produced by smbhstcmd.</returns>
    FORCEINLINE uint16 SMBHSTCMD () const
    {
        return 3u + SMBusBaseAddress;
    }

    /// <summary>
    /// Returns the target-address register port.
    /// </summary>
    /// <returns>The value produced by smbhstadd.</returns>
    FORCEINLINE uint16 SMBHSTADD () const
    {
        return 4u + SMBusBaseAddress;
    }

    /// <summary>
    /// Returns the low host-data register port.
    /// </summary>
    /// <returns>The value produced by smbhstdat0.</returns>
    FORCEINLINE uint16 SMBHSTDAT0() const
    {
        return 5u + SMBusBaseAddress;
    }

    /// <summary>
    /// Returns the high host-data register port.
    /// </summary>
    /// <returns>The value produced by smbhstdat1.</returns>
    FORCEINLINE uint16 SMBHSTDAT1() const
    {
        return 6u + SMBusBaseAddress;
    }

    /// <summary>
    /// Returns the block-data FIFO register port.
    /// </summary>
    /// <returns>The value produced by smbblkdat.</returns>
    FORCEINLINE uint16 SMBBLKDAT () const
    {
        return 7u + SMBusBaseAddress;
    }

    /// <summary>
    /// Returns the packet-error-code register port available on ICH3 and later.
    /// </summary>
    /// <returns>The value produced by smbpec.</returns>
    FORCEINLINE uint16 SMBPEC    () const
    {
        return 8u + SMBusBaseAddress;
    } // ICH3 and later

    /// <summary>
    /// Returns the auxiliary-status register port available on ICH4 and later.
    /// </summary>
    /// <returns>The value produced by smbauxsts.</returns>
    FORCEINLINE uint16 SMBAUXSTS () const
    {
        return 12u + SMBusBaseAddress;
    } // ICH4 and later

    /// <summary>
    /// Returns the auxiliary-control register port available on ICH4 and later.
    /// </summary>
    /// <returns>The value produced by smbauxctl.</returns>
    FORCEINLINE uint16 SMBAUXCTL () const
    {
        return 13u + SMBusBaseAddress;
    } // ICH4 and later

    /// <summary>
    /// Returns the slave-status register port available on ICH3 and later.
    /// </summary>
    /// <returns>The value produced by smbslvsts.</returns>
    FORCEINLINE uint16 SMBSLVSTS () const
    {
        return 16u + SMBusBaseAddress;
    } // ICH3 and later

    /// <summary>
    /// Returns the slave-command register port available on ICH3 and later.
    /// </summary>
    /// <returns>The value produced by smbslvcmd.</returns>
    FORCEINLINE uint16 SMBSLVCMD () const
    {
        return 17u + SMBusBaseAddress;
    } // ICH3 and later

    /// <summary>
    /// Returns the notify-device-address register port available on ICH3 and later.
    /// </summary>
    /// <returns>The value produced by smbntfdadd.</returns>
    FORCEINLINE uint16 SMBNTFDADD() const
    {
        return 20u + SMBusBaseAddress;
    } // ICH3 and later

private:
    /// <summary>
    /// Packed PCI address used to inspect controller configuration and ownership state.
    /// </summary>
    uint32 _PCIAddress;
};
