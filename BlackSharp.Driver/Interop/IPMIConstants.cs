// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop
{
    /// <summary>
    /// Defines the standard IPMI commands supported by the read-only monitoring transport.
    /// </summary>
    public static class IPMIConstants
    {
        #region Fields

        /// <summary>
        /// Identifies the monitoring packet ABI.
        /// </summary>
        public const uint PacketVersion = 1;

        /// <summary>
        /// Limits request parameters and individual SDR fragments.
        /// </summary>
        public const int MaximumRequestLength = 32;

        /// <summary>
        /// Limits one complete standard SDR read when reservations are unavailable.
        /// </summary>
        public const int MaximumSDRReadLength = 64;

        /// <summary>
        /// Limits the BMC response payload stored in a monitoring packet.
        /// </summary>
        public const int MaximumResponseLength = 256;

        /// <summary>
        /// Selects standard sensor and event commands.
        /// </summary>
        public const byte SensorNetFn = 0x04;

        /// <summary>
        /// Selects standard application commands.
        /// </summary>
        public const byte ApplicationNetFn = 0x06;

        /// <summary>
        /// Selects SDR repository commands.
        /// </summary>
        public const byte StorageNetFn = 0x0A;

        /// <summary>
        /// Reads the BMC identity.
        /// </summary>
        public const byte GetDeviceID = 0x01;

        /// <summary>
        /// Reads SDR repository metadata.
        /// </summary>
        public const byte GetRepositoryInfo = 0x20;

        /// <summary>
        /// Reserves partial SDR reads against concurrent repository changes.
        /// </summary>
        public const byte ReserveRepository = 0x22;

        /// <summary>
        /// Reads a fragment of one SDR record.
        /// </summary>
        public const byte GetSDR = 0x23;

        /// <summary>
        /// Reads a sensor value and availability flags.
        /// </summary>
        public const byte GetSensorReading = 0x2D;

        #endregion
    }
}
