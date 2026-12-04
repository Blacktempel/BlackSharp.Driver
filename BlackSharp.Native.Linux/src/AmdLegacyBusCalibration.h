// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <cstdint>

#include "../../Shared/CPU/AmdLegacyHardware.h"
#include "../../Shared/CPU/CpuIoctlPackets.h"

/// <summary>
/// Defines the Linux perf response and sample validation for legacy AMD clock calibration.
/// </summary>
namespace AmdLegacyBusCalibration
{
    /// <summary>
    /// Mirrors the response of a perf counter with enabled and running time requested.
    /// </summary>
    struct PerfRead
    {
        /// <summary>
        /// Contains the unscaled count of processor cycles.
        /// </summary>
        std::uint64_t Cycles;

        /// <summary>
        /// Contains the time the event was enabled in nanoseconds.
        /// </summary>
        std::uint64_t TimeEnabled;

        /// <summary>
        /// Contains the time the PMU ran the event in nanoseconds.
        /// </summary>
        std::uint64_t TimeRunning;
    };

    static_assert(sizeof(PerfRead) == 24, "Unexpected AMD calibration perf read layout.");

    /// <summary>
    /// Checks APERF progress, CPU time and the sampled AMD frequency fields.
    /// </summary>
    /// <param name="packet">Contains the APERF and COFVID values sampled at both endpoints.</param>
    /// <param name="duration">The requested active measurement in nanoseconds.</param>
    /// <param name="elapsed">The observed measurement in nanoseconds.</param>
    /// <param name="threadTime">The calling thread's CPU time consumed during the measurement.</param>
    /// <returns>True when APERF advanced during an active interval with stable frequency fields.</returns>
    constexpr bool IsValidAperfSample(
        const CpuClockMeasurementPacket& packet,
        std::uint64_t duration,
        std::uint64_t elapsed,
        std::uint64_t threadTime)
    {
        return elapsed >= duration
            && elapsed <= duration * 2
            && threadTime >= elapsed - elapsed / 20
            && packet.CounterEnd > packet.CounterStart
            && ((packet.ReferenceStart ^ packet.ReferenceEnd) & AmdLegacyHardware::AmdLegacyCofVidFrequencyMask) == 0;
    }

    /// <summary>
    /// Checks the active calibration interval, PMU coverage and the sampled AMD frequency fields.
    /// </summary>
    /// <param name="packet">Contains the COFVID values sampled at both endpoints.</param>
    /// <param name="reading">Contains the cycle count and perf timing data.</param>
    /// <param name="duration">The requested active measurement in nanoseconds.</param>
    /// <param name="elapsed">The observed active measurement in nanoseconds.</param>
    /// <returns>True when the frequency fields are unchanged and timing permits a usable cycle rate.</returns>
    constexpr bool IsValidSample(
        const CpuClockMeasurementPacket& packet,
        const PerfRead& reading,
        std::uint64_t duration,
        std::uint64_t elapsed)
    {
        // Allow at most one percent PMU downtime and five percent off-CPU time within the window.
        return elapsed >= duration
            && elapsed <= duration * 2
            && reading.Cycles != 0
            && reading.TimeRunning <= reading.TimeEnabled
            && reading.TimeRunning >= reading.TimeEnabled - reading.TimeEnabled / 100
            && reading.TimeRunning >= elapsed - elapsed / 20
            && ((packet.ReferenceStart ^ packet.ReferenceEnd) & AmdLegacyHardware::AmdLegacyCofVidFrequencyMask) == 0;
    }
}
