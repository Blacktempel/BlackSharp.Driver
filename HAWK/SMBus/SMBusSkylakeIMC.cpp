// SPDX-License-Identifier: MPL-2.0

#include <SMBusSkylakeIMC.h>
#include <SMBus/SMBusSkylakeIMCHardware.h>
#include <Device.h>
#include <Core.h>

namespace Imc = SMBusSkylakeIMCHardware;

/// <summary>
/// Mask of the software-controlled command fields used for readback comparisons.
/// </summary>
constexpr auto COMMAND_IDENTITY_MASK = Imc::RecoveryBit | Imc::TsodActiveBit | Imc::PointerBit
                                     | Imc::WordBit | Imc::WriteBit
                                     | (Imc::MaximumAddress << Imc::AddressShift) | Imc::MaximumCommand;

/// <summary>
/// Maximum status polls for an idle mailbox during transfer setup.
/// </summary>
constexpr auto PAGE_STATUS_RETRIES     = 4096;

/// <summary>
/// Maximum command polls to confirm the command fields after clearing TSOD_ACTIVE.
/// </summary>
constexpr auto PAGE_COMMAND_RETRIES    = 512;

/// <summary>
/// Maximum status polls for a normal IMC SMBus transaction.
/// </summary>
constexpr auto TRANSFER_STATUS_RETRIES = 4096;

/// <summary>
/// Maximum status polls after a recovery toggle.
/// </summary>
constexpr auto TRANSFER_TOGGLE_RETRIES = 512;

/// <inheritdoc/>
SMBusSkylakeIMC::SMBusSkylakeIMC(uint32 pciAddress, uint8 smbusIndex)
{
    _PCIAddress = pciAddress;
    SMBusIndex  = smbusIndex;
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values)
{
    return ReadBlockDataByWord(addr, command, length, values);
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data)
{
    // The IMC command register has narrower address and command fields than the public transfer interface.
    const auto validationStatus = ValidateTransferParameters(addr, read_write, command);

    if (!NT_SUCCESS(validationStatus))
    {
        return validationStatus;
    }

    auto status = imcAccess(command, read_write, addr, size, data);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_ERROR("Skylake IMC access failed. Address: 0x%02X, Command: 0x%02X, Size: %d, Status: 0x%08X\n", addr, command, static_cast<int32>(size), status);
    }

    return status;
}

/// <inheritdoc/>
uint32 SMBusSkylakeIMC::GetCmdReg() const
{
    return Imc::GetMailboxRegisters(SMBusIndex).Command;
}

/// <inheritdoc/>
uint32 SMBusSkylakeIMC::GetStsReg() const
{
    return Imc::GetMailboxRegisters(SMBusIndex).Status;
}

/// <inheritdoc/>
uint32 SMBusSkylakeIMC::GetDatReg() const
{
    return Imc::GetMailboxRegisters(SMBusIndex).Data;
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::imcAccess(uint16 command, uint8 read_write, uint16 addr, SMBusProtocol size, SMBusData* data)
{
    // The mailbox supports byte, byte-data, or word-data transfers.
    if (size != SMBusProtocol::Byte
     && size != SMBusProtocol::ByteData
     && size != SMBusProtocol::WordData)
    {
        return STATUS_NOT_SUPPORTED;
    }

    if (read_write != I2C_SMBUS_READ && read_write != I2C_SMBUS_WRITE)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (data == nullptr && (read_write == I2C_SMBUS_READ || size != SMBusProtocol::Byte))
    {
        return STATUS_INVALID_PARAMETER;
    }

    uint32 oldCommand = 0;

    // Read the current command register.
    auto   status     = Device::ReadPciConfigUInt32(_PCIAddress, GetCmdReg(), oldCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Wait for an idle mailbox. Clear TSOD_ACTIVE if the saved command has it set.
    status = ClearTsodStateIfNeeded(oldCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const bool isWord  = size == SMBusProtocol::WordData;
    const bool isWrite = read_write == I2C_SMBUS_WRITE;
    auto       cmd     = Imc::BuildCommand(addr, command, isWord, size == SMBusProtocol::Byte, isWrite);

    const auto preparedCommand = oldCommand & ~Imc::TsodActiveBit;
    uint32 currentCommand = 0;

    // Check that the prepared command fields still match. An active GO bit blocks a new transfer.
    status = ReadMatchingCommand(preparedCommand, currentCommand);

    if (!NT_SUCCESS(status) || (currentCommand & Imc::GoBit) != 0)
    {
        return NT_SUCCESS(status) ? STATUS_DEVICE_BUSY : status;
    }

    if (isWrite)
    {
        uint16 writeData = data != nullptr ? data->Byte : 0;

        if (isWord)
        {
            writeData = data->Word;
        }

        // Stage the encoded payload in the data register's upper 16 bits.
        status = Device::WritePciConfigUInt32(_PCIAddress, GetDatReg(), Imc::EncodeWriteData(writeData, isWord));

        if (!NT_SUCCESS(status))
        {
            RestoreCommand(preparedCommand, oldCommand);
            return status;
        }
    }

    // Submit the command with GO set.
    status = Device::WritePciConfigUInt32(_PCIAddress, GetCmdReg(), cmd);

    if (!NT_SUCCESS(status))
    {
        RestoreCommand(preparedCommand, oldCommand);
        return status;
    }

    status = WaitTransferComplete(cmd, isWrite ? Imc::WriteDone : Imc::ReadDone);

    uint32 dataReg = 0;

    if (NT_SUCCESS(status) && !isWrite)
    {
        status = Device::ReadPciConfigUInt32(_PCIAddress, GetDatReg(), dataReg);
    }

    const auto restoreStatus = RestoreCommand(cmd, oldCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (!NT_SUCCESS(restoreStatus))
    {
        return restoreStatus;
    }

    if (!isWrite)
    {
        if (isWord)
        {
            data->Word = Imc::SwapWord(static_cast<uint16>(dataReg));
        }
        else
        {
            data->Byte = static_cast<uint8>(dataReg & 0xFF);
        }
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::ClearTsodStateIfNeeded(uint32 oldCommand)
{
    if (oldCommand == MAXULONG)
    {
        return STATUS_DEVICE_NOT_READY;
    }

    const auto tsodActive = (oldCommand & Imc::TsodActiveBit) != 0;
    bool idle = false;

    // Check BUSY in each status sample. An all-ones status marks the mailbox unavailable.
    for (int i = 0; i < PAGE_STATUS_RETRIES; ++i)
    {
        uint32 hardwareStatus = 0;
        const auto status = Device::ReadPciConfigUInt32(_PCIAddress, GetStsReg(), hardwareStatus);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (hardwareStatus == MAXULONG)
        {
            return STATUS_DEVICE_NOT_READY;
        }

        if ((hardwareStatus & Imc::Busy) == 0)
        {
            idle = true;
            break;
        }
    }

    if (!idle)
    {
        return STATUS_IO_TIMEOUT;
    }

    if (!tsodActive)
    {
        return STATUS_SUCCESS;
    }

    uint32 currentCommand = 0;
    auto status = ReadMatchingCommand(oldCommand, currentCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto preparedCommand = currentCommand & ~(Imc::TsodActiveBit | Imc::GoBit);
    status = Device::WritePciConfigUInt32(_PCIAddress, GetCmdReg(), preparedCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Compare each readback with the prepared command fields. Require TSOD_ACTIVE and GO to be clear.
    for (int i = 0; i < PAGE_COMMAND_RETRIES; ++i)
    {
        uint32 command = 0;
        const auto readStatus = Device::ReadPciConfigUInt32(_PCIAddress, GetCmdReg(), command);

        if (!NT_SUCCESS(readStatus))
        {
            RestoreCommand(preparedCommand, oldCommand);
            return readStatus;
        }

        if (((command ^ preparedCommand) & (COMMAND_IDENTITY_MASK | Imc::GoBit)) == 0)
        {
            return STATUS_SUCCESS;
        }
    }

    RestoreCommand(preparedCommand, oldCommand);
    return STATUS_IO_TIMEOUT;
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::ReadMatchingCommand(uint32 expectedCommand, uint32& command) const
{
    const auto status = Device::ReadPciConfigUInt32(_PCIAddress, GetCmdReg(), command);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (command == MAXULONG)
    {
        return STATUS_DEVICE_NOT_READY;
    }

    return ((command ^ expectedCommand) & COMMAND_IDENTITY_MASK) == 0 ? STATUS_SUCCESS : STATUS_DEVICE_BUSY;
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::RestoreCommand(uint32 expectedCommand, uint32 savedCommand) const
{
    uint32 hardwareStatus = 0;
    auto status = Device::ReadPciConfigUInt32(_PCIAddress, GetStsReg(), hardwareStatus);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    uint32 currentCommand = 0;
    status = ReadMatchingCommand(expectedCommand, currentCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((hardwareStatus & Imc::Busy) != 0 || (currentCommand & Imc::GoBit) != 0)
    {
        return STATUS_DEVICE_BUSY;
    }

    // Clear GO in the restored value to avoid starting the saved command.
    return Device::WritePciConfigUInt32(_PCIAddress, GetCmdReg(), savedCommand & ~Imc::GoBit);
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::PollTransfer(uint32 submittedCommand, uint32 expectedDoneBit, int retries, uint32& lastStatus) const
{
    const auto doneMask = Imc::TransferError | expectedDoneBit;

    // Check BUSY and the completion or error bits in each status sample.
    // Compare the command fields when the mailbox is idle with a completion or error bit set.
    for (int i = 0; i < retries; ++i)
    {
        const auto status = Device::ReadPciConfigUInt32(_PCIAddress, GetStsReg(), lastStatus);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (lastStatus == MAXULONG)
        {
            return STATUS_DEVICE_NOT_READY;
        }

        if ((lastStatus & Imc::Busy) != 0 || (lastStatus & doneMask) == 0)
        {
            continue;
        }

        uint32 currentCommand = 0;
        const auto commandStatus = ReadMatchingCommand(submittedCommand, currentCommand);

        if (!NT_SUCCESS(commandStatus))
        {
            return commandStatus;
        }

        if ((currentCommand & Imc::GoBit) == 0)
        {
            return (lastStatus & Imc::TransferError) != 0 ? STATUS_NO_SUCH_DEVICE : STATUS_SUCCESS;
        }
    }

    return STATUS_IO_TIMEOUT;
}

/// <inheritdoc/>
NTSTATUS SMBusSkylakeIMC::WaitTransferComplete(uint32& submittedCommand, uint32 expectedDoneBit) const
{
    uint32 lastStatus = 0;
    auto status = PollTransfer(submittedCommand, expectedDoneBit, TRANSFER_STATUS_RETRIES, lastStatus);

    // A busy timeout can trigger recovery even when READ_DONE is set.
    if (status != STATUS_IO_TIMEOUT || (lastStatus & (Imc::Busy | Imc::TransferError)) != Imc::Busy)
    {
        return status;
    }

    uint32 currentCommand = 0;
    status = ReadMatchingCommand(submittedCommand, currentCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto recoveryCommand = currentCommand ^ Imc::RecoveryBit;
    status = Device::WritePciConfigUInt32(_PCIAddress, GetCmdReg(), recoveryCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    submittedCommand = recoveryCommand;

    return PollTransfer(submittedCommand, expectedDoneBit, TRANSFER_TOGGLE_RETRIES, lastStatus);
}
