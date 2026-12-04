// SPDX-License-Identifier: MPL-2.0

#include <SMBusNuvotonNct679x.h>

#include <Core.h>
#include <Device.h>

/// <summary>
/// NCT679x manual-mode command for an SMBus byte-data read.
/// </summary>
constexpr auto NCT679X_READ_BYTE   = 0;

/// <summary>
/// NCT679x manual-mode command for an SMBus word-data read.
/// </summary>
constexpr auto NCT679X_READ_WORD   = 1;

/// <summary>
/// NCT679x manual-mode command for an atomic SMBus process call.
/// </summary>
constexpr auto NCT679X_PROC_CALL   = 4;

/// <summary>
/// NCT679x manual-mode command for an SMBus byte-data write.
/// </summary>
constexpr auto NCT679X_WRITE_BYTE  = 8;

/// <summary>
/// NCT679x manual-mode command for an SMBus word-data write.
/// </summary>
constexpr auto NCT679X_WRITE_WORD  = 9;

/// <summary>
/// NCT679x manual-mode command for an SMBus block write.
/// </summary>
constexpr auto NCT679X_WRITE_BLOCK = 10;

/// <summary>
/// Defines the NCT679x control bit that starts a manual transaction.
/// </summary>
constexpr auto NCT679X_MANUAL_START = (1 << 7);

/// <summary>
/// Defines the NCT679x control bit that performs a software reset.
/// </summary>
constexpr auto NCT679X_SOFT_RESET   = (1 << 6);

/// <summary>
/// Defines the NCT679x status bit that reports a missing acknowledgement.
/// </summary>
constexpr auto NCT679X_NO_ACK = (1 << 5);

/// <summary>
/// Defines the NCT679x status bit that reports an empty FIFO.
/// </summary>
constexpr auto NCT679X_FIFO_EMPTY    = (1 << 0);

/// <summary>
/// Defines the NCT679x status bit that reports an active manual transaction.
/// </summary>
constexpr auto NCT679X_MANUAL_ACTIVE = (1 << 2);

/// <summary>
/// Defines how often the driver polls an NCT679x transaction for completion.
/// </summary>
constexpr auto NCT679X_WAIT_RETRIES  = 8;

/// <summary>
/// Defines the delay, in microseconds, between NCT679x transaction polls.
/// </summary>
constexpr auto NCT679X_WAIT_DELAY_US = 250;

/// <inheritdoc/>
SMBusNuvotonNct679x::SMBusNuvotonNct679x(uint16 smbusBaseAddress)
    : _Clock(0xFF)
{
    SMBusBaseAddress = smbusBaseAddress;

    // Save the firmware-selected clock divider; reset below clears the register and each transfer must restore it.
    uint8 clock = 0;

    if (NT_SUCCESS(Device::ReadIoPortUInt8(SMBHSTCLK(), clock)))
    {
        _Clock = static_cast<uint8>(clock & 0x0F);
    }
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values)
{
    return ReadBlockDataByWord(addr, command, length, values);
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data)
{
    // Validate values while still wide enough to detect truncation before passing them to the eight-bit register path.
    auto status = ValidateTransferParameters(addr, read_write, command);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Validate operation-specific payload requirements before the controller is reset or otherwise mutated.
    switch (size)
    {
        case SMBusProtocol::Quick:
            break;
        case SMBusProtocol::ByteData:
        case SMBusProtocol::WordData:
        case SMBusProtocol::ProcessCall:
        {
            if (data == nullptr)
            {
                return STATUS_INVALID_PARAMETER_5;
            }
        } break;
        case SMBusProtocol::BlockData:
        {
            if (read_write != I2C_SMBUS_WRITE)
            {
                return STATUS_NOT_SUPPORTED;
            }

            if (data == nullptr)
            {
                return STATUS_INVALID_PARAMETER_5;
            }

            if (data->Block[0] == 0 || data->Block[0] > I2C_SMBUS_BLOCK_MAX)
            {
                return STATUS_INVALID_BUFFER_SIZE;
            }
        } break;
        default:
            return STATUS_NOT_SUPPORTED;
    }

    status = Nct679xAccess(static_cast<uint8>(addr), read_write, static_cast<uint8>(command), size, data);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_ERROR(
            "Nuvoton NCT679x SMBus access failed. Address: 0x%02X, Command: 0x%02X, Size: %d, Status: 0x%08X\n",
            addr,
            command,
            static_cast<int32>(size),
            status);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::PrepareWordDataAccess(uint8 addr, uint8 read_write, uint8 command, SMBusData* data)
{
    // The Nuvoton FIFO consumes word bytes low first, matching the generic SMBusData representation.
    if (data == nullptr)
    {
        return STATUS_INVALID_PARAMETER_5;
    }

    auto status = Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));

    if (NT_SUCCESS(status))
    {
        status = Device::WriteIoPortUInt8(SMBHSTIDX(), command);
    }

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (read_write == I2C_SMBUS_WRITE)
    {
        status = Device::WriteIoPortUInt8(SMBHSTDAT(), static_cast<uint8>(data->Word & 0xFF));

        if (NT_SUCCESS(status))
        {
            status = Device::WriteIoPortUInt8(SMBHSTDAT(), static_cast<uint8>((data->Word >> 8) & 0xFF));
        }

        if (NT_SUCCESS(status))
        {
            status = Device::WriteIoPortUInt8(SMBHSTCMD(), NCT679X_WRITE_WORD);
        }
    }
    else
    {
        status = Device::WriteIoPortUInt8(SMBHSTCMD(), NCT679X_READ_WORD);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::PrepareBlockWriteAccess(
    uint8 addr,
    uint8 read_write,
    uint8 command,
    SMBusData* data,
    uint8& length,
    uint8& count)
{
    // Validate the complete block before filling the FIFO so invalid input cannot leave a partial command behind.
    if (data == nullptr)
    {
        return STATUS_INVALID_PARAMETER_5;
    }

    if (read_write != I2C_SMBUS_WRITE)
    {
        return STATUS_NOT_SUPPORTED;
    }

    length = data->Block[0];

    if (length == 0 || length > I2C_SMBUS_BLOCK_MAX)
    {
        return STATUS_INVALID_BUFFER_SIZE;
    }

    auto status = Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));

    if (NT_SUCCESS(status))
    {
        status = Device::WriteIoPortUInt8(SMBHSTIDX(), command);
    }

    if (NT_SUCCESS(status))
    {
        status = Device::WriteIoPortUInt8(SMBBLKSZ(), length);
    }

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    count = 1;

    if (length >= 4)
    {
        // Hardware accepts four initial bytes before START; subsequent groups are paced by FIFO_EMPTY.
        for (uint8 i = count; i <= 4; ++i)
        {
            status = Device::WriteIoPortUInt8(SMBHSTDAT(), data->Block[i]);

            if (!NT_SUCCESS(status))
            {
                return status;
            }
        }

        length -= 4;
        count += 4;
    }
    else
    {
        for (uint8 i = count; i <= length; ++i)
        {
            status = Device::WriteIoPortUInt8(SMBHSTDAT(), data->Block[i]);

            if (!NT_SUCCESS(status))
            {
                return status;
            }
        }

        length = 0;
    }

    return Device::WriteIoPortUInt8(SMBHSTCMD(), NCT679X_WRITE_BLOCK);
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::Nct679xAccess(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data)
{
    // Begin from a known manual-mode state; all later failures reset again through AbortTransfer.
    auto status = Device::WriteIoPortUInt8(SMBHSTCTL(), NCT679X_SOFT_RESET);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (_Clock < 16)
    {
        // Restore only a divider that was successfully captured during construction.
        status = Device::WriteIoPortUInt8(SMBHSTCLK(), _Clock);

        if (!NT_SUCCESS(status))
        {
            return AbortTransfer(status);
        }
    }

    uint8 length = 0;
    uint8 count  = 0;

    // Program the complete command and any initial FIFO data before asserting MANUAL_START.
    switch (size)
    {
        case SMBusProtocol::Quick:
        {
            status = Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));
        } break;
        case SMBusProtocol::ByteData:
        {
            status = Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));

            if (NT_SUCCESS(status))
            {
                status = Device::WriteIoPortUInt8(SMBHSTIDX(), command);
            }

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (read_write == I2C_SMBUS_WRITE)
            {
                if (data == nullptr)
                {
                    return STATUS_INVALID_PARAMETER_5;
                }

                status = Device::WriteIoPortUInt8(SMBHSTDAT(), data->Byte);

                if (NT_SUCCESS(status))
                {
                    status = Device::WriteIoPortUInt8(SMBHSTCMD(), NCT679X_WRITE_BYTE);
                }
            }
            else
            {
                status = Device::WriteIoPortUInt8(SMBHSTCMD(), NCT679X_READ_BYTE);
            }
        } break;
        case SMBusProtocol::WordData:
        {
            status = PrepareWordDataAccess(addr, read_write, command, data);
        } break;
        case SMBusProtocol::ProcessCall:
        {
            if (data == nullptr)
            {
                return STATUS_INVALID_PARAMETER_5;
            }

            status = Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));

            if (NT_SUCCESS(status))
            {
                status = Device::WriteIoPortUInt8(SMBHSTIDX(), command);
            }

            if (NT_SUCCESS(status))
            {
                status = Device::WriteIoPortUInt8(SMBHSTDAT(), static_cast<uint8>(data->Word & 0xFF));
            }

            if (NT_SUCCESS(status))
            {
                status = Device::WriteIoPortUInt8(SMBHSTDAT(), static_cast<uint8>((data->Word >> 8) & 0xFF));
            }

            if (NT_SUCCESS(status))
            {
                status = Device::WriteIoPortUInt8(SMBHSTCMD(), NCT679X_PROC_CALL);
            }
        } break;
        case SMBusProtocol::BlockData:
        {
            status = PrepareBlockWriteAccess(addr, read_write, command, data, length, count);
        } break;
        case SMBusProtocol::BlockProcessCall:
            return STATUS_NOT_SUPPORTED;
        default:
            return STATUS_NOT_SUPPORTED;
    }

    if (!NT_SUCCESS(status))
    {
        return AbortTransfer(status);
    }

    // MANUAL_START hands the prepared registers to the controller state machine.
    status = Device::WriteIoPortUInt8(SMBHSTCTL(), NCT679X_MANUAL_START);

    if (!NT_SUCCESS(status))
    {
        return AbortTransfer(status);
    }

    // Feed the remaining block-write payload in controller-sized FIFO groups.
    while (size == SMBusProtocol::BlockData && length > 0)
    {
        // Refill only after hardware has consumed the preceding group; writing early would overwrite queued bytes.
        status = WaitForFifoEmpty();

        if (!NT_SUCCESS(status))
        {
            return AbortTransfer(status);
        }

        const uint8 bytesToWrite = length >= 4 ? 4 : length;

        for (uint8 i = 0; i < bytesToWrite; ++i)
        {
            status = Device::WriteIoPortUInt8(SMBHSTDAT(), data->Block[count + i]);

            if (!NT_SUCCESS(status))
            {
                return AbortTransfer(status);
            }
        }

        length = static_cast<uint8>(length - bytesToWrite);
        count  = static_cast<uint8>(count  + bytesToWrite);
    }

    // Completion is indicated by MANUAL_ACTIVE clearing, after which status and returned data are stable.
    status = WaitForManualMode();

    if (!NT_SUCCESS(status))
    {
        return AbortTransfer(status);
    }

    uint8 hostError = 0;

    status = Device::ReadIoPortUInt8(SMBHSTERR(), hostError);

    if (!NT_SUCCESS(status))
    {
        return AbortTransfer(status);
    }

    if ((hostError & NCT679X_NO_ACK) != 0)
    {
        // A missing target acknowledgement is a device-selection failure, not a controller transport failure.
        return STATUS_NO_SUCH_DEVICE;
    }

    if (read_write == I2C_SMBUS_WRITE)
    {
        return STATUS_SUCCESS;
    }

    // Drain the receive FIFO according to the protocol width selected before START.
    switch (size)
    {
        case SMBusProtocol::ByteData:
        {
            if (data == nullptr)
            {
                return STATUS_INVALID_PARAMETER_5;
            }

            status = Device::ReadIoPortUInt8(SMBHSTDAT(), data->Byte);
        } break;
        case SMBusProtocol::WordData:
        case SMBusProtocol::ProcessCall:
        {
            if (data == nullptr)
            {
                return STATUS_INVALID_PARAMETER_5;
            }

            uint8 low  = 0;
            uint8 high = 0;

            status = Device::ReadIoPortUInt8(SMBHSTDAT(), low);

            if (NT_SUCCESS(status))
            {
                status = Device::ReadIoPortUInt8(SMBHSTDAT(), high);
            }

            data->Word = static_cast<uint16>(low | (high << 8));
        } break;
        default:
        {
            status = STATUS_NOT_SUPPORTED;
        } break;
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::AbortTransfer(NTSTATUS failureStatus) const
{
    // Reset is cleanup only: retain the first failure so callers see the operation that actually failed.
    const auto resetStatus = Device::WriteIoPortUInt8(SMBHSTCTL(), NCT679X_SOFT_RESET);

    if (!NT_SUCCESS(resetStatus))
    {
        DRIVER_LOG_ERROR(
            "Failed to reset the Nuvoton NCT679x SMBus controller after transfer failure. Transfer status: 0x%08X, reset status: 0x%08X\n",
            failureStatus,
            resetStatus);
    }

    return failureStatus;
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::WaitForManualMode()
{
    // Poll at the documented controller cadence and cap the wait so a wedged device cannot stall an IRP indefinitely.
    for (uint32 retry = 0; retry <= NCT679X_WAIT_RETRIES; ++retry)
    {
        uint8 value  = 0;
        auto  status = Device::ReadIoPortUInt8(SMBHSTSTS(), value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((value & NCT679X_MANUAL_ACTIVE) == 0)
        {
            return STATUS_SUCCESS;
        }

        sleepUs(NCT679X_WAIT_DELAY_US);
    }

    return STATUS_IO_TIMEOUT;
}

/// <inheritdoc/>
NTSTATUS SMBusNuvotonNct679x::WaitForFifoEmpty()
{
    // FIFO_EMPTY is a producer/consumer handshake, not transaction completion; the caller may enqueue more bytes.
    for (uint32 retry = 0; retry <= NCT679X_WAIT_RETRIES; ++retry)
    {
        uint8 value  = 0;
        auto  status = Device::ReadIoPortUInt8(SMBHSTSTS(), value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((value & NCT679X_FIFO_EMPTY) != 0)
        {
            return STATUS_SUCCESS;
        }

        sleepUs(NCT679X_WAIT_DELAY_US);
    }

    return STATUS_IO_TIMEOUT;
}
