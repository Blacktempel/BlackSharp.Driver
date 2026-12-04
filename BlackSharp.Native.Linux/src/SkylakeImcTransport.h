// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <limits>
#include <thread>

#include "../../Shared/SMBus/SMBusIoctlPackets.h"
#include "../../Shared/SMBus/SMBusSkylakeIMCHardware.h"

namespace SkylakeImcTransport
{
    namespace Imc = SMBusSkylakeIMCHardware;

    /// <summary>
    /// Software-controlled transaction fields that remain comparable after the IMC consumes GO.
    /// </summary>
    inline constexpr std::uint32_t CommandIdentityMask = Imc::RecoveryBit | Imc::TsodActiveBit | Imc::PointerBit
                                                       | Imc::WordBit | Imc::WriteBit
                                                       | (Imc::MaximumAddress << Imc::AddressShift) | Imc::MaximumCommand;

    /// <summary>
    /// Highest number of status samples per polling period.
    /// </summary>
    inline constexpr unsigned int PollLimit            = 4096;

    /// <summary>
    /// Delay between unsuccessful status samples.
    /// </summary>
    inline constexpr auto PollInterval = std::chrono::microseconds(10);

    /// <summary>
    /// Maximum duration of each wait for idle, completion or recovery.
    /// </summary>
    inline constexpr auto PollTimeout = std::chrono::milliseconds(30);

    /// <summary>
    /// Maximum cumulative polling time for an entire SMBus packet.
    /// </summary>
    inline constexpr auto PacketTimeout = std::chrono::milliseconds(500);

    /// <summary>
    /// Monotonic clock used to bound IMC polling.
    /// </summary>
    using Clock = std::chrono::steady_clock;

    /// <summary>
    /// Maps missing-device configuration errors and a missing error code to EIO.
    /// </summary>
    /// <param name="error">The error supplied by the configuration accessor.</param>
    /// <returns>The normalized configuration error.</returns>
    inline int normalize_config_error(int error)
    {
        if (error == 0 || error == ENODEV || error == ENXIO
#ifdef EREMOTEIO
         || error == EREMOTEIO
#endif
        )
        {
            return EIO;
        }

        return error;
    }

    /// <summary>
    /// Reads a mailbox register and rejects an all-ones result.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="offset">The mailbox register offset.</param>
    /// <param name="value">Receives the register value.</param>
    /// <param name="error">Receives the I/O error on failure.</param>
    /// <returns>Whether a valid configuration value was read.</returns>
    template<typename Read>
    bool read_register(Read& read, std::uint32_t offset, std::uint32_t& value, int& error)
    {
        if (!read(offset, value, error))
        {
            error = normalize_config_error(error);

            return false;
        }

        if (value == std::numeric_limits<std::uint32_t>::max())
        {
            error = EIO;

            return false;
        }

        return true;
    }

    /// <summary>
    /// Writes a known mailbox register and normalizes PCI configuration errors.
    /// </summary>
    /// <typeparam name="Write">Callable for writing a PCI configuration DWORD.</typeparam>
    /// <param name="write">The PCI configuration writer.</param>
    /// <param name="offset">The mailbox register offset.</param>
    /// <param name="value">The register value to write.</param>
    /// <param name="error">Receives the I/O error on failure.</param>
    /// <returns>Whether the register write succeeded.</returns>
    template<typename Write>
    bool write_register(Write& write, std::uint32_t offset, std::uint32_t value, int& error)
    {
        if (!write(offset, value, error))
        {
            error = normalize_config_error(error);

            return false;
        }

        return true;
    }

    /// <summary>
    /// Checks whether one channel exposes its command, status and data registers.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <param name="channel">The IMC channel index.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="error">Receives zero or the reason the channel could not be identified.</param>
    /// <returns>Whether the mailbox registers could be identified.</returns>
    template<typename Read>
    bool probe(unsigned int channel, Read read, int& error)
    {
        error = 0;

        if (channel >= Imc::ChannelCount)
        {
            error = EINVAL;

            return false;
        }

        const auto registers = Imc::GetMailboxRegisters(channel);
        std::uint32_t command = 0;
        std::uint32_t status  = 0;
        std::uint32_t data    = 0;

        if (!read_register(read, registers.Command, command, error)
         || !read_register(read, registers.Status , status , error)
         || !read_register(read, registers.Data   , data   , error))
        {
            return false;
        }

        if ((command | status | data) == 0)
        {
            error = EOPNOTSUPP;

            return false;
        }

        return true;
    }

    /// <summary>
    /// Compares the transaction selectors and the TSOD and recovery bits of two command words.
    /// </summary>
    /// <param name="observed">The command read from the mailbox.</param>
    /// <param name="expected">The expected command.</param>
    /// <returns>Whether the software-controlled fields still match.</returns>
    inline bool same_command(std::uint32_t observed, std::uint32_t expected)
    {
        return ((observed ^ expected) & CommandIdentityMask) == 0;
    }

    /// <summary>
    /// Polls the command and status registers for completion, errors or command changes.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <param name="registers">The selected mailbox register offsets.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="command">The command whose completion is expected.</param>
    /// <param name="doneBit">The status bit for the operation direction.</param>
    /// <param name="deadline">The latest time to poll.</param>
    /// <param name="status">Receives the last mailbox status.</param>
    /// <returns>Zero on completion or a Linux error code.</returns>
    template<typename Read>
    int wait_for_completion(
        const Imc::MailboxRegisters& registers,
        Read& read,
        std::uint32_t command,
        std::uint32_t doneBit,
        Clock::time_point deadline,
        std::uint32_t& status)
    {
        const auto stop = std::min(deadline, Clock::now() + PollTimeout);
        int error = 0;

        // Check the command fields and the GO, BUSY, error, and completion bits.
        for (unsigned int attempt = 0; attempt < PollLimit && Clock::now() < stop; ++attempt)
        {
            std::uint32_t current = 0;

            if (!read_register(read, registers.Command, current, error)
             || !read_register(read, registers.Status, status, error))
            {
                return error;
            }

            if (!same_command(current, command))
            {
                return EAGAIN;
            }

            if ((current & Imc::GoBit) == 0 && (status & Imc::Busy) == 0)
            {
                if ((status & Imc::TransferError) != 0)
                {
                    return ENXIO;
                }

                if ((status & doneBit) != 0)
                {
                    return 0;
                }
            }

            std::this_thread::sleep_for(PollInterval);
        }

        return ETIMEDOUT;
    }

    /// <summary>
    /// Reads the peer command and status. All-ones in both registers denotes an unavailable peer.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <param name="peer">The peer mailbox register offsets.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="command">Receives the peer command or all-ones if the peer is unavailable.</param>
    /// <param name="status">Receives the peer status, or zero if the peer is unavailable.</param>
    /// <returns>Zero for a valid or unavailable peer; otherwise, a Linux error code.</returns>
    template<typename Read>
    int read_peer(const Imc::MailboxRegisters& peer, Read& read, std::uint32_t& command, std::uint32_t& status)
    {
        constexpr auto Unavailable = std::numeric_limits<std::uint32_t>::max();
        int error = 0;

        if (!read(peer.Command, command, error) || !read(peer.Status, status, error))
        {
            return normalize_config_error(error);
        }

        if (command == Unavailable && status == Unavailable)
        {
            status = 0;
        }
        else if (command == Unavailable || status == Unavailable)
        {
            return EIO;
        }

        return 0;
    }

    /// <summary>
    /// Checks that the peer command is unchanged and the peer channel is idle.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <param name="peer">The peer mailbox register offsets.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="expected">The peer command observed before the transfer.</param>
    /// <returns>Zero if the peer command is unchanged and the peer is idle; otherwise, a Linux error code.</returns>
    template<typename Read>
    int check_peer(const Imc::MailboxRegisters& peer, Read& read, std::uint32_t expected)
    {
        std::uint32_t command = 0;
        std::uint32_t status  = 0;
        const int error       = read_peer(peer, read, command, status);

        if (error != 0)
        {
            return error;
        }

        return command == expected && (status & Imc::Busy) == 0 ? 0 : EAGAIN;
    }

    /// <summary>
    /// Polls the available mailbox channels for an idle status.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <param name="registers">The selected mailbox register offsets.</param>
    /// <param name="peer">The peer mailbox register offsets.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="deadline">The latest time to poll.</param>
    /// <param name="peerCommand">Receives the last observed peer command.</param>
    /// <param name="error">Receives the I/O error or timeout on failure.</param>
    /// <returns>Whether all available channels were idle.</returns>
    template<typename Read>
    bool wait_for_idle(const Imc::MailboxRegisters& registers, const Imc::MailboxRegisters& peer,
        Read& read, Clock::time_point deadline, std::uint32_t& peerCommand, int& error)
    {
        const auto stop = std::min(deadline, Clock::now() + PollTimeout);

        // Poll the selected channel and any available peer for BUSY to clear.
        for (unsigned int attempt = 0; attempt < PollLimit && Clock::now() < stop; ++attempt)
        {
            std::uint32_t first  = 0;
            std::uint32_t second = 0;

            if (!read_register(read, registers.Status, first, error))
            {
                return false;
            }

            error = read_peer(peer, read, peerCommand, second);

            if (error != 0)
            {
                return false;
            }

            if (((first | second) & Imc::Busy) == 0)
            {
                return true;
            }

            std::this_thread::sleep_for(PollInterval);
        }

        error = ETIMEDOUT;

        return false;
    }

    /// <summary>
    /// Restores the saved command with GO clear if the mailbox is idle and the transaction fields match.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <typeparam name="Write">Callable for writing a PCI configuration DWORD.</typeparam>
    /// <param name="registers">The selected mailbox register offsets.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="write">The PCI configuration writer.</param>
    /// <param name="submitted">The command expected to remain in the mailbox.</param>
    /// <param name="saved">The command register value saved before the transaction.</param>
    /// <returns>Zero when restored or a Linux error code.</returns>
    template<typename Read, typename Write>
    int restore_command(const Imc::MailboxRegisters& registers, Read& read, Write& write, std::uint32_t submitted, std::uint32_t saved)
    {
        int error = 0;
        std::uint32_t current = 0;
        std::uint32_t status  = 0;

        if (!read_register(read, registers.Status, status, error)
         || !read_register(read, registers.Command, current, error))
        {
            return error;
        }

        if (!same_command(current, submitted))
        {
            return EAGAIN;
        }

        if ((status & Imc::Busy) != 0 || (current & Imc::GoBit) != 0)
        {
            return ETIMEDOUT;
        }

        // Restore the saved command with GO clear.
        return write_register(write, registers.Command, saved & ~Imc::GoBit, error) ? 0 : error;
    }

    /// <summary>
    /// Executes one IMC byte, byte-data or word-data transaction.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <typeparam name="Write">Callable for writing a PCI configuration DWORD.</typeparam>
    /// <param name="registers">The selected mailbox register offsets.</param>
    /// <param name="peer">The peer mailbox register offsets.</param>
    /// <param name="address">The SMBus target address.</param>
    /// <param name="offset">The SMBus device command byte.</param>
    /// <param name="word">Whether the payload contains two bytes.</param>
    /// <param name="receiveByte">Whether the command reads one byte directly from the target.</param>
    /// <param name="isWrite">Whether to write the payload.</param>
    /// <param name="value">The little-endian write value or the returned read value.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="write">The PCI configuration writer.</param>
    /// <param name="deadline">The packet deadline shared by all chunks.</param>
    /// <returns>Zero on success or a Linux error code.</returns>
    template<typename Read, typename Write>
    int transfer_value(
        const Imc::MailboxRegisters& registers,
        const Imc::MailboxRegisters& peer,
        std::uint16_t address,
        std::uint16_t offset,
        bool word,
        bool receiveByte,
        bool isWrite,
        std::uint16_t& value,
        Read& read,
        Write& write,
        Clock::time_point deadline)
    {
        int error = 0;
        std::uint32_t peerCommand = 0;

        if (!wait_for_idle(registers, peer, read, deadline, peerCommand, error))
        {
            return error;
        }

        std::uint32_t saved = 0;

        if (!read_register(read, registers.Command, saved, error))
        {
            return error;
        }

        if ((saved & Imc::GoBit) != 0 && (saved & Imc::TsodActiveBit) == 0)
        {
            return EAGAIN;
        }

        auto previous         = saved;
        std::uint32_t status  = 0;

        error = check_peer(peer, read, peerCommand);

        if (error != 0)
        {
            return error;
        }

        if (!read_register(read, registers.Status, status, error))
        {
            return error;
        }

        if ((status & Imc::Busy) != 0)
        {
            return EAGAIN;
        }

        // Clear TSOD_ACTIVE and GO in the idle mailbox.
        if ((saved & Imc::TsodActiveBit) != 0)
        {
            previous &= ~(Imc::TsodActiveBit | Imc::GoBit);

            if (!write_register(write, registers.Command, previous, error))
            {
                return error;
            }
        }

        // Restore the saved command if preparation changed it and the mailbox still matches.
        const auto fail_preparation = [&](int cause)
        {
            if (previous != saved)
            {
                const int restoreError = restore_command(registers, read, write, previous, saved);

                if (restoreError != 0)
                {
                    return restoreError;
                }
            }

            return cause;
        };

        auto command = Imc::BuildCommand(address, offset, word, receiveByte, isWrite);

        if (isWrite)
        {
            if (!write_register(write, registers.Data, Imc::EncodeWriteData(value, word), error))
            {
                return fail_preparation(error);
            }
        }

        std::uint32_t current = 0;

        // Read the current command register.
        if (!read_register(read, registers.Command, current, error))
        {
            return fail_preparation(error);
        }

        if (current != previous)
        {
            return EAGAIN;
        }

        error = check_peer(peer, read, peerCommand);

        if (error != 0)
        {
            return error;
        }

        if (!write_register(write, registers.Command, command, error))
        {
            return fail_preparation(error);
        }

        const auto doneBit = isWrite ? Imc::WriteDone : Imc::ReadDone;

        status = 0;
        error = wait_for_completion(registers, read, command, doneBit, deadline, status);

        if (error == ETIMEDOUT && (status & (Imc::Busy | Imc::TransferError | Imc::ReadDone | Imc::WriteDone)) == Imc::Busy && Clock::now() < deadline)
        {
            error = check_peer(peer, read, peerCommand);

            if (error != 0)
            {
                return error;
            }

            // Read the current command register.
            if (!read_register(read, registers.Command, current, error))
            {
                return error;
            }

            if (!same_command(current, command))
            {
                return EAGAIN;
            }

            // Toggle the recovery bit in the command register.
            if (!write_register(write, registers.Command, current ^ Imc::RecoveryBit, error))
            {
                return error;
            }

            command ^= Imc::RecoveryBit;
            error = wait_for_completion(registers, read, command, doneBit, deadline, status);
        }

        std::uint32_t raw = 0;

        if (error == 0 && !isWrite)
        {
            read_register(read, registers.Data, raw, error);
        }

        const int peerError = check_peer(peer, read, peerCommand);

        // Reject the result if the selected command changed or the peer check failed.
        if (error == EAGAIN || peerError != 0)
        {
            return peerError == 0 ? error : peerError;
        }

        const int restoreError = restore_command(registers, read, write, command, saved);

        if (restoreError != 0)
        {
            return restoreError;
        }

        if (error != 0)
        {
            return error;
        }

        if (!isWrite)
        {
            value = word
                ? Imc::SwapWord(static_cast<std::uint16_t>(raw))
                : static_cast<std::uint8_t>(raw);
        }

        return 0;
    }

    /// <summary>
    /// Validates and executes a Skylake IMC request using the shared SMBus packet semantics.
    /// </summary>
    /// <typeparam name="Read">Callable for reading a PCI configuration DWORD.</typeparam>
    /// <typeparam name="Write">Callable for writing a PCI configuration DWORD.</typeparam>
    /// <param name="channel">The selected channel index.</param>
    /// <param name="packet">The request and output buffer.</param>
    /// <param name="isWrite">Whether the request writes to the SMBus.</param>
    /// <param name="read">The PCI configuration reader.</param>
    /// <param name="write">The PCI configuration writer.</param>
    /// <param name="error">Receives zero or a Linux error code.</param>
    /// <returns>Whether the complete transaction succeeded.</returns>
    template<typename Read, typename Write>
    bool transfer(unsigned int channel, SMBusTransferPacket& packet, bool isWrite, Read read, Write write, int& error)
    {
        constexpr std::uint16_t WordLength = sizeof(std::uint16_t);
        const bool receiveByte = packet.AccessKind == SMBusTransferAccessKind::ReceiveByte;

        error = EINVAL;

        if (channel >= Imc::ChannelCount
         || packet.Address > Imc::MaximumAddress
         || packet.Command > Imc::MaximumCommand
         || packet.Length == 0 || packet.Length > SMBUS_TRANSFER_MAX_LENGTH
         || (receiveByte && (isWrite || packet.Length != sizeof(std::uint8_t) || packet.Command != 0 || packet.Flags != SMBusTransferFlags::None))
         || (packet.Flags != SMBusTransferFlags::None
          && (packet.Flags != SMBusTransferFlags::WordSwap || packet.Length != WordLength)))
        {
            return false;
        }

        if ((!receiveByte && packet.AccessKind != SMBusTransferAccessKind::Default) || (isWrite && packet.Length > WordLength))
        {
            error = EOPNOTSUPP;

            return false;
        }

        const auto registers = Imc::GetMailboxRegisters(channel);
        const auto peer      = Imc::GetMailboxRegisters(channel ^ 1u);
        const auto deadline  = Clock::now() + PacketTimeout;

        if (isWrite)
        {
            const bool pageSelect = (packet.Address == 0x36u || packet.Address == 0x37u)
                                 && packet.Command == 0 && packet.Length == 1 && packet.Data[0] == 0xFFu;
            const bool target = (packet.Address >= 0x18u && packet.Address <= 0x1Fu)
                             || (packet.Address >= 0x50u && packet.Address <= 0x57u);

            if (!pageSelect && !target)
            {
                error = EACCES;

                return false;
            }

            const bool word = packet.Length == WordLength;
            std::uint16_t value = packet.Data[0];

            if (word)
            {
                value |= static_cast<std::uint16_t>(packet.Data[1] << 8u);

                if (packet.Flags == SMBusTransferFlags::WordSwap)
                {
                    value = Imc::SwapWord(value);
                }
            }

            error = transfer_value(registers, peer, packet.Address, packet.Command, word, false, true, value, read, write, deadline);

            return error == 0;
        }

        if (packet.Length > WordLength && packet.Command + packet.Length - 1u > Imc::MaximumCommand)
        {
            return false;
        }

        std::array<std::uint8_t, SMBUS_TRANSFER_MAX_LENGTH> data {};
        std::uint16_t index = 0;

        // Emulate block reads with consecutive word reads and one byte read for an odd tail.
        while (index < packet.Length)
        {
            const bool word = index + WordLength <= packet.Length;
            std::uint16_t value = 0;

            error = transfer_value(registers, peer, packet.Address, static_cast<std::uint16_t>(packet.Command + index),
                word, receiveByte, false, value, read, write, deadline);

            if (error != 0)
            {
                return false;
            }

            if (packet.Flags == SMBusTransferFlags::WordSwap)
            {
                value = Imc::SwapWord(value);
            }

            data[index++] = static_cast<std::uint8_t>(value);

            if (word)
            {
                data[index++] = static_cast<std::uint8_t>(value >> 8u);
            }
        }

        std::copy_n(data.begin(), packet.Length, packet.Data);

        return true;
    }
}
