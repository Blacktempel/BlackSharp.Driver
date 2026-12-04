// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "SmbiosRecord.h"
#include "../../Shared/Core/StringUtilities.h"

namespace SmbiosReader
{
    /// <summary>
    /// Reads a complete formatted record and string set, then advances the stream position.
    /// </summary>
    /// <param name="data">The SMBIOS structure stream, or null.</param>
    /// <param name="length">The number of available stream bytes.</param>
    /// <param name="position">The record offset, advanced past its double-NUL terminator on success.</param>
    /// <param name="record">Receives the validated record view, or an empty view on failure.</param>
    /// <returns>Whether a complete record was present at the supplied position.</returns>
    inline bool TryReadNext(
        const uint8_t* data,
        uint32_t length,
        uint32_t& position,
        SmbiosRecord& record)
    {
        constexpr uint8_t HeaderSize = 4;

        record = {};

        if (data == nullptr || position > length || length - position < HeaderSize)
        {
            return false;
        }

        const auto* header = data + position;
        const auto size    = header[1];

        if (size < HeaderSize || size > length - position)
        {
            return false;
        }

        const auto strings = position + size;
        auto end           = strings;

        // Find the record's double-NUL string terminator while at least two stream bytes remain.
        while (length - end >= 2 && (data[end] != 0 || data[end + 1] != 0))
        {
            ++end;
        }

        if (length - end < 2)
        {
            return false;
        }

        record.Data       = header;
        record.Size       = size;
        record.Strings    = data + strings;
        record.StringsEnd = data + end + 1;
        position          = end + 2;

        return true;
    }

    /// <summary>
    /// Reads a firmware string selected by one formatted record field.
    /// </summary>
    /// <param name="record">The validated SMBIOS record view.</param>
    /// <param name="fieldOffset">The formatted field containing a one-based string index.</param>
    /// <returns>The selected string, or null for a missing field or string.</returns>
    inline const char* ReadString(const SmbiosRecord& record, uint8_t fieldOffset)
    {
        return record.Data != nullptr && fieldOffset < record.Size
             ? StringUtilities::FindString(record.Strings, record.StringsEnd, record.Data[fieldOffset])
             : nullptr;
    }
}
