// SPDX-License-Identifier: MPL-2.0

#include <SMBusI801.h>
#include <Device.h>
#include <Core.h>

/// <summary>
/// PCI configuration offset of Intel's SMBus host-configuration register.
/// </summary>
constexpr auto SMBHSTCFG = 0x040;

/// <summary>
/// Host-configuration bit that enables the I801 SMBus controller.
/// </summary>
constexpr auto SMBHSTCFG_HST_EN = 1 << 0;

/// <summary>
/// Host-configuration bit indicating firmware-enforced SPD write protection.
/// </summary>
constexpr auto SMBHSTCFG_SPD_WD = 1 << 4;

/// <summary>
/// Auxiliary-control bit enabling packet-error checking.
/// </summary>
constexpr auto SMBAUXCTL_CRC  = 1 << 0;

/// <summary>
/// Auxiliary-control bit enabling the 32-byte block buffer.
/// </summary>
constexpr auto SMBAUXCTL_E32B = 1 << 1;

/// <summary>
/// Host-control bit enabling interrupt-driven completion.
/// </summary>
constexpr auto SMBHSTCNT_INTREN    = 1 << 0;

/// <summary>
/// Host-control bit that aborts the active transaction.
/// </summary>
constexpr auto SMBHSTCNT_KILL      = 1 << 1;

/// <summary>
/// Host-control bit that marks the final byte of an I2C block read.
/// </summary>
constexpr auto SMBHSTCNT_LAST_BYTE = 1 << 5;

/// <summary>
/// Host-control bit that starts the programmed transaction.
/// </summary>
constexpr auto SMBHSTCNT_START     = 1 << 6;

/// <summary>
/// Host-control bit enabling packet-error checking on ICH3 and newer.
/// </summary>
constexpr auto SMBHSTCNT_PEC_EN    = 1 << 7; // ICH3 and later

/// <summary>
/// Host-status bit indicating that the next block byte is ready.
/// </summary>
constexpr auto SMBHSTSTS_BYTE_DONE    = 1 << 7;

/// <summary>
/// Host-status semaphore bit indicating ownership by another software agent.
/// </summary>
constexpr auto SMBHSTSTS_INUSE_STS    = 1 << 6;

/// <summary>
/// Host-status bit reporting an asserted SMBALERT# signal.
/// </summary>
constexpr auto SMBHSTSTS_SMBALERT_STS = 1 << 5;

/// <summary>
/// Host-status bit reporting a controller failure.
/// </summary>
constexpr auto SMBHSTSTS_FAILED       = 1 << 4;

/// <summary>
/// Host-status bit reporting a bus collision or protocol error.
/// </summary>
constexpr auto SMBHSTSTS_BUS_ERR      = 1 << 3;

/// <summary>
/// Host-status bit reporting a target-device error or missing acknowledgement.
/// </summary>
constexpr auto SMBHSTSTS_DEV_ERR      = 1 << 2;

/// <summary>
/// Host-status bit reporting normal transaction completion.
/// </summary>
constexpr auto SMBHSTSTS_INTR         = 1 << 1;

/// <summary>
/// Host-status bit indicating that the controller is executing a transaction.
/// </summary>
constexpr auto SMBHSTSTS_HOST_BUSY    = 1 << 0;

/// <summary>
/// Combines all I801 terminal error bits.
/// </summary>
constexpr auto STATUS_ERROR_FLAGS = (SMBHSTSTS_FAILED | SMBHSTSTS_BUS_ERR | SMBHSTSTS_DEV_ERR);

/// <summary>
/// Combines all write-one-to-clear completion and error bits handled by the transfer loop.
/// </summary>
constexpr auto STATUS_FLAGS       = (SMBHSTSTS_BYTE_DONE | SMBHSTSTS_INTR | STATUS_ERROR_FLAGS);

/// <summary>
/// Maximum polls while waiting for the I801 software semaphore.
/// </summary>
constexpr auto I801_INUSE_RETRIES     = 320;

/// <summary>
/// Delay, in microseconds, between I801 software-semaphore polls.
/// </summary>
constexpr auto I801_INUSE_DELAY_US    = 250;

/// <summary>
/// Maximum polls while waiting for the next byte of an I2C block transfer.
/// </summary>
constexpr auto I801_BYTE_DONE_RETRIES = 8000;

/// <summary>
/// Identifies the I801 host-control transaction encoding.
/// </summary>
enum class I801HostProtocol : int32
{
    /// <summary>
    /// Host-control encoding for an SMBus quick transaction.
    /// </summary>
    Quick            = 0x00,

    /// <summary>
    /// Host-control encoding for an SMBus send/receive-byte transaction.
    /// </summary>
    Byte             = 0x04,

    /// <summary>
    /// Host-control encoding for an SMBus byte-data transaction.
    /// </summary>
    ByteData         = 0x08,

    /// <summary>
    /// Host-control encoding for an SMBus word-data transaction.
    /// </summary>
    WordData         = 0x0C,

    /// <summary>
    /// Host-control encoding for an atomic SMBus process call.
    /// </summary>
    ProcessCall      = 0x10,

    /// <summary>
    /// Host-control encoding for an SMBus block-data transaction.
    /// </summary>
    BlockData        = 0x14,

    /// <summary>
    /// Host-control encoding for a fixed-length I2C block transaction on ICH5 and newer.
    /// </summary>
    I2CBlockData     = 0x18,

    /// <summary>
    /// Reserved host-control encoding for the unsupported SMBus block process call.
    /// </summary>
    BlockProcessCall = 0x1C
};

/// <summary>
/// Reads the I801 host configuration and reports whether firmware locked SPD writes.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
static bool CheckSPDWriteProtection(uint32 pciAddress)
{
    uint16 hostConfig = 0;

    // Read the firmware-owned SPD write-disable bit from PCI configuration space.
    auto   status     = Device::ReadPciConfigUInt16(pciAddress, SMBHSTCFG, hostConfig);

    if (NT_SUCCESS(status))
    {
        return (hostConfig & SMBHSTCFG_SPD_WD) != 0;
    }

    return false;
}

/// <inheritdoc/>
SMBusI801::SMBusI801(uint32 pciAddress, uint16 smbusBaseAddress)
{
    // Retain both discovery coordinates: PCI configuration controls host features, while transactions use the I/O BAR.
    _PCIAddress           = pciAddress;
    SMBusBaseAddress      = smbusBaseAddress;
    HasSPDWriteProtection = CheckSPDWriteProtection(pciAddress);

    PCIVendor = PciVendorIdentifiers::IntelVendorID;
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values)
{
    return ReadBlockDataUsingProtocol(addr, command, length, values, SMBusProtocol::I2CBlockData);
}

/// <inheritdoc/>
NTSTATUS SMBusI801::I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data)
{
    // Reject values that cannot be represented by the eight-bit controller registers before narrowing them below.
    const auto validationStatus = ValidateTransferParameters(addr, read_write, command);

    if (!NT_SUCCESS(validationStatus))
    {
        return validationStatus;
    }

    auto status = i801Access(static_cast<uint8>(addr), read_write, static_cast<uint8>(command), size, data);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_ERROR("I801 access failed. Address: 0x%02X, Command: 0x%02X, Size: %d, Status: 0x%08X\n", addr, command, static_cast<int32>(size), status);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i801Access(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data)
{
    // INUSE is the controller's software semaphore. Every exit after acquisition converges on the unlock label.
    auto             status         = i801InUse(true);
    uint8            hostStatus     = 0;
    bool             inUseAcquired  = false;
    bool             block          = false;
    uint8            temp           = 0;
    I801HostProtocol xact           = I801HostProtocol::Quick;
    int32            transferLength = 1;
    int32            hwpec          = 0;

    if (!NT_SUCCESS(status))
    {
        goto unlock;
    }

    inUseAcquired = true;

    // Clear errors or recover an abandoned transfer before programming registers for a new request.
    status = i801CheckPre();

    if (!NT_SUCCESS(status))
    {
        goto unlock;
    }

    // Translate the Linux-style SMBus operation into the I801 register layout without starting the controller yet.
    switch (size)
    {
        case SMBusProtocol::Quick:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>(((addr & 0x7F) << 1) | (read_write & 0x01)));
            xact           = I801HostProtocol::Quick;
            transferLength = 1;
        } break;
        case SMBusProtocol::Byte:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>(((addr & 0x7F) << 1) | (read_write & 0x01)));

            if (read_write == I2C_SMBUS_WRITE)
            {
                Device::WriteIoPortUInt8(SMBHSTCMD(), command);
            }

            xact           = I801HostProtocol::Byte;
            transferLength = 1;
        } break;
        case SMBusProtocol::ByteData:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>(((addr & 0x7F) << 1) | (read_write & 0x01)));
            Device::WriteIoPortUInt8(SMBHSTCMD(), command);

            if (read_write == I2C_SMBUS_WRITE)
            {
                Device::WriteIoPortUInt8(SMBHSTDAT0(), data->Byte);
            }

            xact           = I801HostProtocol::ByteData;
            transferLength = 2;
        } break;
        case SMBusProtocol::WordData:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>(((addr & 0x7F) << 1) | (read_write & 0x01)));
            Device::WriteIoPortUInt8(SMBHSTCMD(), command);

            if (read_write == I2C_SMBUS_WRITE)
            {
                Device::WriteIoPortUInt8(SMBHSTDAT0(), static_cast<uint8>(data->Word & 0xFF));
                Device::WriteIoPortUInt8(SMBHSTDAT1(), static_cast<uint8>((data->Word & 0xFF00) >> 8));
            }

            xact           = I801HostProtocol::WordData;
            transferLength = 3;
        } break;
        case SMBusProtocol::ProcessCall:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>(((addr & 0x7F) << 1) | (read_write & 0x01)));
            Device::WriteIoPortUInt8(SMBHSTCMD(), command);

            Device::WriteIoPortUInt8(SMBHSTDAT0(), static_cast<uint8>(data->Word & 0xFF));
            Device::WriteIoPortUInt8(SMBHSTDAT1(), static_cast<uint8>((data->Word & 0xFF00) >> 8));

            xact           = I801HostProtocol::ProcessCall;
            transferLength = 3;
        } break;
        case SMBusProtocol::BlockData:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>(((addr & 0x7F) << 1) | (read_write & 0x01)));
            Device::WriteIoPortUInt8(SMBHSTCMD(), command);

            block = true;
        } break;
        case SMBusProtocol::I2CBlockData:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>(((addr & 0x7F) << 1) | (read_write & 0x01)));

            if (read_write == I2C_SMBUS_READ)
            {
                Device::WriteIoPortUInt8(SMBHSTDAT1(), command);
            }
            else
            {
                Device::WriteIoPortUInt8(SMBHSTCMD(), command);
            }

            block = true;
        } break;
        default:
        {
            status = STATUS_NOT_SUPPORTED;
            goto unlock;
        }
    }

    // PEC is not part of this API contract. Clear it so firmware or another owner cannot alter transfer framing.
    Device::ReadIoPortUInt8(SMBAUXCTL(), temp);
    Device::WriteIoPortUInt8(SMBAUXCTL(), static_cast<uint8>(temp & ~(SMBAUXCTL_CRC)));

    if (block)
    {
        // Block transfers require BYTE_DONE handshaking for every payload byte.
        status = i801BlockTransaction(data, read_write, size, hwpec, hostStatus);
    }
    else
    {
        status = i801Transaction(static_cast<int32>(xact), hostStatus, transferLength);
    }

    // Always return auxiliary control to the subset expected by the byte-by-byte implementation.
    temp = 0;
    Device::ReadIoPortUInt8(SMBAUXCTL(), temp);
    Device::WriteIoPortUInt8(SMBAUXCTL(), static_cast<uint8>(temp & ~(SMBAUXCTL_CRC | SMBAUXCTL_E32B)));

    if (!NT_SUCCESS(status))
    {
        i801Kill();
        goto unlock;
    }

    // Convert controller-specific completion bits once before deciding whether a read payload is available.
    status = i801HostStatusToNTStatus(hostStatus);

    if (block || !NT_SUCCESS(status) || read_write == I2C_SMBUS_WRITE || xact == I801HostProtocol::Quick)
    {
        goto unlock;
    }

    // The transaction register identifies where the controller placed the result of a successful read.
    switch (xact)
    {
        case I801HostProtocol::Byte:
        case I801HostProtocol::ByteData:
        {
            status = Device::ReadIoPortUInt8(SMBHSTDAT0(), data->Byte);
        } break;
        case I801HostProtocol::WordData:
        case I801HostProtocol::ProcessCall:
        {
            uint8 tempLow  = 0;
            uint8 tempHigh = 0;

            status = Device::ReadIoPortUInt8(SMBHSTDAT0(), tempLow);

            if (NT_SUCCESS(status))
            {
                status = Device::ReadIoPortUInt8(SMBHSTDAT1(), tempHigh);
            }

            data->Word = static_cast<uint16>(tempLow + (tempHigh << 8));
        } break;
    }

unlock:
    if (inUseAcquired)
    {
        // Preserve the original transaction failure; report an unlock failure only when the transfer itself succeeded.
        const auto unlockStatus = i801InUse(false);

        if (NT_SUCCESS(status) && !NT_SUCCESS(unlockStatus))
        {
            status = unlockStatus;
        }
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i801InUse(bool inUse)
{
    if (!inUse)
    {
        // Writing one clears INUSE and any terminal status bits according to the I801 write-one-to-clear semantics.
        return Device::WriteIoPortUInt8(SMBHSTSTS(), static_cast<uint8>(SMBHSTSTS_INUSE_STS | STATUS_FLAGS));
    }

    uint8 value = 0;

    // Retry ownership changes until the I801 in-use flag reflects the requested state.
    for (int32 retry = 0; retry < I801_INUSE_RETRIES; ++retry)
    {
        const auto status = Device::ReadIoPortUInt8(SMBHSTSTS(), value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((value & SMBHSTSTS_INUSE_STS) == 0)
        {
            return STATUS_SUCCESS;
        }

        sleepUs(I801_INUSE_DELAY_US);
    }

    return STATUS_IO_TIMEOUT;
}

/// <inheritdoc/>
/// <remarks>
/// Make sure the SMBus host is ready to start transmitting.
/// </remarks>
NTSTATUS SMBusI801::i801CheckPre()
{
    // Clear stale completion state and recover an abandoned transaction before accepting a new command.
    uint8 value = 0;

    auto status = Device::ReadIoPortUInt8(SMBHSTSTS(), value);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((value & SMBHSTSTS_HOST_BUSY) != 0)
    {
        // A released software semaphore together with HOST_BUSY/BYTE_DONE is a
        // stale byte-by-byte transaction left by an interrupted previous caller.
        // Abort it before starting the new transaction so the backend is re-entrant.
        status = i801Kill();

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = Device::ReadIoPortUInt8(SMBHSTSTS(), value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((value & SMBHSTSTS_HOST_BUSY) != 0)
        {
            return STATUS_DEVICE_BUSY;
        }
    }

    value &= STATUS_FLAGS;

    if (value != 0)
    {
        status = Device::WriteIoPortUInt8(SMBHSTSTS(), value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i801BlockTransaction(SMBusData* data, uint8 read_write, SMBusProtocol command, int32 hwpec, uint8& hostStatus)
{
    // Writes and fixed-length I2C reads carry a caller length; SMBus reads obtain their actual length from the device.
    if (read_write == I2C_SMBUS_WRITE || command == SMBusProtocol::I2CBlockData)
    {
        if (data->Block[0] < 1)
        {
            data->Block[0] = 1;
        }

        if (data->Block[0] > I2C_SMBUS_BLOCK_MAX)
        {
            data->Block[0] = I2C_SMBUS_BLOCK_MAX;
        }
    }
    else
    {
        data->Block[0] = I2C_SMBUS_BLOCK_MAX; // max for SMBus block reads
    }

    UNREFERENCED_PARAMETER(hwpec);

    return i801BlockTransactionByteByByte(data, read_write, command, hostStatus);
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i801Transaction(int32 xact, uint8& hostStatus, int32 transferLength)
{
    // Polling and interrupt completion must not be enabled together, so temporarily mask the controller interrupt.
    uint8 oldHostControl = 0;
    auto  status         = Device::ReadIoPortUInt8(SMBHSTCNT(), oldHostControl);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = Device::WriteIoPortUInt8(SMBHSTCNT(), static_cast<uint8>(oldHostControl & ~(SMBHSTCNT_INTREN)));

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Publish protocol bits together with START; this write hands the prepared registers to hardware.
    status = Device::WriteIoPortUInt8(SMBHSTCNT(), static_cast<uint8>(xact | SMBHSTCNT_START));

    if (NT_SUCCESS(status))
    {
        status = i801WaitIntr(hostStatus, transferLength);
    }

    // Restore the exact previous control byte even after a timeout to avoid changing firmware-owned configuration.
    Device::WriteIoPortUInt8(SMBHSTCNT(), oldHostControl);

    return status;
}

/// <inheritdoc/>
/// <remarks>
/// For byte-by-byte block transactions:
/// I2C write uses cmd = I801HostProtocol::BlockData and I2C_EN = 1.
/// I2C read uses cmd = I801HostProtocol::I2CBlockData.
/// </remarks>
NTSTATUS SMBusI801::i801BlockTransactionByteByByte(SMBusData* data, uint8 read_write, SMBusProtocol command, uint8& hostStatus)
{
    // BYTE_DONE is the pacing signal: only touch the block-data register while the controller is waiting for software.
    auto status = i801CheckPre();

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    auto length = data->Block[0];

    if (read_write == I2C_SMBUS_WRITE)
    {
        // The controller needs the announced length and first byte before START is asserted.
        Device::WriteIoPortUInt8(SMBHSTDAT0(), length);
        Device::WriteIoPortUInt8(SMBBLKDAT(), data->Block[1]);
    }

    int32 smbCmd = static_cast<int32>(command == SMBusProtocol::I2CBlockData && read_write == I2C_SMBUS_READ
                 ? I801HostProtocol::I2CBlockData
                 : I801HostProtocol::BlockData);

    if (length == 1 && read_write == I2C_SMBUS_READ)
    {
        // A one-byte read is already at its final byte when the transaction starts.
        smbCmd |= SMBHSTCNT_LAST_BYTE;
    }

    // START the byte-by-byte state machine only after length and the first write byte are ready.
    status = Device::WriteIoPortUInt8(SMBHSTCNT(), static_cast<uint8>(smbCmd | SMBHSTCNT_START));

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Transfer every block byte through the controller's byte-done handshake.
    for (int32 i = 1; i <= length; ++i)
    {

        status = i801WaitByteDone(hostStatus);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (hostStatus != 0)
        {
            return i801HostStatusToNTStatus(hostStatus);
        }

        if (i == 1 && read_write == I2C_SMBUS_READ && command != SMBusProtocol::I2CBlockData)
        {
            // Standard SMBus block reads return their length as the first controller data value.
            status = Device::ReadIoPortUInt8(SMBHSTDAT0(), length);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (length < 1 || length > I2C_SMBUS_BLOCK_MAX)
            {
                return STATUS_DEVICE_PROTOCOL_ERROR;
            }

            data->Block[0] = length;
        }

        if (read_write == I2C_SMBUS_READ)
        {
            status = Device::ReadIoPortUInt8(SMBBLKDAT(), data->Block[i]);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (i == length - 1)
            {
                // LAST_BYTE must be visible one byte early so hardware emits NACK after the final byte.
                status = Device::WriteIoPortUInt8(SMBHSTCNT(), static_cast<uint8>(smbCmd | SMBHSTCNT_LAST_BYTE));

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                // Force an ordered readback before clearing BYTE_DONE. This makes
                // LAST_BYTE visible to the controller before the final byte starts.
                uint8 hostControl = 0;

                status = Device::ReadIoPortUInt8(SMBHSTCNT(), hostControl);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                if ((hostControl & SMBHSTCNT_LAST_BYTE) == 0)
                {
                    return STATUS_IO_DEVICE_ERROR;
                }
            }
        }

        if (read_write == I2C_SMBUS_WRITE && i + 1 <= length)
        {
            // Queue the next byte while BYTE_DONE keeps the controller paused.
            status = Device::WriteIoPortUInt8(SMBBLKDAT(), data->Block[i + 1]);

            if (!NT_SUCCESS(status))
            {
                return status;
            }
        }

        // Acknowledge BYTE_DONE last; this releases hardware to clock the byte just read or queued.
        status = Device::WriteIoPortUInt8(SMBHSTSTS(), SMBHSTSTS_BYTE_DONE);

        if (!NT_SUCCESS(status))
        {
            return status;
        }
    }

    return i801WaitIntr(hostStatus, length);
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i801WaitByteDone(uint8& hostStatus)
{
    // An error is also a terminal byte event. Return its bits to the caller for the common status translation.
    int32 timeout = 0;
    uint8 value   = 0;

    // Poll host status until the current byte completes or an error or timeout terminates the transfer.
    do
    {
        sleepUs(10);

        const auto status = Device::ReadIoPortUInt8(SMBHSTSTS(), value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

    }
    while
    (
        (value & (STATUS_ERROR_FLAGS | SMBHSTSTS_BYTE_DONE)) == 0
     && timeout++ < I801_BYTE_DONE_RETRIES
    );

    if ((value & (STATUS_ERROR_FLAGS | SMBHSTSTS_BYTE_DONE)) == 0)
    {
        return STATUS_IO_TIMEOUT;
    }

    hostStatus = static_cast<uint8>(value & STATUS_ERROR_FLAGS);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i801Kill()
{
    // Do not issue KILL to an idle controller; clearing stale status is sufficient and avoids a needless reset.
    uint8 hostStatus = 0;
    auto  status     = Device::ReadIoPortUInt8(SMBHSTSTS(), hostStatus);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((hostStatus & SMBHSTSTS_HOST_BUSY) == 0)
    {
        Device::WriteIoPortUInt8(SMBHSTSTS(), STATUS_FLAGS);

        return STATUS_SUCCESS;
    }

    if ((hostStatus & SMBHSTSTS_BYTE_DONE) != 0)
    {
        status = Device::WriteIoPortUInt8(SMBHSTSTS(), SMBHSTSTS_BYTE_DONE);

        if (!NT_SUCCESS(status))
        {
            return status;
        }
    }

    // KILL must be written as the complete host-control value. Preserving the
    // active I2C block command can leave the byte-by-byte state machine running.
    status = Device::WriteIoPortUInt8(SMBHSTCNT(), SMBHSTCNT_KILL);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    sleepMs(1);

    status = Device::WriteIoPortUInt8(SMBHSTCNT(), 0);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // KILL is asynchronous. Wait for HOST_BUSY to drop before allowing a later request to reuse the registers.
    for (int32 retry = 0; retry < I801_INUSE_RETRIES; ++retry)
    {
        status = Device::ReadIoPortUInt8(SMBHSTSTS(), hostStatus);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((hostStatus & SMBHSTSTS_HOST_BUSY) == 0)
        {
            break;
        }

        sleepUs(I801_INUSE_DELAY_US);
    }

    Device::WriteIoPortUInt8(SMBHSTSTS(), STATUS_FLAGS);

    return (hostStatus & SMBHSTSTS_HOST_BUSY) == 0
         ? STATUS_SUCCESS
         : STATUS_IO_TIMEOUT;
}

/// <inheritdoc/>
NTSTATUS SMBusI801::i801HostStatusToNTStatus(uint8 hostStatus)
{
    // BUS_ERR is intentionally evaluated last because arbitration loss is retryable even if other bits are also set.
    NTSTATUS status = STATUS_SUCCESS;

    if ((hostStatus & SMBHSTSTS_FAILED) != 0)
    {
        status = STATUS_IO_DEVICE_ERROR;
    }

    if ((hostStatus & SMBHSTSTS_DEV_ERR) != 0)
    {
        status = STATUS_NO_SUCH_DEVICE;
    }

    if ((hostStatus & SMBHSTSTS_BUS_ERR) != 0)
    {
        status = STATUS_RETRY;
    }

    return status;
}

/// <inheritdoc/>
/// <remarks>
/// Wait for BUSY being cleared and either INTR or an error flag being set
/// </remarks>
NTSTATUS SMBusI801::i801WaitIntr(uint8& hostStatus, int32 transferLength)
{
    if (transferLength < 1)
    {
        transferLength = 1;
    }

    // Delay scales with wire length, reducing needless PCI/I/O-port polling while bytes are still being clocked.
    sleepUs(static_cast<uint32>((10 + (9 * transferLength)) * 10));

    int32 timeout = 0;
    uint8 value   = 0;

    // Poll the interrupt status for the complete transaction using a length-adjusted timeout.
    do
    {
        sleepUs(10);

        const auto status = Device::ReadIoPortUInt8(SMBHSTSTS(), value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((value & SMBHSTSTS_HOST_BUSY) == 0
         && (value & (STATUS_ERROR_FLAGS | SMBHSTSTS_INTR)) != 0)
        {
            hostStatus = static_cast<uint8>(value & STATUS_ERROR_FLAGS);

            return STATUS_SUCCESS;
        }

        ++timeout;
    }

    // A missing terminal bit indicates wedged hardware; the caller will run the controller recovery path.
    while (timeout < I801_BYTE_DONE_RETRIES);

    return STATUS_IO_TIMEOUT;
}
