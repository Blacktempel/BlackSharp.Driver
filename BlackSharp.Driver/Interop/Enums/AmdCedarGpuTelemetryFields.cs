// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Identifies valid readings in an AMD Cedar GPU telemetry packet.
    /// </summary>
    [Flags]
    internal enum AmdCedarGpuTelemetryFields : uint
    {
        /// <summary>
        /// Indicates that the packet has no valid readings.
        /// </summary>
        None = 0,

        /// <summary>
        /// Indicates a valid display-I/O sensor reading.
        /// </summary>
        DispIOTemperature = 1u << 0,

        /// <summary>
        /// Indicates a valid thermal-diode reading.
        /// </summary>
        ThermalDiodeTemperature = 1u << 1,

        /// <summary>
        /// Indicates a valid engine clock frequency.
        /// </summary>
        EngineClock = 1u << 2,

        /// <summary>
        /// Indicates a valid memory clock frequency.
        /// </summary>
        MemoryClock = 1u << 3,

        /// <summary>
        /// Indicates a valid fan PWM duty percentage.
        /// </summary>
        FanPWM = 1u << 4,
    }
}
