// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <stdint.h>
#include "SmbiosReader.h"
#include "../../Shared/include/lenovo_legion_ec_identity.h"

namespace LenovoLegionFirmware
{
    /// <summary>
    /// Reads SMBIOS BIOS and system identities. Also checks the shared Legion model allowlist.
    /// </summary>
    /// <param name="data">The SMBIOS structure stream, or null.</param>
    /// <param name="length">The number of available bytes.</param>
    /// <returns>Whether a complete system identity matches the supported GKCN profile.</returns>
    inline bool IsSupported(const uint8_t* data, uint32_t length)
    {
        constexpr uint8_t BiosType       = 0;
        constexpr uint8_t SystemType     = 1;
        constexpr uint8_t EndOfTableType = 127;
        constexpr uint8_t Manufacturer   = 4;
        constexpr uint8_t Product        = 5;
        constexpr uint8_t SystemVersion  = 6;
        constexpr uint8_t BiosVersion    = 5;

        const char* vendor        = nullptr;
        const char* product       = nullptr;
        const char* systemVersion = nullptr;
        const char* bios          = nullptr;

        uint32_t position = 0;

        // Parse complete SMBIOS records, collect their validated BIOS and system identity strings.
        while (position < length)
        {
            SmbiosRecord record = {};

            if (!SmbiosReader::TryReadNext(data, length, position, record) || record.Data == nullptr)
            {
                return false;
            }

            if (record.Data[0] == BiosType && bios == nullptr)
            {
                bios = SmbiosReader::ReadString(record, BiosVersion);
            }

            if (record.Data[0] == SystemType && vendor == nullptr)
            {
                vendor        = SmbiosReader::ReadString(record, Manufacturer);
                product       = SmbiosReader::ReadString(record, Product);
                systemVersion = SmbiosReader::ReadString(record, SystemVersion);
            }

            if (record.Data[0] == EndOfTableType)
            {
                break;
            }
        }

        return LegionEcIsSupported(vendor, product, systemVersion, bios);
    }
}
