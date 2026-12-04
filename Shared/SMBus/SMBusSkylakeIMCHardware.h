// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Defines the PCI mailbox protocol shared by the Skylake IMC SMBus transports.
/// </summary>
namespace SMBusSkylakeIMCHardware
{
    /// <summary>
    /// Identifies the Intel Skylake IMC SMBus PCI function.
    /// </summary>
    constexpr uint16_t PCIDeviceID       = 0x2085;

    /// <summary>
    /// Maximum number of IMC mailbox banks considered per PCI function.
    /// </summary>
    constexpr uint8_t ChannelCount      = 3;

    /// <summary>
    /// Byte stride between adjacent IMC register banks.
    /// </summary>
    constexpr uint32_t RegisterStride   = 0x04u;

    /// <summary>
    /// PCI configuration offset of channel zero's command register.
    /// </summary>
    constexpr uint32_t CommandBase      = 0x9Cu;

    /// <summary>
    /// PCI configuration offset of channel zero's status register.
    /// </summary>
    constexpr uint32_t StatusBase       = 0xA8u;

    /// <summary>
    /// PCI configuration offset of channel zero's data register.
    /// </summary>
    constexpr uint32_t DataBase         = 0xB4u;

    /// <summary>
    /// Mailbox command bit that starts a transfer.
    /// </summary>
    constexpr uint32_t GoBit            = 0x00080000u;

    /// <summary>
    /// Mailbox command bit indicating an active firmware TSOD operation.
    /// </summary>
    constexpr uint32_t TsodActiveBit    = 0x00100000u;

    /// <summary>
    /// Mailbox command bit selecting a two-byte data transfer.
    /// </summary>
    constexpr uint32_t WordBit          = 0x00020000u;

    /// <summary>
    /// Mailbox command bit selecting a byte transfer without a register byte.
    /// </summary>
    constexpr uint32_t PointerBit       = 0x00040000u;

    /// <summary>
    /// Mailbox command bit selecting the write direction.
    /// </summary>
    constexpr uint32_t WriteBit         = 0x00008000u;

    /// <summary>
    /// Mailbox command bit toggled to advance a stalled transfer.
    /// </summary>
    constexpr uint32_t RecoveryBit      = 0x20000000u;

    /// <summary>
    /// Bit position of the SMBus target address in the command register.
    /// </summary>
    constexpr unsigned int AddressShift = 8u;

    /// <summary>
    /// Maximum seven-bit SMBus address accepted by the mailbox.
    /// </summary>
    constexpr uint16_t MaximumAddress   = 0x7Fu;

    /// <summary>
    /// Maximum eight-bit SMBus command accepted by the mailbox.
    /// </summary>
    constexpr uint16_t MaximumCommand   = 0xFFu;

    /// <summary>
    /// Mailbox status bit indicating a transfer in progress.
    /// </summary>
    constexpr uint32_t Busy             = 0x01u;

    /// <summary>
    /// Mailbox status bit indicating a target or protocol error.
    /// </summary>
    constexpr uint32_t TransferError    = 0x02u;

    /// <summary>
    /// Mailbox status bit indicating read completion.
    /// </summary>
    constexpr uint32_t ReadDone         = 0x04u;

    /// <summary>
    /// Mailbox status bit indicating write completion.
    /// </summary>
    constexpr uint32_t WriteDone        = 0x08u;

    /// <summary>
    /// First bit of the write payload in the mailbox data register.
    /// </summary>
    constexpr unsigned int WriteDataShift = 16u;

    /// <summary>
    /// Holds the PCI configuration offsets for one IMC channel.
    /// </summary>
    struct MailboxRegisters
    {
        /// <summary>
        /// Offset of the command register.
        /// </summary>
        uint32_t Command;

        /// <summary>
        /// Offset of the status register.
        /// </summary>
        uint32_t Status;

        /// <summary>
        /// Offset of the data register.
        /// </summary>
        uint32_t Data;
    };

    /// <summary>
    /// Calculates the mailbox register offsets for a channel.
    /// </summary>
    /// <param name="channel">The zero-based IMC channel.</param>
    /// <returns>The channel's command, status and data register offsets.</returns>
    constexpr MailboxRegisters GetMailboxRegisters(unsigned int channel)
    {
        const auto channelOffset = channel * RegisterStride;

        return
        {
            CommandBase + channelOffset,
            StatusBase + channelOffset,
            DataBase + channelOffset
        };
    }

    /// <summary>
    /// Encodes the SMBus selectors and the start bit in a mailbox command.
    /// </summary>
    /// <param name="address">The seven-bit SMBus target address.</param>
    /// <param name="offset">The SMBus command byte.</param>
    /// <param name="isWord">Whether the transaction transfers a word.</param>
    /// <param name="usesBytePointer">Whether the transaction uses byte mode without a register byte.</param>
    /// <param name="isWrite">Whether the transaction writes to the target.</param>
    /// <returns>The command word to submit to the mailbox.</returns>
    constexpr uint32_t BuildCommand(uint16_t address, uint16_t offset, bool isWord, bool usesBytePointer, bool isWrite)
    {
        return (RecoveryBit | GoBit)
             | (static_cast<uint32_t>(address & MaximumAddress) << AddressShift)
             | (offset & MaximumCommand)
             | (isWord ? WordBit : 0u)
             | (usesBytePointer ? PointerBit : 0u)
             | (isWrite ? WriteBit : 0u);
    }

    /// <summary>
    /// Reverses the byte order of a 16-bit SMBus word.
    /// </summary>
    /// <param name="value">The word to reverse.</param>
    /// <returns>The word with its bytes exchanged.</returns>
    constexpr uint16_t SwapWord(uint16_t value)
    {
        return static_cast<uint16_t>((static_cast<uint32_t>(value) << 8u) | (value >> 8u));
    }

    /// <summary>
    /// Encodes a byte or word as the write payload of the mailbox data register.
    /// </summary>
    /// <param name="value">The SMBus byte or word to write.</param>
    /// <param name="isWord">Whether to swap a word or use only the low byte.</param>
    /// <returns>The value to write to the mailbox data register.</returns>
    constexpr uint32_t EncodeWriteData(uint16_t value, bool isWord)
    {
        const auto payload = isWord ? SwapWord(value) : static_cast<uint8_t>(value);

        return static_cast<uint32_t>(payload) << WriteDataShift;
    }
}
