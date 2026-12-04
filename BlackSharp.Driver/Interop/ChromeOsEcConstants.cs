// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop
{
    /// <summary>
    /// Defines the fixed sensor limits of the ChromeOS embedded-controller protocol.
    /// </summary>
    public static class ChromeOsEcConstants
    {
        #region Fields

        /// <summary>
        /// Defines the number of temperature slots in the EC memory map.
        /// </summary>
        public const int TemperatureSensorCount = 24;

        /// <summary>
        /// Defines the number of bytes containing temperature and fan readings.
        /// </summary>
        public const int SensorMemoryMapLength = 32;

        /// <summary>
        /// Defines the number of bytes reserved for a firmware temperature-sensor name.
        /// </summary>
        public const int TemperatureSensorNameLength = 32;

        #endregion
    }
}
