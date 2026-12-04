// SPDX-License-Identifier: MPL-2.0

#include <SMBusInterface.h>
#include <Core.h>

#include <ntstatus.h>

/// <inheritdoc/>
SMBusInterface::SMBusInterface()
{
    // Sentinel values distinguish an interface that has not been bound to PCI or a concrete I/O window yet.
    PortID              = -1;
    PCIDevice           = -1;
    PCIVendor           = -1;
    PCISubsystemDevice  = -1;
    PCISubsystemVendor  = -1;
    SMBusBaseAddress    = 0xFFFF;

    HasSPDWriteProtection = false;

    ExInitializeFastMutex(&SMBusMutex);
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::ValidateTransferParameters(uint16 addr, uint8 read_write, uint16 command)
{
    // Validate the public 16-bit fields before controller backends narrow them to hardware-sized registers.
    if (addr > I2C_SMBUS_ADDRESS_MAX)
    {
        return STATUS_INVALID_PARAMETER_1;
    }

    if (read_write != I2C_SMBUS_READ && read_write != I2C_SMBUS_WRITE)
    {
        return STATUS_INVALID_PARAMETER_2;
    }

    if (command > I2C_SMBUS_COMMAND_MAX)
    {
        return STATUS_INVALID_PARAMETER_3;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_write_quick(uint16 addr, uint8 value)
{
    return i2c_smbus_xfer_call(addr, value, 0, SMBusProtocol::Quick, nullptr);
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_read_byte(uint16 addr, uint8& value)
{
    SMBusData data = { 0 };

    auto status = i2c_smbus_xfer_call(addr, I2C_SMBUS_READ, 0, SMBusProtocol::Byte, &data);

    value = data.Byte;

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_write_byte(uint16 addr, uint8 value)
{
    return i2c_smbus_xfer_call(addr, I2C_SMBUS_WRITE, value, SMBusProtocol::Byte, nullptr);
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_read_byte_data(uint16 addr, uint16 command, uint8& value)
{
    SMBusData data = { 0 };

    auto status = i2c_smbus_xfer_call(addr, I2C_SMBUS_READ, command, SMBusProtocol::ByteData, &data);

    value = data.Byte;

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_write_byte_data(uint16 addr, uint16 command, uint8 value)
{
    SMBusData data = { 0 };
    data.Byte      = value;

    return i2c_smbus_xfer_call(addr, I2C_SMBUS_WRITE, command, SMBusProtocol::ByteData, &data);
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_read_word_data(uint16 addr, uint16 command, uint16& value)
{
    SMBusData data = { 0 };

    auto status = i2c_smbus_xfer_call(addr, I2C_SMBUS_READ, command, SMBusProtocol::WordData, &data);

    value = data.Word;

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_read_word_data_swapped(uint16 addr, uint16 command, uint16& value)
{
    auto status = i2c_smbus_read_word_data(addr, command, value);

    value = ((value & 0xFF00) >> 8) | ((value & 0x00FF) << 8);

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_write_word_data(uint16 addr, uint16 command, uint16 value)
{
    SMBusData data = { 0 };
    data.Word      = value;

    return i2c_smbus_xfer_call(addr, I2C_SMBUS_WRITE, command, SMBusProtocol::WordData, &data);
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_write_word_data_swapped(uint16 addr, uint16 command, uint16 value)
{
    value = ((value & 0xFF00) >> 8) | ((value & 0x00FF) << 8);

    return i2c_smbus_write_word_data(addr, command, value);
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_proc_call(uint16 addr, uint8 read_write, uint16 command, uint16 value, uint16* valueOut)
{
    // A read-direction process call is only supported by Intel controllers when
    // hardware-enforced SPD write protection is enabled.
    if (read_write == I2C_SMBUS_READ)
    {
        if (!HasSPDWriteProtection || PCIVendor != PciVendorIdentifiers::IntelVendorID)
        {
            return STATUS_INVALID_PARAMETER_3;
        }
    }

    SMBusData data = { 0 };
    data.Word      = value;

    // The controller-specific implementation performs write and read as one bus-owned transaction.
    auto status = i2c_smbus_xfer_call(addr, read_write, command, SMBusProtocol::ProcessCall, &data);

    // Proc call returns a word read from the address after writing to its contents
    if (valueOut)
    {
        *valueOut = data.Word;
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::ReadBlockDataUsingProtocol(uint16 addr, uint16 command, uint8 length, uint8* values, SMBusProtocol protocol)
{
    // Validate the generic SMBus request before translating it into the backend-specific transaction shape.
    if (values == nullptr)
    {
        return STATUS_INVALID_PARAMETER_4;
    }

    if (length == 0 || length > I2C_SMBUS_BLOCK_MAX)
    {
        return STATUS_INVALID_BUFFER_SIZE;
    }

    if (protocol != SMBusProtocol::BlockData && protocol != SMBusProtocol::I2CBlockData)
    {
        return STATUS_INVALID_PARAMETER;
    }

    SMBusData data = { 0 };
    data.Block[0]  = length;

    auto status = i2c_smbus_xfer_call(addr, I2C_SMBUS_READ, command, protocol, &data);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    auto actualLength = data.Block[0];

    // Devices may return a shorter block than requested; never copy past the caller's fixed destination length.
    if (actualLength > length)
    {
        actualLength = length;
    }

    // Size is at [0]
    status = kernel_memcpy_s(values, length, &data.Block[1], actualLength);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (actualLength < length)
    {
        // Clear the unused tail so callers never observe bytes left from an earlier successful read.
        RtlZeroMemory(values + actualLength, length - actualLength);
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::ReadBlockDataByWord(uint16 addr, uint16 command, uint8 length, uint8* values)
{
    // Validate the generic SMBus request before translating it into the backend-specific transaction shape.
    constexpr uint8 WordLength = sizeof(uint16);

    auto status = ValidateTransferParameters(addr, I2C_SMBUS_READ, command);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (values == nullptr)
    {
        return STATUS_INVALID_PARAMETER_4;
    }

    if (length == 0 || length > I2C_SMBUS_BLOCK_MAX)
    {
        return STATUS_INVALID_BUFFER_SIZE;
    }

    const auto lastOffset = static_cast<uint32>(command) + length - 1;

    if (lastOffset > 0xFFFFu)
    {
        return STATUS_INVALID_PARAMETER_2;
    }

    if (lastOffset > 0xFFu)
    {
        return STATUS_INVALID_PARAMETER_2;
    }

    // Some controllers do not support fixed-length I2C block reads.
    // Use word transactions where possible and a byte transaction for odd lengths.
    ExAcquireFastMutex(&SMBusMutex);

    status      = STATUS_SUCCESS;
    uint8 index = 0;

    // Read the requested block in word-sized transfers and copy each returned byte in order.
    while (index < length)
    {
        const auto currentCommand = static_cast<uint16>(command + index);
        const auto readWord       = index + WordLength <= length;

        SMBusData data = { 0 };

        if (readWord)
        {
            // Reading pairs halves controller overhead while preserving the SPD byte order in the output array.
            status = I2CSMBusXfer(addr, I2C_SMBUS_READ, currentCommand, SMBusProtocol::WordData, &data);

            if (!NT_SUCCESS(status))
            {
                break;
            }

            values[index]     = static_cast<uint8>(data.Word & 0xFF);
            values[index + 1] = static_cast<uint8>((data.Word >> 8) & 0xFF);
            index             = static_cast<uint8>(index + WordLength);
        }
        else
        {
            status = I2CSMBusXfer(addr, I2C_SMBUS_READ, currentCommand, SMBusProtocol::ByteData, &data);

            if (!NT_SUCCESS(status))
            {
                break;
            }

            values[index] = data.Byte;
            ++index;
        }
    }

    ExReleaseFastMutex(&SMBusMutex);

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_write_block_data(uint16 addr, uint16 command, uint8 length, const uint8* values)
{
    if (values == nullptr)
    {
        return STATUS_INVALID_PARAMETER_4;
    }

    if (length == 0 || length > I2C_SMBUS_BLOCK_MAX)
    {
        return STATUS_INVALID_BUFFER_SIZE;
    }

    SMBusData data = { 0 };
    data.Block[0]  = length;

    // SMBusData reserves element zero for the protocol length; payload begins at element one.
    const auto copyStatus = kernel_memcpy_s(&data.Block[1], data.Block[0], values, length);

    if (!NT_SUCCESS(copyStatus))
    {
        return copyStatus;
    }

    return i2c_smbus_xfer_call(addr, I2C_SMBUS_WRITE, command, SMBusProtocol::BlockData, &data);
}

/// <inheritdoc/>
NTSTATUS SMBusInterface::i2c_smbus_xfer_call(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data)
{
    const auto validationStatus = ValidateTransferParameters(addr, read_write, command);

    if (!NT_SUCCESS(validationStatus))
    {
        return validationStatus;
    }

    // The fast mutex keeps controller command, data, and completion registers owned by one SMBus transaction.
    ExAcquireFastMutex(&SMBusMutex);

    const auto status = I2CSMBusXfer(addr, read_write, command, size, data);

    ExReleaseFastMutex(&SMBusMutex);

    return status;
}
