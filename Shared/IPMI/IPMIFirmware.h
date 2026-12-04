// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Decodes KCS register locations described by SMBIOS Type 38.
/// </summary>
namespace IPMIFirmware
{
    /// <summary>
    /// Describes the two byte-wide KCS registers and their address space.
    /// </summary>
    struct Interface
    {
        /// <summary>
        /// Locates the data register.
        /// </summary>
        uint64_t Address;

        /// <summary>
        /// Gives the distance from data to command/status.
        /// </summary>
        uint32_t Spacing;

        /// <summary>
        /// Selects I/O-port register access.
        /// </summary>
        bool IoSpace;
    };

    /// <summary>
    /// Finds the indexed valid KCS descriptor in an SMBIOS structure stream.
    /// </summary>
    /// <param name="data">The SMBIOS structure stream.</param>
    /// <param name="length">The available stream length.</param>
    /// <param name="wantedIndex">The zero-based KCS interface index.</param>
    /// <param name="result">Receives the firmware-described register interface.</param>
    /// <returns>Whether the requested KCS interface was found.</returns>
    inline bool FindKcs(const uint8_t* data, uint32_t length, uint32_t wantedIndex, Interface& result)
    {
        uint32_t position = 0;
        uint32_t index = 0;

        // Walk complete SMBIOS records, counting only valid KCS descriptors toward the requested index.
        while (data != nullptr && position + 4 <= length)
        {
            const auto* record = data + position;
            const auto size = record[1];

            if (size < 4 || size > length - position)
            {
                return false;
            }

            if (record[0] == 38 && size >= 16 && record[4] == 1)
            {
                uint64_t address = 0;

                // Assemble the little-endian base address byte-by-byte from the firmware record.
                for (uint32_t byte = 0; byte < 8; ++byte)
                {
                    address |= static_cast<uint64_t>(record[8 + byte]) << (byte * 8);
                }

                const auto modifier = size > 16 ? record[16] : 0;
                const auto spacingCode = modifier >> 6;

                if (spacingCode != 3)
                {
                    const auto ioSpace = (address & 1) != 0;

                    // Address bit zero selects the address space; the modifier restores the actual low address bit.
                    address = (address & ~static_cast<uint64_t>(1)) | ((modifier >> 4) & 1);

                    const uint32_t spacing = spacingCode == 0 ? 1 : spacingCode == 1 ? 4 : 16;

                    if (address != 0 && address <= UINT64_MAX - spacing
                     && (!ioSpace || address + spacing <= UINT16_MAX))
                    {
                        if (index++ == wantedIndex)
                        {
                            result = { address, spacing, ioSpace };
                            return true;
                        }
                    }
                }
            }

            if (record[0] == 127)
            {
                return false;
            }

            position += size;

            // Skip the variable-length string set to its double-NUL terminator before the next record.
            while (position + 1 < length && (data[position] != 0 || data[position + 1] != 0))
            {
                ++position;
            }

            if (position + 1 >= length)
            {
                return false;
            }

            position += 2;
        }

        return false;
    }
}
