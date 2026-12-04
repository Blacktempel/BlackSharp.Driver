// SPDX-License-Identifier: MPL-2.0

#include <cstdio>
#include <stdint.h>

#include "Shared/CPU/AmdSmuCommandPolicy.h"

namespace
{
    /// <summary>
    /// The direct command fields consumed by the mailbox policy.
    /// </summary>
    struct CommandPacket
    {
        /// <summary>
        /// The command register address.
        /// </summary>
        uint32_t MessageRegister;

        /// <summary>
        /// The completion register address.
        /// </summary>
        uint32_t ResponseRegister;

        /// <summary>
        /// The first argument register address.
        /// </summary>
        uint32_t ArgumentRegister;

        /// <summary>
        /// The command identifier.
        /// </summary>
        uint32_t Message;

        /// <summary>
        /// The number of input arguments.
        /// </summary>
        uint32_t ArgumentCount;

        /// <summary>
        /// The number of result arguments.
        /// </summary>
        uint32_t ResultCount;
    };

    /// <summary>
    /// Checks the direct command allowlist for each supported CPU signature.
    /// </summary>
    /// <returns>True if every tested command and mailbox matches the expected policy.</returns>
    bool TestRawCommandAllowlist()
    {
        // Arrange
        constexpr uint32_t expectedCommands[] =
        {
            3, 4, 5, 6, 8, 10, 11, 12, 13, 14, 15, 20, 35, 54, 58, 61, 66, 67,
            71, 84, 89, 91, 92, 95, 98, 101, 102, 104, 108, 109, 110, 111, 112, 119, 123,
        };

        constexpr uint32_t signatures[] =
        {
            0x1701, 0x1708, 0x1731, 0x1771, 0x1920, 0x1921, 0x1961, 0x1A44, 0x1711, 0x1718, 0x1720, 0x1760,
        };

        // Check all command bytes for the expected mailbox of each CPU signature.
        for (const auto signature : signatures)
        {
            CommandPacket packet{ 0x03B10524, 0x03B10570, 0x03B10A40, 0, 6, 6 };

            if (signature == 0x1701 || signature == 0x1708)
            {
                packet = { 0x03B1051C, 0x03B10568, 0x03B10590, 0, 6, 6 };
            }
            else if (signature == 0x1711 || signature == 0x1718 || signature == 0x1720 || signature == 0x1760)
            {
                packet = { 0x03B10A20, 0x03B10A80, 0x03B10A88, 0, 6, 6 };
            }

            // Compare each command byte with the expected allowlist.
            for (uint32_t command = 0; command < 256; ++command)
            {
                bool expected = false;

                // Match the command byte against the expected identifiers.
                for (const auto id : expectedCommands)
                {
                    expected |= command == id;
                }

                // Act and assert
                packet.Message = command;

                if (AmdSmuCommandPolicy::IsRawCommandAllowed(signature >> 8, signature & 0xFF, packet) != expected)
                {
                    std::fprintf(stderr, "Unexpected direct SMU policy result for CPU %#x, command %#x.\n", signature, command);
                    return false;
                }
            }
        }

        return true;
    }

    /// <summary>
    /// Checks the raw SMU allowlist at its CPU, mailbox, and argument limits.
    /// </summary>
    /// <returns>Whether each request-validation check matches the expected result.</returns>
    bool TestRawCommandBoundaries()
    {
        // Arrange
        constexpr CommandPacket allowed     = { 0x03B10524, 0x03B10570, 0x03B10A40, 123, 0, 0 };
        constexpr CommandPacket wrongLayout = { 0x03B10524, 0x03B10570, 0x03B10A44, 123, 6, 6 };
        constexpr CommandPacket extraInput  = { 0x03B10524, 0x03B10570, 0x03B10A40, 123, 7, 6 };
        constexpr CommandPacket extraOutput = { 0x03B10524, 0x03B10570, 0x03B10A40, 123, 6, 7 };
        constexpr CommandPacket version     = { 0x03B10524, 0x03B10570, 0x03B10A40, 2, 0, 1 };
        constexpr CommandPacket versionArgs = { 0x03B10524, 0x03B10570, 0x03B10A40, 2, 1, 1 };
        constexpr CommandPacket versionMore = { 0x03B10524, 0x03B10570, 0x03B10A40, 2, 0, 2 };

        // Act and assert
        return  AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x71, allowed)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x70, allowed)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x01, allowed)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x71, wrongLayout)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x71, extraInput)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x71, extraOutput)
            &&  AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x71, version)
            &&  AmdSmuCommandPolicy::IsRawCommandAllowed(0x19, 0x20, version)
            &&  AmdSmuCommandPolicy::IsRawCommandAllowed(0x19, 0x21, version)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x19, 0x61, version)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x71, versionArgs)
            && !AmdSmuCommandPolicy::IsRawCommandAllowed(0x17, 0x71, versionMore)
            &&  AmdSmuCommandPolicy::IsRawCommandHostBridgeAllowed(2, 0x1480)
            && !AmdSmuCommandPolicy::IsRawCommandHostBridgeAllowed(2, 0x14D8)
            &&  AmdSmuCommandPolicy::IsRawCommandHostBridgeAllowed(123, 0x14D8);
    }
}

/// <summary>
/// Runs the direct SMU allowlist and request-validation checks.
/// </summary>
/// <returns>Zero if both checks pass.</returns>
int main()
{
    if (!TestRawCommandAllowlist())
    {
        return 1;
    }

    if (!TestRawCommandBoundaries())
    {
        std::fputs("The direct SMU policy rejected a valid boundary or accepted an invalid one.\n", stderr);
        return 1;
    }

    return 0;
}
