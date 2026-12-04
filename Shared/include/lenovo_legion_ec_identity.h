// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include "string_utilities.h"

/**
 * LegionEcIsSupported - Matches documented GKCN Gen-6 Legion product identities.
 * @vendor: SMBIOS system manufacturer.
 * @product: SMBIOS system product name.
 * @systemVersion: SMBIOS system version containing the marketing model name.
 * @bios: SMBIOS BIOS version.
 *
 * Return: Whether a listed Legion model matches with a GKCNnnWW BIOS identifier.
 */
static inline bool LegionEcIsSupported(
    const char* vendor,
    const char* product,
    const char* systemVersion,
    const char* bios)
{
    /**
     * Lists model names with the documented GKCN target-table layout.
     */
    static const char* const models[] =
    {
        "Legion 5 15ACH6H",
        "Legion 5 17ACH6H",
        "Legion 5 Pro 16ACH6H",
        "Legion 7 16ACHg6",
        "Lenovo Legion 5 15ACH6H",
        "Lenovo Legion 5 17ACH6H",
        "Lenovo Legion 5 Pro 16ACH6H",
        "Lenovo Legion 7 16ACHg6"
    };

    unsigned int index;

    if (!AsciiEquals(vendor, "LENOVO") || bios == 0)
    {
        return false;
    }

    // Require the full family, two decimal release digits and the Lenovo WW suffix.
    for (index = 0; index < 8; ++index)
    {
        if (bios[index] == '\0')
        {
            return false;
        }
    }

    if (bios[0] != 'G'
     || bios[1] != 'K'
     || bios[2] != 'C'
     || bios[3] != 'N'
     || bios[4] < '0'
     || bios[4] > '9'
     || bios[5] < '0'
     || bios[5] > '9'
     || bios[6] != 'W'
     || bios[7] != 'W'
     || bios[8] != '\0')
    {
        return false;
    }

    // Match either firmware model field against the documented product list.
    for (index = 0; index < sizeof(models) / sizeof(models[0]); ++index)
    {
        if (AsciiEquals(product, models[index]) || AsciiEquals(systemVersion, models[index]))
        {
            return true;
        }
    }

    return false;
}
