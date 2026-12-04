// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <stdint.h>
#include "SmbiosReader.h"
#include "../../Shared/include/blacksharp_ec_command_policy.h"

namespace EcCommandFirmware
{
    /// <summary>
    /// Matches the manufacturer and product strings from the first SMBIOS baseboard record.
    /// </summary>
    /// <param name="data">The firmware-provided SMBIOS structure stream, or null.</param>
    /// <param name="length">The number of available bytes in the stream.</param>
    /// <returns>The matching fan profile, or the unsupported profile if no valid matching record is found.</returns>
    inline blacksharp_ec_fan_profile ResolveFanProfile(const uint8_t* data, uint32_t length)
    {
        constexpr uint8_t BaseboardType  = 2;
        constexpr uint8_t EndOfTableType = 127;
        constexpr uint8_t Manufacturer   = 4;
        constexpr uint8_t Product        = 5;

        uint32_t offset = 0;

        // Read each complete SMBIOS record until the first baseboard or end-of-table record is found.
        while (offset < length)
        {
            SmbiosRecord record = {};

            if (!SmbiosReader::TryReadNext(data, length, offset, record)
             || record.Data == nullptr
             || record.Data[0] == EndOfTableType)
            {
                break;
            }

            if (record.Data[0] == BaseboardType)
            {
                return BlackSharpEcResolveFanProfile(
                    SmbiosReader::ReadString(record, Manufacturer),
                    SmbiosReader::ReadString(record, Product));
            }
        }

        return BLACKSHARP_EC_FAN_UNSUPPORTED;
    }
}
