// SPDX-License-Identifier: MPL-2.0

#include <cstdio>

#include "ite8883_bridge.h"

namespace
{
    /// <summary>
    /// Captures the simulated configuration-access sequence.
    /// </summary>
    struct RecoveryFixture
    {
        /// <summary>
        /// The identity returned by the simulated downstream chip.
        /// </summary>
        unsigned short DownstreamChipID;

        /// <summary>
        /// The number of operations observed in the sequence.
        /// </summary>
        unsigned int OperationCount;

        /// <summary>
        /// Whether each observed operation matches its expected position.
        /// </summary>
        bool SequenceMatches;
    };

    /// <summary>
    /// The simulated controller state for the current recovery call.
    /// </summary>
    RecoveryFixture s_fixture;

    /// <summary>
    /// Records a configuration write to the simulated controller.
    /// </summary>
    /// <param name="port">The configuration port.</param>
    /// <param name="registerIndex">The configuration register.</param>
    /// <param name="value">The value written to the register.</param>
    void WriteConfiguration(unsigned short port, unsigned char registerIndex, unsigned char value)
    {
        s_fixture.SequenceMatches &= s_fixture.OperationCount == 0
                                  && port          == 0x4E
                                  && registerIndex == 0x22
                                  && value         == 0x80;

        ++s_fixture.OperationCount;
    }

    /// <summary>
    /// Records the settling interval in the simulated sequence.
    /// </summary>
    /// <param name="milliseconds">The requested delay in milliseconds.</param>
    void WaitMilliseconds(unsigned int milliseconds)
    {
        s_fixture.SequenceMatches &= s_fixture.OperationCount == 1
                                  && milliseconds == 1;

        ++s_fixture.OperationCount;
    }

    /// <summary>
    /// Records an identity-register read from the simulated controller.
    /// </summary>
    /// <param name="port">The configuration port.</param>
    /// <param name="registerIndex">The configuration register.</param>
    /// <returns>The requested byte of the simulated downstream identity.</returns>
    unsigned char ReadConfiguration(unsigned short port, unsigned char registerIndex)
    {
        const bool readingHighByte = registerIndex == 0x20;

        s_fixture.SequenceMatches &= port == 0x4E
                                  && (readingHighByte ? s_fixture.OperationCount == 2 : registerIndex == 0x21
                                  && s_fixture.OperationCount == 3);

        ++s_fixture.OperationCount;

        return static_cast<unsigned char>(readingHighByte ? s_fixture.DownstreamChipID >> 8 : s_fixture.DownstreamChipID & 0xFF);
    }

    /// <summary>
    /// Checks that only the bridge at the secondary configuration port triggers recovery.
    /// </summary>
    /// <returns>True when all other identities leave the simulated controller untouched.</returns>
    bool TestRecoveryGuard()
    {
        // Arrange
        s_fixture = { 0x8733, 0, true };

        // Act
        const auto primary       = RecoverIte8883Bridge(0x2E, 0x8883, WriteConfiguration, WaitMilliseconds, ReadConfiguration);
        const auto healthy       = RecoverIte8883Bridge(0x4E, 0x8733, WriteConfiguration, WaitMilliseconds, ReadConfiguration);
        const auto nonresponding = RecoverIte8883Bridge(0x4E, 0xFFFF, WriteConfiguration, WaitMilliseconds, ReadConfiguration);

        // Assert
        if (!IsIte8883Bridge(0x4E, 0x8883)
         || IsIte8883Bridge(0x2E, 0x8883)
         || IsIte8883Bridge(0x4E, 0x8733)
         || primary != 0
         || healthy != 0
         || nonresponding != 0
         || s_fixture.OperationCount != 0)
        {
            std::fputs("The IT8883 recovery gate accepted a nonmatching port or identity.\n", stderr);
            return false;
        }

        return true;
    }

    /// <summary>
    /// Defines the reported identity for one simulated recovery outcome.
    /// </summary>
    struct RecoveryCase
    {
        /// <summary>
        /// The chip ID read after commanding the bridge.
        /// </summary>
        unsigned short ReadChipID;

        /// <summary>
        /// The identity that recovery should return. Zero denotes rejection.
        /// </summary>
        unsigned short ExpectedChipID;
    };

    /// <summary>
    /// Checks the recovery access order. Verifies that only supported downstream identities are returned.
    /// </summary>
    /// <returns>True when every recovery attempt matches the expected sequence and outcome.</returns>
    bool TestRecoverySequence()
    {
        // Arrange
        constexpr RecoveryCase cases[] =
        {
            { 0x8733, 0x8733 },
            { 0x8792, 0x8792 },
            { 0x8883, 0 },
            { 0xFFFF, 0 },
            { 0x0000, 0 },
            { 0x8689, 0 },
        };

        // Replay the recovery for each downstream identity in the fixture.
        for (const auto& testCase : cases)
        {
            s_fixture = { testCase.ReadChipID, 0, true };

            // Act
            const auto result = RecoverIte8883Bridge(0x4E, 0x8883, WriteConfiguration, WaitMilliseconds, ReadConfiguration);

            // Assert
            if (result != testCase.ExpectedChipID || !s_fixture.SequenceMatches || s_fixture.OperationCount != 4)
            {
                std::fprintf(stderr, "Unexpected IT8883 recovery result or access sequence for chip ID 0x%04X.\n",
                             static_cast<unsigned int>(testCase.ReadChipID));
                return false;
            }
        }

        return true;
    }
}

/// <summary>
/// Runs the ITE bridge recovery tests.
/// </summary>
/// <returns>True when both recovery checks pass.</returns>
bool TestIte8883BridgeRecovery()
{
    const bool guardPassed    = TestRecoveryGuard();
    const bool sequencePassed = TestRecoverySequence();

    return guardPassed && sequencePassed;
}
