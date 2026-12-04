// SPDX-License-Identifier: MPL-2.0

#include <cstdint>
#include <cstdio>
#include <limits>
#include <utility>
#include <vector>

#include "Shared/GPU/AmdGpuMemoryTemperature.h"

namespace
{
    /// <summary>
    /// Reports a failed native regression check in release and debug builds.
    /// </summary>
    /// <param name="condition">The result of the check.</param>
    /// <param name="message">Describes the expected behavior.</param>
    /// <returns>Whether the check passed.</returns>
    bool expect(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "%s\n", message);
        }

        return condition;
    }

    /// <summary>
    /// Checks table layout selection by revision, including rejection of overflowing register addresses.
    /// </summary>
    /// <returns>Whether the shared table policy passed every check.</returns>
    bool test_layouts()
    {
        using namespace AmdGpuMemoryTemperature;

        // Arrange
        TableLayout layout {};

        // Act and assert
        // Compare every 16-bit revision with each family's supported table revisions.
        for (uint32_t revision = 0; revision <= 0xFFFF; ++revision)
        {
            if (!expect(TryGetLayout(0x290000u | revision, layout) == (revision == 9), "Family four allowlist changed.")
             || !expect(TryGetLayout(0x3A0000u | revision, layout) == (revision >= 8 && revision <= 17), "Family six allowlist changed.")
             || !expect(TryGetLayout(0x4E0000u | revision, layout) == (revision <= 12), "Family seven allowlist changed.")
             || !expect(TryGetLayout(0x660000u | revision, layout) == (revision == 1 || (revision >= 3 && revision <= 6)), "Family eight allowlist changed."))
            {
                return false;
            }
        }

        if (!expect(TryGetLayout(0x4E0008, layout) && layout.Count == 12 && layout.FirstOffset == 84 && layout.Stride == 8, "The twelve-sensor table layout changed.")
         || !expect(TryGetLayout(0x4E0009, layout) && layout.Count == 24, "The twenty-four-sensor table layout changed.")
         || !expect(TryGetLayout(0x3A000D, layout) && layout.FirstOffset == 44, "The moved family-six fields changed.")
         || !expect(TryGetLayout(0x660004, layout) && layout.FirstOffset == 80, "Family-eight revision four offset changed.")
         || !expect(TryGetLayout(0x660006, layout) && layout.FirstOffset == 68, "Family-eight revision six offset changed."))
        {
            return false;
        }

        // Arrange
        uint64_t offset = 0;
        const auto maximum = std::numeric_limits<uint64_t>::max();

        // Act and assert
        return expect(TryGetTableOffset(0x1000000, 0x2000000, 0x1002000, offset) && offset == 0x2000, "Valid aperture translation failed.")
            && expect(!TryGetTableOffset(0x1000000, 0x2000000, 0xFFFFFF, offset), "An address before the aperture was accepted.")
            && expect(!TryGetTableOffset(1, maximum, maximum - 1, offset), "An overflowing table mapping was accepted.")
            && expect(!TryGetTableOffset(0, 0x1000000, 0x100, offset), "A zero aperture was accepted.")
            && expect(IsSupportedDevice(0x66A0) && IsSupportedDevice(0x75FF) && !IsSupportedDevice(0x7600), "The device allowlist changed.")
            && expect(GetTableVersionMessage(0x6860) == 37 && GetTableVersionMessage(0x66B0) == 25
                && GetTableVersionMessage(0x744C) == 20, "Device-specific table-version messages changed.");
    }

    /// <summary>
    /// Exercises the shared SMU handshake with recorded register reads and writes.
    /// </summary>
    /// <returns>Whether command order, errors, and the mailbox poll limit are correct.</returns>
    bool test_mailbox()
    {
        using namespace AmdGpuMemoryTemperature;

        // Arrange
        std::vector<std::pair<uint32_t, uint32_t>> writes;

        uint32_t initialResponse = 1;
        uint32_t completion = 1;
        uint32_t delays = 0;
        bool submitted = false;

        const auto read = [&](uint32_t offset)
        {
            return offset == ArgumentRegisters[1] ? 0x4E0009u : submitted ? completion : initialResponse;
        };

        const auto write = [&](uint32_t offset, uint32_t value)
        {
            writes.emplace_back(offset, value);

            if (offset == MessageRegisters[1])
            {
                submitted = true;
            }
        };

        const auto delay = [&](uint32_t)
        {
            ++delays;
        };

        uint32_t argument = 4;

        // Act and assert
        if (!expect(SendMessage(read, write, delay, true, 9, true, argument) == MessageResult::Success,
                "The firmware refresh message failed.")
         || !expect(writes == std::vector<std::pair<uint32_t, uint32_t>>{
                    { ResponseRegisters[1], 0 }, { ArgumentRegisters[1], 4 }, { MessageRegisters[1], 9 } }
                && argument == 0x4E0009, "Mailbox clear/argument/doorbell order changed."))
        {
            return false;
        }

        // Arrange: leave the mailbox occupied for every poll.
        writes.clear();
        submitted = false;
        initialResponse = 0;

        // Act and assert
        if (!expect(SendMessage(read, write, delay, true, 7, false, argument) == MessageResult::Timeout
                && writes.empty() && delays == MailboxPollCount, "An occupied mailbox was written or polled indefinitely."))
        {
            return false;
        }

        // Arrange: make the response register inaccessible.
        initialResponse = 0xFFFFFFFFu;

        // Act and assert
        if (!expect(SendMessage(read, write, delay, true, 7, false, argument) == MessageResult::ProtocolError
                && writes.empty(), "An inaccessible mailbox was written."))
        {
            return false;
        }

        // Arrange: accept submission but never signal completion.
        initialResponse = 1;
        completion = 0;
        delays = 0;

        // Act and assert
        if (!expect(SendMessage(read, write, delay, true, 7, false, argument) == MessageResult::Timeout
                && delays == MailboxPollCount && writes.size() == 2, "Completion timeout or no-argument command framing failed."))
        {
            return false;
        }

        // Arrange: report a firmware rejection after submission.
        completion = 2;
        submitted = false;

        // Act and assert
        return expect(SendMessage(read, write, delay, true, 7, false, argument) == MessageResult::ProtocolError,
            "A firmware rejection was reported as success.");
    }
}

/// <summary>
/// Runs shared AMD layout and mailbox regression checks with simulated registers.
/// </summary>
/// <returns>Zero when every check passed.</returns>
int main()
{
    // Act and assert
    return test_layouts() && test_mailbox() ? 0 : 1;
}
