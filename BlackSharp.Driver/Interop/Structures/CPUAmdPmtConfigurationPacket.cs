// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD PMT configuration packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdPmtConfigurationPacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint   Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint   Version;

        /// <summary>
        /// Carries the host bridge index value exchanged with the native API.
        /// </summary>
        public uint   HostBridgeIndex;

        /// <summary>
        /// Carries the vendor ID value exchanged with the native API.
        /// </summary>
        public ushort VendorID;

        /// <summary>
        /// Carries the device ID value exchanged with the native API.
        /// </summary>
        public ushort DeviceID;

        /// <summary>
        /// Carries the bus value exchanged with the native API.
        /// </summary>
        public byte   Bus;

        /// <summary>
        /// Carries the device value exchanged with the native API.
        /// </summary>
        public byte   Device;

        /// <summary>
        /// Carries the function value exchanged with the native API.
        /// </summary>
        public byte   Function;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public byte   Reserved;

        /// <summary>
        /// Identifies the hardware register used for message register.
        /// </summary>
        public uint   MessageRegister;

        /// <summary>
        /// Identifies the hardware register used for response register.
        /// </summary>
        public uint   ResponseRegister;

        /// <summary>
        /// Stores the known argument registers entries used by this component.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 6)]
        public uint[] ArgumentRegisters;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD PMT configuration packet component.
        /// </summary>
        /// <param name="hostBridgeIndex">The host bridge index used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdPmtConfigurationPacket Create(uint hostBridgeIndex)
        {
            return new CPUAmdPmtConfigurationPacket
            {
                Size              = (uint)Marshal.SizeOf<CPUAmdPmtConfigurationPacket>(),
                Version           = InteropConstants.CPU_ACCESS_VERSION,
                HostBridgeIndex   = hostBridgeIndex,
                ArgumentRegisters = new uint[6],
            };
        }

        #endregion
    }
}
