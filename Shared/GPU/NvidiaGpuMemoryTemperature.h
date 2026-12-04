// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Shares the verified NVIDIA memory-temperature register layout and decoder across native backends.
/// </summary>
namespace NvidiaGpuMemoryTemperature
{
    /// <summary>
    /// Locates the memory-temperature window within the adapter's first PCI memory resource.
    /// </summary>
    constexpr uint32_t MmioBase = 0x900000;

    /// <summary>
    /// Defines the 384-KiB mapping containing topology and all supported sensor groups.
    /// </summary>
    constexpr uint32_t MmioSize = 0x60000;

    /// <summary>
    /// Limits the number of physical register groups in the mapped window.
    /// </summary>
    constexpr uint32_t GroupCount = 24;

    /// <summary>
    /// Defines the fixed number of logical temperature slots returned to managed callers.
    /// </summary>
    constexpr uint32_t SensorCount = 48;

    /// <summary>
    /// Marks a logical sensor for which no trustworthy physical input is available.
    /// </summary>
    constexpr int32_t UnavailableTemperature = (-2147483647 - 1);

    /// <summary>
    /// Locates the topology word relative to the beginning of the mapped window.
    /// </summary>
    constexpr uint32_t TopologyOffset = 0x200;

    /// <summary>
    /// Defines the byte distance between neighboring memory groups.
    /// </summary>
    constexpr uint32_t GroupStride = 0x4000;

    /// <summary>
    /// Locates each group's physical-input availability mask.
    /// </summary>
    constexpr uint32_t MaskOffset = 0x24D0;

    /// <summary>
    /// Locates the eight possible physical temperature inputs within a group.
    /// </summary>
    constexpr uint32_t SensorOffsets[] =
    {
        0x24C0,
        0x24C4,
        0x24C8,
        0x24CC,
        0x1348,
        0x134C,
        0x1350,
        0x1354,
    };

    static_assert((GroupCount - 1) * GroupStride + MaskOffset + sizeof(uint32_t) <= MmioSize,
        "The NVIDIA memory-temperature window must contain every supported register group.");

    /// <summary>
    /// Accepts only chip families for which the memory-temperature register layout is known.
    /// </summary>
    /// <param name="chip">The chip identifier decoded from the PMC boot register.</param>
    /// <returns>Whether the chip uses this register layout.</returns>
    inline bool IsSupportedChip(uint32_t chip)
    {
        return (chip >= 0x170 && chip <= 0x17F)
            || (chip >= 0x190 && chip <= 0x19F)
            || (chip >= 0x1B0 && chip <= 0x1BF);
    }

    /// <summary>
    /// Rejects the values returned by NVIDIA for unavailable MMIO registers.
    /// </summary>
    /// <param name="value">The raw register value.</param>
    /// <returns>Whether the register contains usable data.</returns>
    inline bool IsValidRegister(uint32_t value)
    {
        return value != 0xFFFFFFFFu && (value & 0xFFFF0000u) != 0xBADF0000u;
    }

    /// <summary>
    /// Decodes logical memory temperatures while reading only inputs advertised as present by hardware.
    /// </summary>
    /// <typeparam name="TReadRegister">The platform operation that reads a 32-bit register at a window-relative offset.</typeparam>
    /// <param name="readRegister">Reads from the validated memory-temperature mapping.</param>
    /// <param name="topology">Receives the topology used to identify the physical location of each logical sensor.</param>
    /// <param name="temperatures">Receives exactly <see cref="SensorCount"/> temperatures or unavailable sentinels.</param>
    /// <returns>Whether the topology register was valid.</returns>
    template <typename TReadRegister>
    bool TryRead(const TReadRegister& readRegister, uint32_t& topology, int32_t* temperatures)
    {
        topology = 0;

        if (temperatures == nullptr)
        {
            return false;
        }

        for (uint32_t index = 0; index < SensorCount; ++index)
        {
            temperatures[index] = UnavailableTemperature;
        }

        const auto rawTopology = readRegister(TopologyOffset);

        if (!IsValidRegister(rawTopology))
        {
            return false;
        }

        topology = rawTopology;

        for (uint32_t index = 0; index < SensorCount; ++index)
        {
            // Expanded boards expose front and back inputs for each of two chips per group.
            const auto expanded = (topology & 0x00400000u) != 0;

            const auto group      = expanded ? index >> 2 : index >> 1;
            const auto chip       = expanded ? (index >> 1) & 1u : index & 1u;
            const auto firstInput = expanded ? index & 1u : 0u;

            if (group >= GroupCount)
            {
                continue;
            }

            const auto groupOffset = group * GroupStride;
            const auto maskRaw = readRegister(groupOffset + MaskOffset);

            if (!IsValidRegister(maskRaw))
            {
                continue;
            }

            const auto availabilityMask = static_cast<uint8_t>(maskRaw >> 24);

            // Some logical sensors have two physical inputs. Keep the hotter trustworthy reading.
            for (uint32_t inputOffset = 0; inputOffset <= 2; inputOffset += 2)
            {
                const auto sensorIndex = chip + 2 * (firstInput + inputOffset);

                if ((availabilityMask & (1u << sensorIndex)) == 0)
                {
                    continue;
                }

                const auto raw = readRegister(groupOffset + SensorOffsets[sensorIndex]);

                if (!IsValidRegister(raw))
                {
                    continue;
                }

                const auto temperature = (static_cast<int32_t>((raw >> 16) & 0xFFu) - 20) * 2;

                if (temperature > temperatures[index])
                {
                    temperatures[index] = temperature;
                }
            }
        }

        return true;
    }
}
