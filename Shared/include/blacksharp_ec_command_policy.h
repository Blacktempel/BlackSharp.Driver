// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include "string_utilities.h"

/**
 * enum blacksharp_ec_fan_profile - Identifies a Compal fan command profile.
 * @BLACKSHARP_EC_FAN_UNSUPPORTED: No matching baseboard profile.
 * @BLACKSHARP_EC_FAN_COMPAL_LEGACY: Primary fan command with the legacy automatic value.
 * @BLACKSHARP_EC_FAN_COMPAL_DUAL: Primary or mirrored fan command with the newer automatic value.
 * @BLACKSHARP_EC_FAN_COMPAL_TRIPLE: Primary and third fan commands with the newer automatic value.
 */
enum blacksharp_ec_fan_profile
{
    BLACKSHARP_EC_FAN_UNSUPPORTED,
    BLACKSHARP_EC_FAN_COMPAL_LEGACY,
    BLACKSHARP_EC_FAN_COMPAL_DUAL,
    BLACKSHARP_EC_FAN_COMPAL_TRIPLE
};

/**
 * Identifies the primary or mirrored fan command.
 */
#define BLACKSHARP_EC_COMPAL_PRIMARY_FAN_COMMAND 0x46

/**
 * Identifies the command for the separate third fan.
 */
#define BLACKSHARP_EC_COMPAL_THIRD_FAN_COMMAND 0x48

/**
 * Defines the maximum manual fan duty value in percent.
 */
#define BLACKSHARP_EC_COMPAL_MAXIMUM_DUTY 100

/**
 * Defines the automatic control value for the dual and triple fan profiles.
 */
#define BLACKSHARP_EC_COMPAL_AUTOMATIC 0x84

/**
 * BlackSharpEcResolveFanProfile - Selects a fan command profile for an exact SMBIOS baseboard identity.
 * @manufacturer: The NUL-terminated SMBIOS baseboard manufacturer, or null.
 * @product: The NUL-terminated SMBIOS baseboard product, or null.
 *
 * Return: The matching fan profile, or BLACKSHARP_EC_FAN_UNSUPPORTED.
 */
static inline enum blacksharp_ec_fan_profile BlackSharpEcResolveFanProfile(const char* manufacturer, const char* product)
{
    /**
     * Maps a Compal baseboard product name to its fan command profile.
     */
    struct board_profile
    {
        /**
         * Stores the SMBIOS baseboard product name.
         */
        const char* product_name;

        /**
         * Stores the profile associated with the baseboard product.
         */
        enum blacksharp_ec_fan_profile profile;
    };

    /**
     * Lists the Compal baseboard products with defined fan command profiles.
     */
    static const struct board_profile boards[] =
    {
        { "ISRAA", BLACKSHARP_EC_FAN_COMPAL_LEGACY },
        { "IALAA", BLACKSHARP_EC_FAN_COMPAL_LEGACY },
        { "BCL50", BLACKSHARP_EC_FAN_COMPAL_LEGACY },
        { "EDL71", BLACKSHARP_EC_FAN_COMPAL_LEGACY },
        { "HDL75", BLACKSHARP_EC_FAN_COMPAL_LEGACY },
        { "HDL76", BLACKSHARP_EC_FAN_COMPAL_LEGACY },
        { "IBL80", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "NAP00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "NAP10", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "PAP00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "PALB0", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "QBLB0", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "VAR00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "PAR00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "QBR00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "VAS00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "ZAP00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "AAP01", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "BAP00", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "BAP01", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "AAP10", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "AAP11", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "BAP10", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "BAP11", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "DDR51", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "VAS10", BLACKSHARP_EC_FAN_COMPAL_DUAL },
        { "PAR10", BLACKSHARP_EC_FAN_COMPAL_TRIPLE },
        { "QBR10", BLACKSHARP_EC_FAN_COMPAL_TRIPLE }
    };
    unsigned int index;

    if (!AsciiEquals(manufacturer, "Compal")
     && !AsciiEquals(manufacturer, "Compal Electronics, Inc.")
     && !AsciiEquals(manufacturer, "Compal Electronics Inc."))
    {
        return BLACKSHARP_EC_FAN_UNSUPPORTED;
    }

    // Compare each allowlisted product name and return the profile for an exact match.
    for (index = 0; index < sizeof(boards) / sizeof(boards[0]); ++index)
    {
        if (AsciiEquals(product, boards[index].product_name))
        {
            return boards[index].profile;
        }
    }

    return BLACKSHARP_EC_FAN_UNSUPPORTED;
}

/**
 * BlackSharpEcIsFanWriteAllowed - Checks an OEM command byte and its payload against a board profile.
 * @profile: The selected baseboard fan profile.
 * @command: The requested command byte.
 * @value: The requested single data byte.
 *
 * Return: Nonzero if the selected board profile permits the command and value.
 */
static inline int BlackSharpEcIsFanWriteAllowed(
    enum blacksharp_ec_fan_profile profile, unsigned char command, unsigned char value)
{
    if (profile != BLACKSHARP_EC_FAN_COMPAL_LEGACY
     && profile != BLACKSHARP_EC_FAN_COMPAL_DUAL
     && profile != BLACKSHARP_EC_FAN_COMPAL_TRIPLE)
    {
        return 0;
    }

    if (command != BLACKSHARP_EC_COMPAL_PRIMARY_FAN_COMMAND
     && (profile != BLACKSHARP_EC_FAN_COMPAL_TRIPLE || command != BLACKSHARP_EC_COMPAL_THIRD_FAN_COMMAND))
    {
        return 0;
    }

    // The legacy automatic value (0x04) is already included in the duty byte range.
    return value <= BLACKSHARP_EC_COMPAL_MAXIMUM_DUTY
        || (profile != BLACKSHARP_EC_FAN_COMPAL_LEGACY && value == BLACKSHARP_EC_COMPAL_AUTOMATIC);
}
