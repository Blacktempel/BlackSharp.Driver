// SPDX-License-Identifier: MPL-2.0

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "Shared/GPU/NvidiaGpuMemoryTemperature.h"

namespace
{
    /// <summary>
    /// Reports a failed decoder assertion through the test harness.
    /// </summary>
    /// <param name="condition">The result of the assertion.</param>
    /// <param name="message">Describes the failed behavior.</param>
    /// <returns>The result of the assertion.</returns>
    bool expect(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "%s\n", message);
        }

        return condition;
    }

    /// <summary>
    /// Checks Nvidia memory temperature decoding across legacy and split register layouts using simulated PCI reads.
    /// </summary>
    /// <returns>Whether all decoder checks passed.</returns>
    bool test_memory_temperatures()
    {
        using namespace NvidiaGpuMemoryTemperature;

        // Arrange
        std::vector<uint32_t> registers(MmioSize / sizeof(uint32_t));
        std::vector<uint32_t> reads;
        std::array<int32_t, SensorCount> temperatures;
        uint32_t topology = 0;

        const auto readRegister = [&registers, &reads](uint32_t offset)
        {
            reads.push_back(offset);

            // The vector's checked accessor rejects a register index outside the simulated PCI mapping.
            return registers.at(offset / sizeof(uint32_t));
        };

        // Arrange: populate legacy inputs with valid temperatures plus invalid-register sentinels.
        registers[MaskOffset / 4] = 0x33000000u;
        registers[SensorOffsets[0] / 4] = 50u << 16;
        registers[SensorOffsets[4] / 4] = 60u << 16;
        registers[SensorOffsets[1] / 4] = 0xBADF0000u;
        registers[SensorOffsets[5] / 4] = 0xFFFFFFFFu;

        const auto lastGroup = (GroupCount - 1) * GroupStride;
        registers[(lastGroup + MaskOffset) / 4] = 0x02000000u;
        registers[(lastGroup + SensorOffsets[1]) / 4] = 45u << 16;

        // Act and assert
        if (!expect(TryRead(readRegister, topology, temperatures.data()), "Legacy topology was rejected.")
         || !expect(topology == 0 && temperatures[0] == 80 && temperatures[1] == UnavailableTemperature,
                "Legacy temperature decoding or invalid-input handling failed.")
         || !expect(temperatures[SensorCount - 1] == 50, "The final legacy group was omitted.")
         || !expect(std::find(reads.begin(), reads.end(), SensorOffsets[2]) == reads.end(),
                "An input absent from the availability mask was read."))
        {
            return false;
        }

        // Arrange: populate separate front/back inputs, including the final logical slot.
        std::fill(registers.begin(), registers.end(), 0);
        reads.clear();
        registers[TopologyOffset / 4] = 0x00400000u;
        registers[MaskOffset / 4] = 0xFF000000u;

        // Set all eight sensor inputs for the first expanded group.
        for (uint32_t index = 0; index < 8; ++index)
        {
            registers[SensorOffsets[index] / 4] = (40u + index) << 16;
        }

        const auto lastExpandedGroup = ((SensorCount - 1) >> 2) * GroupStride;
        registers[(lastExpandedGroup + MaskOffset) / 4] = 0x80000000u;
        registers[(lastExpandedGroup + SensorOffsets[7]) / 4] = 65u << 16;

        // Act and assert
        if (!expect(TryRead(readRegister, topology, temperatures.data()), "Expanded topology was rejected.")
         || !expect(topology == 0x00400000u
                && temperatures[0] == 48 && temperatures[1] == 52
                && temperatures[2] == 50 && temperatures[3] == 54
                && temperatures[SensorCount - 1] == 90,
                "Expanded chip, side, or final-slot mapping failed."))
        {
            return false;
        }

        // Arrange: supply an unavailable mask for the first group.
        registers[MaskOffset / 4] = 0xBADF0000u;
        reads.clear();

        // Act and assert
        if (!expect(TryRead(readRegister, topology, temperatures.data())
                && temperatures[0] == UnavailableTemperature
                && std::find(reads.begin(), reads.end(), SensorOffsets[0]) == reads.end(),
                "An invalid availability mask was treated as sensor data."))
        {
            return false;
        }

        // Check each invalid topology for rejection before any sensor-register reads.
        for (const auto invalidTopology : { 0xFFFFFFFFu, 0xBADF0000u })
        {
            // Arrange
            registers[TopologyOffset / 4] = invalidTopology;
            reads.clear();

            // Act and assert
            if (!expect(!TryRead(readRegister, topology, temperatures.data()) && topology == 0 && reads.size() == 1,
                    "Invalid topology permitted sensor-register reads.")
             || !expect(std::all_of(temperatures.begin(), temperatures.end(), [](int32_t value)
                    {
                        return value == UnavailableTemperature;
                    }), "Invalid topology retained values from an earlier snapshot."))
            {
                return false;
            }
        }

        // Act and assert
        return expect(IsSupportedChip(0x170) && IsSupportedChip(0x19F) && IsSupportedChip(0x1B2)
                && !IsSupportedChip(0x16F) && !IsSupportedChip(0x180) && !IsSupportedChip(0x1C0),
            "The memory-temperature chip allowlist changed.");
    }
}

/// <summary>
/// Runs the shared native temperature-decoder regression checks.
/// </summary>
/// <returns>Zero when every check passed.</returns>
int main()
{
    // Act and assert
    return test_memory_temperatures() ? 0 : 1;
}
