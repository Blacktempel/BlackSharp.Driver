// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Carries an Intel PCH temperature register value and its access route from the Windows driver.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUIntelPchTemperaturePacket
    {
        #region Fields

        /// <summary>
        /// Contains the native packet size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Contains the CPU access contract version.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Receives the raw temperature register.
        /// </summary>
        public uint Raw;

        /// <summary>
        /// Receives the recognized Intel PCI device identifier.
        /// </summary>
        public ushort DeviceID;

        /// <summary>
        /// Receives 1 for a thermal PCI BAR or 2 for the fixed PWRM window.
        /// </summary>
        public byte Route;

        /// <summary>
        /// Reserves a byte for future contract versions.
        /// </summary>
        public byte Reserved;

        #endregion

        #region Public

        /// <summary>
        /// Creates a zero-initialized request for the native driver.
        /// </summary>
        /// <returns>The initialized packet.</returns>
        public static CPUIntelPchTemperaturePacket Create()
        {
            return new CPUIntelPchTemperaturePacket
            {
                Size    = (uint)Marshal.SizeOf<CPUIntelPchTemperaturePacket>(),
                Version = InteropConstants.CPU_ACCESS_VERSION,
            };
        }

        #endregion
    }
}
