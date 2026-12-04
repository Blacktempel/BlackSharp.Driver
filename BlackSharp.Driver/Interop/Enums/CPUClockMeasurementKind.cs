// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported CPU clock measurement kind values.
    /// </summary>
    public enum CPUClockMeasurementKind : ushort
    {
        /// <summary>
        /// Identifies the timestamp counter CPU clock measurement kind option.
        /// </summary>
        TimestampCounter      = 0,

        /// <summary>
        /// Identifies the APERF MPERF CPU clock measurement kind option.
        /// </summary>
        AperfMperf            = 1,

        /// <summary>
        /// Identifies the Intel fixed counter CPU clock measurement kind option.
        /// </summary>
        IntelFixedCounter     = 2,

        /// <summary>
        /// Identifies the AMD performance counter CPU clock measurement kind option.
        /// </summary>
        AmdPerformanceCounter = 3,

        /// <summary>
        /// Samples the architectural Intel last-level cache miss event.
        /// </summary>
        IntelLastLevelCacheMisses = 4,

        /// <summary>
        /// Measures non-halted cycles and samples COFVID on a legacy AMD processor during an active interval.
        /// </summary>
        AmdLegacyBusCalibration   = 5,

        /// <summary>
        /// Samples non-halted core cycles between successive Windows driver requests on AMD Family 10h.
        /// </summary>
        /// <remarks>
        /// Use a duration of zero. The first response establishes a baseline and reports zero elapsed nanoseconds.
        /// </remarks>
        AmdFamily10EffectiveClock = 6,
    }
}
