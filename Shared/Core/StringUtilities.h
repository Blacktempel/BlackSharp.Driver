// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace StringUtilities
{
    /// <summary>
    /// Finds a string by its one-based index in a sequence of NUL-terminated byte strings.
    /// </summary>
    /// <param name="begin">The start of the byte range.</param>
    /// <param name="end">One past the last byte of the same range.</param>
    /// <param name="index">The one-based string index.</param>
    /// <returns>The start of the selected string, or null for a null range pointer, index zero, a missing entry or an unterminated entry.</returns>
    inline const char* FindString(const uint8_t* begin, const uint8_t* end, size_t index)
    {
        if (begin == nullptr || end == nullptr)
        {
            return nullptr;
        }

        // Scan each entry's terminator and count completed strings.
        while (begin < end && index != 0)
        {
            auto terminator = begin;

            // Find the current string's NUL byte within the remaining range.
            while (terminator < end && *terminator != 0)
            {
                ++terminator;
            }

            if (terminator == end)
            {
                return nullptr;
            }

            if (--index == 0)
            {
                return reinterpret_cast<const char*>(begin);
            }

            begin = terminator + 1;
        }

        return nullptr;
    }
}
