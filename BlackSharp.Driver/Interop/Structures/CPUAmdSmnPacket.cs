// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD smn packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdSmnPacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Carries the host bridge index value exchanged with the native API.
        /// </summary>
        public uint HostBridgeIndex;

        /// <summary>
        /// Identifies the hardware register used for register.
        /// </summary>
        public uint Register;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public uint Value;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public uint Reserved;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD smn packet component.
        /// </summary>
        /// <param name="hostBridgeIndex">The host bridge index used by the operation.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">The value to use for create.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdSmnPacket Create(uint hostBridgeIndex, uint register, uint value = 0)
        {
            return new CPUAmdSmnPacket
            {
                Size            = (uint)Marshal.SizeOf<CPUAmdSmnPacket>(),
                Version         = InteropConstants.CPU_ACCESS_VERSION,
                HostBridgeIndex = hostBridgeIndex,
                Register        = register,
                Value           = value,
            };
        }

        #endregion
    }
}
