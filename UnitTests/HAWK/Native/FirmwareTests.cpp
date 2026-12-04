// SPDX-License-Identifier: MPL-2.0

#include <cstdio>

#include "HAWK/Firmware/EcCommandFirmware.h"
#include "HAWK/Firmware/LenovoLegionFirmware.h"

namespace
{
    /// <summary>
    /// Prints the failure message when a firmware assertion fails.
    /// </summary>
    /// <param name="condition">The tested result.</param>
    /// <param name="message">The failed behavior to report.</param>
    /// <returns>The tested result.</returns>
    bool Expect(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "%s\n", message);
        }

        return condition;
    }

    /// <summary>
    /// Checks Compal profile selection from complete SMBIOS baseboard records.
    /// </summary>
    /// <returns>True if complete Compal records select the expected profile and malformed records are rejected.</returns>
    bool TestCompalFirmwareGate()
    {
        // Arrange: place a Compal baseboard structure after a record with no strings.
        uint8_t table[] =
        {
            0, 4, 0, 0, 0, 0,
            2, 6, 1, 0, 1, 2,
            'C', 'o', 'm', 'p', 'a', 'l', 0, 'P', 'A', 'R', '1', '0', 0, 0
        };

        constexpr uint32_t ProductIndexOffset = 11;

        // Act and assert: the complete record selects the triple profile; the truncated record selects none.
        const auto valid = Expect(EcCommandFirmware::ResolveFanProfile(table, sizeof(table)) == BLACKSHARP_EC_FAN_COMPAL_TRIPLE,
                                  "The complete baseboard record did not select the triple profile.")
            && Expect(EcCommandFirmware::ResolveFanProfile(table, sizeof(table) - 1) == BLACKSHARP_EC_FAN_UNSUPPORTED,
                      "An unterminated SMBIOS string set selected a fan profile.");

        // Act: point the product index beyond the validated string set.
        table[ProductIndexOffset] = 3;

        // Assert: an invalid product-string index cannot select a profile.
        return valid
            && Expect(EcCommandFirmware::ResolveFanProfile(table, sizeof(table)) == BLACKSHARP_EC_FAN_UNSUPPORTED,
                      "An invalid SMBIOS string index selected a fan profile.");
    }

    /// <summary>
    /// Checks complete and truncated SMBIOS records used by the Windows firmware gate.
    /// </summary>
    /// <returns>Whether valid identities and malformed-record rejection passed.</returns>
    bool TestLegionWindowsFirmwareGate()
    {
        // Arrange: the system product is a machine type and its version carries the model name.
        unsigned char records[] =
        {
            0, 6, 0, 0, 0, 1,
            'G', 'K', 'C', 'N', '6', '0', 'W', 'W', 0, 0,
            1, 7, 1, 0, 1, 2, 3,
            'L', 'E', 'N', 'O', 'V', 'O', 0,
            '8', '2', 'J', 'Q', 0,
            'L', 'e', 'g', 'i', 'o', 'n', ' ', '5', ' ', 'P', 'r', 'o', ' ', '1', '6', 'A', 'C', 'H', '6', 'H', 0, 0,
            127, 4, 2, 0, 0, 0,
        };

        // Act and assert: check the firmware gate with complete, missing, or truncated identity data.
        if (!Expect(LenovoLegionFirmware::IsSupported(records, sizeof(records)),
                    "The Windows SMBIOS gate rejected a supported system version.")
         || !Expect(!LenovoLegionFirmware::IsSupported(nullptr, sizeof(records)),
                    "The Windows SMBIOS gate accepted a missing stream.")
         || !Expect(!LenovoLegionFirmware::IsSupported(records, 20),
                    "The Windows SMBIOS gate accepted a truncated system record."))
        {
            return false;
        }

        // Act: change the BIOS family to an unsupported value.
        records[6] = 'J';

        if (!Expect(!LenovoLegionFirmware::IsSupported(records, sizeof(records)),
                    "The Windows SMBIOS gate accepted an unsupported BIOS family."))
        {
            return false;
        }

        records[6] = 'G';
        records[1] = 3;

        // Assert
        return Expect(!LenovoLegionFirmware::IsSupported(records, sizeof(records)),
                      "The Windows SMBIOS gate accepted an invalid formatted-record length.");
    }
}

/// <summary>
/// Runs the HAWK Compal/Legion SMBIOS parser checks.
/// </summary>
/// <returns>Whether both firmware parser checks passed.</returns>
bool TestHawkFirmware()
{
    return TestCompalFirmwareGate()
        && TestLegionWindowsFirmwareGate();
}
