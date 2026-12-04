// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <stdint.h>

struct SmbiosRecord
{
    /// <summary>
    /// Points to the record's formatted header and fields.
    /// </summary>
    const uint8_t* Data;

    /// <summary>
    /// Points to the first byte of the record's string set.
    /// </summary>
    const uint8_t* Strings;

    /// <summary>
    /// Points one byte past the last string terminator.
    /// </summary>
    const uint8_t* StringsEnd;

    /// <summary>
    /// Stores the formatted record length in bytes.
    /// </summary>
    uint8_t        Size;
};
