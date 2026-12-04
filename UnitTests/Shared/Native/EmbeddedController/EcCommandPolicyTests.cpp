// SPDX-License-Identifier: MPL-2.0

#include <cstdio>

#include "Shared/Core/StringUtilities.h"
#include "Shared/include/blacksharp_ec_command_policy.h"
#include "Shared/include/string_utilities.h"

namespace
{
    /// <summary>
    /// Reports a failing EC policy assertion.
    /// </summary>
    /// <param name="condition">The asserted result.</param>
    /// <param name="message">The failed behavior to report.</param>
    /// <returns>The assertion result.</returns>
    bool Expect(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "%s\n", message);
        }

        return condition;
    }

    /// <summary>
    /// Verifies indexed lookup in a byte range and rejection of a missing terminator.
    /// </summary>
    /// <returns>True if the lookup results match the expected addresses and null results.</returns>
    bool TestStringLookup()
    {
        // Arrange
        constexpr uint8_t bytes[] = { 'a', 0, 'b', 'c', 0, 'd' };

        // Act and assert
        return Expect(StringUtilities::FindString(bytes, bytes + sizeof(bytes), 1)
                        == reinterpret_cast<const char*>(bytes), "The first string was not found.")
            && Expect(StringUtilities::FindString(bytes, bytes + sizeof(bytes), 2)
                        == reinterpret_cast<const char*>(bytes + 2), "The second string was not found.")
            && Expect(StringUtilities::FindString(bytes, bytes + sizeof(bytes), 0) == nullptr,
                      "Index zero returned a string.")
            && Expect(StringUtilities::FindString(bytes, bytes + sizeof(bytes), 3) == nullptr,
                      "An unterminated entry returned a string.")
            && Expect(StringUtilities::FindString(bytes, bytes + 5, 3) == nullptr,
                      "A missing entry returned a string.")
            && Expect(StringUtilities::FindString(nullptr, bytes + sizeof(bytes), 1) == nullptr,
                      "Null input returned a string.");
    }

    /// <summary>
    /// Checks that ASCII identity matching ignores case but requires complete, non-null identifiers.
    /// </summary>
    /// <returns>Whether every common identity comparison passed.</returns>
    bool TestAsciiIdentityComparison()
    {
        // Arrange
        constexpr char First[]  = "Controller";
        constexpr char Second[] = "controller";

        // Act and assert
        return Expect(AsciiEquals(First, Second), "ASCII letter case changed the identity result.")
            && Expect(AsciiEquals("", ""), "Empty identifiers did not match.")
            && Expect(!AsciiEquals(First, "Controller-extra"), "A longer identifier matched its prefix.")
            && Expect(!AsciiEquals("Controller-extra", First), "A prefix matched its longer identifier.")
            && Expect(!AsciiEquals(nullptr, First), "A missing first identifier matched.")
            && Expect(!AsciiEquals(First, nullptr), "A missing second identifier matched.")
            && Expect(!AsciiEquals(nullptr, nullptr), "Two missing identifiers were accepted.")
            && Expect(FoldAscii('Z') == 'z' && FoldAscii('7') == '7',
                      "ASCII folding changed a nonletter or failed to fold an uppercase letter.");
    }

    /// <summary>
    /// Checks Compal fan-profile selection for complete manufacturer/product identities.
    /// </summary>
    /// <returns>True if Compal identities resolve to their profiles and incomplete or foreign identities are rejected.</returns>
    bool TestFanProfileIdentity()
    {
        // Act and assert: resolve complete Compal identities plus nonmatching manufacturer/product names.
        return Expect(BlackSharpEcResolveFanProfile("COMPAL", "israa") == BLACKSHARP_EC_FAN_COMPAL_LEGACY,
                      "The legacy profile did not match case-insensitively.")
            && Expect(BlackSharpEcResolveFanProfile("Compal Electronics, Inc.", "IBL80") == BLACKSHARP_EC_FAN_COMPAL_DUAL,
                      "The dual profile did not match the full manufacturer name.")
            && Expect(BlackSharpEcResolveFanProfile("Compal", "PAR10-extra") == BLACKSHARP_EC_FAN_UNSUPPORTED,
                      "A partial board product name was accepted.")
            && Expect(BlackSharpEcResolveFanProfile("Other OEM", "PAR10") == BLACKSHARP_EC_FAN_UNSUPPORTED,
                      "A non-Compal manufacturer was accepted.");
    }

    /// <summary>
    /// Checks every command/payload combination against the supported profiles and default denial policy.
    /// </summary>
    /// <returns>Whether the complete command/value matrix matched the intended allowlist.</returns>
    bool TestCommandAllowlist()
    {
        // Arrange: exercise each firmware profile, including unresolved firmware.
        constexpr blacksharp_ec_fan_profile profiles[] =
        {
            BLACKSHARP_EC_FAN_UNSUPPORTED,
            BLACKSHARP_EC_FAN_COMPAL_LEGACY,
            BLACKSHARP_EC_FAN_COMPAL_DUAL,
            BLACKSHARP_EC_FAN_COMPAL_TRIPLE
        };

        // Check the command and payload matrix for each profile, including the unsupported profile.
        for (const auto profile : profiles)
        {
            // Check all payload values for each possible command byte.
            for (unsigned int command = 0; command < 256; ++command)
            {
                // Compare the policy result with the expected result for each payload byte.
                for (unsigned int value = 0; value < 256; ++value)
                {
                    const bool expected = profile != BLACKSHARP_EC_FAN_UNSUPPORTED
                        && (command == 0x46 || (profile == BLACKSHARP_EC_FAN_COMPAL_TRIPLE && command == 0x48))
                        && (value <= 100 || (profile != BLACKSHARP_EC_FAN_COMPAL_LEGACY && value == 0x84));

                    // Act: evaluate the policy for this profile, command, and payload.
                    const auto actual = BlackSharpEcIsFanWriteAllowed(
                        profile, static_cast<unsigned char>(command), static_cast<unsigned char>(value)) != 0;

                    // Assert: the policy result matches the expected allowlist.
                    if (!Expect(actual == expected, "The EC write policy disagreed with the expected allowlist."))
                    {
                        return false;
                    }
                }
            }
        }

        return true;
    }
}

/// <summary>
/// Runs shared string/ASCII checks plus Compal fan-profile/command-policy assertions.
/// </summary>
/// <returns>Whether every shared policy assertion passed.</returns>
bool TestEcCommandPolicy()
{
    return TestStringLookup()
        && TestAsciiIdentityComparison()
        && TestFanProfileIdentity()
        && TestCommandAllowlist();
}
