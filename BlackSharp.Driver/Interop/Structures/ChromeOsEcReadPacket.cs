// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Exchanges a fixed ChromeOS EC sensor memory map or temperature-sensor name with HAWK.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct ChromeOsEcReadPacket
    {
        #region Fields

        /// <summary>
        /// Contains the native packet size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Contains the embedded-controller access ABI version.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Selects the read-only operation.
        /// </summary>
        public uint Operation;

        /// <summary>
        /// Selects a temperature sensor for name lookup.
        /// </summary>
        public uint SensorIndex;

        /// <summary>
        /// Receives 32 bytes of sensor data or ASCII text.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = ChromeOsEcConstants.SensorMemoryMapLength)]
        public byte[] Data;

        #endregion

        #region Public

        /// <summary>
        /// Creates a request for the temperature and fan memory map.
        /// </summary>
        /// <returns>A read-only request packet.</returns>
        public static ChromeOsEcReadPacket CreateSensorMemoryMap()
        {
            return Create(0, 0);
        }

        /// <summary>
        /// Creates a request for one firmware-provided temperature-sensor name.
        /// </summary>
        /// <param name="sensorIndex">The temperature-sensor index from 0 through 23.</param>
        /// <returns>A read-only request packet.</returns>
        public static ChromeOsEcReadPacket CreateTemperatureSensorName(uint sensorIndex)
        {
            if (sensorIndex >= ChromeOsEcConstants.TemperatureSensorCount)
            {
                throw new ArgumentOutOfRangeException(nameof(sensorIndex));
            }

            return Create(1, sensorIndex);
        }

        #endregion

        #region Private

        /// <summary>
        /// Initializes the shared native packet layout.
        /// </summary>
        /// <param name="operation">The read-only operation number.</param>
        /// <param name="sensorIndex">The temperature-sensor index.</param>
        /// <returns>A packet with an initialized output buffer.</returns>
        private static ChromeOsEcReadPacket Create(uint operation, uint sensorIndex)
        {
            return new ChromeOsEcReadPacket
            {
                Size        = (uint)Marshal.SizeOf<ChromeOsEcReadPacket>(),
                Version     = InteropConstants.EMBEDDED_CONTROLLER_ACCESS_VERSION,
                Operation   = operation,
                SensorIndex = sensorIndex,
                Data        = new byte[ChromeOsEcConstants.SensorMemoryMapLength],
            };
        }

        #endregion
    }
}
