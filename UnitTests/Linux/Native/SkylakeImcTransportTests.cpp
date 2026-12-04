// SPDX-License-Identifier: MPL-2.0

#include <array>
#include <cerrno>
#include <cstdio>
#include <stdexcept>
#include <utility>
#include <vector>

#include "Shared/SMBus/SMBusSkylakeIMCHardware.h"
#include "BlackSharp.Native.Linux/src/SkylakeImcTransport.h"

namespace
{
    /// <summary>
    /// Reports a failed test expectation.
    /// </summary>
    /// <param name="condition">Whether the behavior matched the expectation.</param>
    /// <param name="message">Describes the expected result.</param>
    /// <exception cref="std::runtime_error">The asserted condition is false.</exception>
    void expect(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    /// <summary>
    /// Emulates configuration access and mailbox completion.
    /// </summary>
    struct TestMailbox
    {
        /// <summary>
        /// Stores DWORDs indexed by PCI byte offset.
        /// </summary>
        std::array<std::uint32_t, 256> Values {};

        /// <summary>
        /// Records configuration writes in order.
        /// </summary>
        std::vector<std::pair<std::uint32_t, std::uint32_t>> Writes;

        /// <summary>
        /// Counts reads and writes sent to the fixture.
        /// </summary>
        unsigned int AccessCount = 0;

        /// <summary>
        /// Holds the offset of a register whose reads fail, or zero for none.
        /// </summary>
        std::uint32_t ReadFailure = 0;

        /// <summary>
        /// Holds the offset of a register whose writes fail, or zero for none.
        /// </summary>
        std::uint32_t WriteFailure = 0;

        /// <summary>
        /// Indicates that the submitted operation completes with the device error bit.
        /// </summary>
        bool TargetMissing = false;

        /// <summary>
        /// Indicates that another client replaces the submitted command before completion.
        /// </summary>
        bool Interferes = false;

        /// <summary>
        /// Indicates that the operation retains GO and BUSY until the recovery toggle.
        /// </summary>
        bool StuckUntilToggled = false;

        /// <summary>
        /// Indicates that the operation retains GO and BUSY even after recovery.
        /// </summary>
        bool NeverCompletes = false;

        /// <summary>
        /// Indicates whether the fixture changes the peer command register during a transfer.
        /// </summary>
        bool PeerInterferes = false;

        /// <summary>
        /// Returns a synthetic PCI register value or the configured access error.
        /// </summary>
        /// <param name="offset">The PCI configuration offset.</param>
        /// <param name="value">Receives the register value.</param>
        /// <param name="error">Receives the simulated errno on failure.</param>
        /// <returns>Whether the simulated read completed.</returns>
        bool read(std::uint32_t offset, std::uint32_t& value, int& error)
        {
            ++AccessCount;

            if (offset == ReadFailure)
            {
                error = ENODEV;

                return false;
            }

            value = Values.at(offset);

            return true;
        }

        /// <summary>
        /// Writes a synthetic PCI register and completes a submitted IMC command.
        /// </summary>
        /// <param name="offset">The PCI configuration offset.</param>
        /// <param name="value">The value to store.</param>
        /// <param name="error">Receives the simulated errno on failure.</param>
        /// <returns>Whether the simulated write completed.</returns>
        bool write(std::uint32_t offset, std::uint32_t value, int& error)
        {
            ++AccessCount;
            Writes.emplace_back(offset, value);

            if (offset == WriteFailure)
            {
                error = EACCES;

                return false;
            }

            Values.at(offset) = value;

            if ((offset != 0x9Cu && offset != 0xA0u) || (value & 0x00080000u) == 0)
            {
                return true;
            }

            const auto status = offset + 0x0Cu;
            const auto data   = offset + 0x18u;

            if (NeverCompletes || (StuckUntilToggled && (value & 0x20000000u) != 0))
            {
                Values[status] = 0x01u;

                return true;
            }

            Values[offset] &= ~0x00080000u;

            if (Interferes)
            {
                Values[offset] ^= 0x01u;
            }

            if (PeerInterferes)
            {
                Values[offset == 0x9Cu ? 0xA0u : 0x9Cu] ^= 0x01u;
            }

            if (TargetMissing)
            {
                Values[status] = 0x02u;
            }
            else if ((value & 0x00008000u) != 0)
            {
                Values[status] = 0x08u;
            }
            else
            {
                const auto command = value & 0xFFu;
                Values[status] = 0x04u;
                Values[data]   = (value & 0x00020000u) != 0
                    ? (command << 8u) | ((command + 1) & 0xFFu)
                    : command;
            }

            return true;
        }

        /// <summary>
        /// Dispatches a packet through the synthetic register accessors.
        /// </summary>
        /// <param name="channel">The selected IMC channel.</param>
        /// <param name="packet">The SMBus packet to process.</param>
        /// <param name="isWrite">Whether the packet writes to the SMBus.</param>
        /// <param name="error">Receives the result code.</param>
        /// <returns>Whether the complete operation succeeded.</returns>
        bool transfer(unsigned int channel, SMBusTransferPacket& packet, bool isWrite, int& error)
        {
            return SkylakeImcTransport::transfer(channel, packet, isWrite,
                [this](std::uint32_t offset, std::uint32_t& value, int& readError)
                {
                    return read(offset, value, readError);
                },
                [this](std::uint32_t offset, std::uint32_t value, int& writeError)
                {
                    return write(offset, value, writeError);
                }, error);
        }
    };

    /// <summary>
    /// Checks the shared IMC register offsets and the encoding of read or write commands.
    /// </summary>
    void test_shared_protocol()
    {
        // Arrange
        constexpr std::uint16_t address = 0x50u;
        constexpr std::uint16_t command = 0xA5u;
        constexpr std::uint16_t word    = 0x80FFu;

        // Act
        const auto first        = SMBusSkylakeIMCHardware::GetMailboxRegisters(0);
        const auto second       = SMBusSkylakeIMCHardware::GetMailboxRegisters(1);
        const auto byteRead     = SMBusSkylakeIMCHardware::BuildCommand(address, command, false, true, false);
        const auto byteWrite    = SMBusSkylakeIMCHardware::BuildCommand(address, command, false, true, true);
        const auto byteData     = SMBusSkylakeIMCHardware::BuildCommand(address, command, false, false, false);
        const auto wordRead     = SMBusSkylakeIMCHardware::BuildCommand(address, command, true, false, false);
        const auto wordWrite    = SMBusSkylakeIMCHardware::BuildCommand(address, command, true, false, true);
        const auto swappedWord  = SMBusSkylakeIMCHardware::SwapWord(word);
        const auto bytePayload  = SMBusSkylakeIMCHardware::EncodeWriteData(word, false);
        const auto wordPayload  = SMBusSkylakeIMCHardware::EncodeWriteData(word, true);

        // Assert
        expect(first.Command == 0x9Cu && first.Status == 0xA8u && first.Data == 0xB4u,
            "Channel zero must use its PCI mailbox offsets.");
        expect(second.Command == 0xA0u && second.Status == 0xACu && second.Data == 0xB8u,
            "Channel one must use its PCI mailbox offsets.");
        expect(byteRead == 0x200C50A5u && byteWrite == 0x200CD0A5u && byteData == 0x200850A5u,
            "Byte commands must select the pointer only for the byte protocol and write only for writes.");
        expect(wordRead == 0x200A50A5u && wordWrite == 0x200AD0A5u,
            "Word commands must select two bytes and distinguish reads from writes.");
        expect(swappedWord == 0xFF80u, "A word must swap both bytes.");
        expect(bytePayload == 0x00FF0000u && wordPayload == 0xFF800000u,
            "The data register must store the byte or swapped word in its upper half.");
    }

    /// <summary>
    /// Verifies that a read-only probe distinguishes a populated register bank from an unavailable one.
    /// </summary>
    void test_probe()
    {
        // Arrange
        TestMailbox mailbox;
        int error = 0;
        mailbox.Values[0x9Cu] = 0x42u;
        mailbox.Values[0xA0u] = 0xFFFFFFFFu;
        const auto read = [&mailbox](std::uint32_t offset, std::uint32_t& value, int& readError)
        {
            return mailbox.read(offset, value, readError);
        };

        // Act
        const auto available = SkylakeImcTransport::probe(0, read, error);
        const auto invalid   = SkylakeImcTransport::probe(1, read, error);

        // Assert
        expect(available && !invalid && error == EIO, "Only the populated mailbox must be detected.");
        expect(mailbox.Writes.empty(), "Discovery must never write PCI configuration.");
    }

    /// <summary>
    /// Checks that Receive Byte sets the mailbox pointer bit for a one-byte read.
    /// </summary>
    void test_receive_byte()
    {
        // Arrange
        TestMailbox mailbox;

        SMBusTransferPacket packet {};
        packet.Address    = 0x36u;
        packet.Length     = 1;
        packet.AccessKind = SMBusTransferAccessKind::ReceiveByte;

        int error = 0;

        // Act
        const auto received = mailbox.transfer(0, packet, false, error);

        // Assert
        expect(received && error == 0 && packet.Data[0] == 0, "The receive must return one byte.");
        expect(mailbox.Writes.size() == 2 && mailbox.Writes[0] == std::make_pair(0x9Cu, 0x200C3600u),
            "The receive command must select the byte-pointer protocol.");

        // Arrange
        const auto accessCount = mailbox.AccessCount;

        // Act
        const auto wrote = mailbox.transfer(0, packet, true, error);

        // Assert
        expect(!wrote && error == EINVAL && mailbox.AccessCount == accessCount,
            "The read-only request shape must reject writes before accessing the mailbox.");

        // Arrange
        packet.Command = 1;

        // Act
        const auto invalid = mailbox.transfer(0, packet, false, error);

        // Assert
        expect(!invalid && error == EINVAL && mailbox.AccessCount == accessCount,
            "The receive must reject a command byte before accessing the mailbox.");
    }

    /// <summary>
    /// Verifies the register offsets, byte order and odd-length tail used for a block read.
    /// </summary>
    void test_block_read()
    {
        // Arrange
        TestMailbox mailbox;
        SMBusTransferPacket packet {};
        packet.Address = 0x50u;
        packet.Command = 0xF9u;
        packet.Length  = 5;
        mailbox.Values[0xA0u] = 0x20001234u;
        int error = 0;

        // Act
        const auto succeeded = mailbox.transfer(1, packet, false, error);

        // Assert
        expect(succeeded && error == 0, "The five-byte SPD transfer must succeed.");
        expect(packet.Data[0] == 0xF9u && packet.Data[1] == 0xFAu && packet.Data[2] == 0xFBu
            && packet.Data[3] == 0xFCu && packet.Data[4] == 0xFDu, "All bytes must retain bus order.");
        expect(mailbox.Writes.size() == 6 && mailbox.Writes[0] == std::make_pair(0xA0u, 0x200A50F9u)
            && mailbox.Writes[2] == std::make_pair(0xA0u, 0x200A50FBu)
            && mailbox.Writes[4] == std::make_pair(0xA0u, 0x200850FDu), "Block reads must use words and a trailing byte.");
        expect(mailbox.Values[0xA0u] == 0x20001234u, "The previous command fields must be restored.");
    }

    /// <summary>
    /// Verifies DDR4 page select, optional word swapping and rejection of unrelated writes.
    /// </summary>
    void test_writes()
    {
        // Arrange
        TestMailbox mailbox;
        SMBusTransferPacket page {};
        page.Address = 0x37u;
        page.Length  = 1;
        page.Data[0] = 0xFFu;
        SMBusTransferPacket word {};
        word.Address = 0x18u;
        word.Command = 0x05u;
        word.Length  = 2;
        word.Flags   = SMBusTransferFlags::WordSwap;
        word.Data[0] = 0x12u;
        word.Data[1] = 0x34u;
        int error = 0;

        // Act
        const auto pageSelected = mailbox.transfer(0, page, true, error);
        const auto wordWritten  = mailbox.transfer(0, word, true, error);
        const auto wordRead     = mailbox.transfer(0, word, false, error);
        const auto accessCount  = mailbox.AccessCount;
        page.Address = 0x22u;
        const auto rejected = !mailbox.transfer(0, page, true, error);

        // Assert
        expect(pageSelected && wordWritten && wordRead, "All supported requests must succeed.");
        expect(mailbox.Writes[0] == std::make_pair(0xB4u, 0x00FF0000u)
            && mailbox.Writes[1] == std::make_pair(0x9Cu, 0x2008B700u), "Page select must send one byte-data write.");
        expect(mailbox.Writes[3] == std::make_pair(0xB4u, 0x34120000u)
            && mailbox.Writes[4] == std::make_pair(0x9Cu, 0x200A9805u), "Word writes must apply both byte-order transforms.");
        expect(word.Data[0] == 0x06u && word.Data[1] == 0x05u, "Word-swap must reverse the returned bytes.");
        expect(rejected && error == EACCES && mailbox.AccessCount == accessCount,
            "Unrelated writes must be rejected before reaching PCI.");
    }

    /// <summary>
    /// Verifies request validation, error mapping and preservation of the output buffer on failure.
    /// </summary>
    void test_failures()
    {
        // Arrange
        TestMailbox mailbox;
        SMBusTransferPacket packet {};
        packet.Address = 0x50u;
        packet.Command = 0xFEu;
        packet.Length  = 3;
        packet.Data[0] = 0x99u;
        int error = 0;

        // Act
        const auto malformed = !mailbox.transfer(0, packet, false, error) && error == EINVAL;
        packet.Length = 1;
        packet.AccessKind = SMBusTransferAccessKind::ProcessCallRead;
        const auto unsupported = !mailbox.transfer(0, packet, true, error) && error == EOPNOTSUPP;
        const auto noAccess    = mailbox.AccessCount == 0;
        packet.AccessKind = SMBusTransferAccessKind::Default;
        mailbox.ReadFailure = 0xA8u;
        const auto readError = !mailbox.transfer(0, packet, false, error) && error == EIO;
        mailbox.ReadFailure = 0;
        mailbox.TargetMissing = true;
        const auto noTarget = !mailbox.transfer(0, packet, false, error) && error == ENXIO;
        mailbox.TargetMissing = false;
        mailbox.WriteFailure = 0x9Cu;
        const auto writeError = !mailbox.transfer(0, packet, false, error) && error == EACCES;

        // Assert
        expect(malformed && unsupported && noAccess, "A crossing block or a process call must not reach the mailbox.");
        expect(readError && noTarget && writeError, "PCI access errors must not look like missing targets.");
        expect(packet.Data[0] == 0x99u, "Failed transactions must not publish a read result.");
    }

    /// <summary>
    /// Verifies TSOD restoration, recovery and rejection of interfering commands.
    /// </summary>
    void test_mailbox_ownership()
    {
        // Arrange
        TestMailbox mailbox;
        mailbox.Values[0x9Cu] = 0x20181234u;
        mailbox.StuckUntilToggled = true;
        SMBusTransferPacket packet {};
        packet.Address = 0x50u;
        packet.Command = 0x02u;
        packet.Length  = 1;
        int error = 0;

        // Act
        const auto recovered  = mailbox.transfer(0, packet, false, error);
        const auto restored   = mailbox.Values[0x9Cu];
        mailbox.StuckUntilToggled = false;
        mailbox.Interferes        = true;
        const auto rejected = !mailbox.transfer(0, packet, false, error);

        // Assert
        expect(recovered && mailbox.Writes[0] == std::make_pair(0x9Cu, 0x20001234u)
            && restored == 0x20101234u, "Firmware TSOD fields must be restored.");
        expect(rejected && error == EAGAIN && mailbox.Values[0x9Cu] == 0x20005003u,
            "Interference must not overwrite another master's command.");
    }

    /// <summary>
    /// Checks that a transfer succeeds with no peer and fails if the peer command changes.
    /// </summary>
    void test_peer_channel()
    {
        // Arrange
        TestMailbox mailbox;
        mailbox.Values[0xA0u] = 0xFFFFFFFFu;
        mailbox.Values[0xACu] = 0xFFFFFFFFu;
        SMBusTransferPacket packet {};
        packet.Address = 0x50u;
        packet.Command = 0x02u;
        packet.Length  = 1;
        int error = 0;

        // Act
        const auto oneChannel = mailbox.transfer(0, packet, false, error);
        mailbox.Values[0xA0u] = 0x1234u;
        mailbox.Values[0xACu] = 0;
        mailbox.PeerInterferes = true;
        packet.Command = 0x03u;
        const auto rejected = !mailbox.transfer(0, packet, false, error);

        // Assert
        expect(oneChannel && packet.Data[0] == 0x02u,
            "An absent peer must permit transfer, and the failed read must preserve its output.");
        expect(rejected && error == EAGAIN && mailbox.Values[0xA0u] == 0x1235u,
            "A competing peer must not be overwritten.");
    }

    /// <summary>
    /// Verifies that a persistently busy transaction times out.
    /// </summary>
    void test_timeout()
    {
        // Arrange
        TestMailbox mailbox;
        mailbox.NeverCompletes = true;
        SMBusTransferPacket packet {};
        packet.Address = 0x50u;
        packet.Command = 0x02u;
        packet.Length  = 1;
        int error = 0;

        // Act
        const auto succeeded = mailbox.transfer(0, packet, false, error);

        // Assert
        expect(!succeeded && error == ETIMEDOUT, "A mailbox still busy after recovery must time out.");
        expect(mailbox.Writes.size() == 2 && (mailbox.Values[0x9Cu] & 0x00080000u) != 0,
            "A timed-out active command must not be replaced with stale state.");
    }
}

/// <summary>
/// Runs the synthetic Skylake IMC transaction tests.
/// </summary>
/// <returns>Zero when all cases pass; otherwise one.</returns>
int main()
{
    try
    {
        test_shared_protocol();
        test_probe();
        test_receive_byte();
        test_block_read();
        test_writes();
        test_failures();
        test_mailbox_ownership();
        test_peer_channel();
        test_timeout();
    }
    catch (const std::exception& exception)
    {
        std::fprintf(stderr, "%s\n", exception.what());

        return 1;
    }

    return 0;
}
