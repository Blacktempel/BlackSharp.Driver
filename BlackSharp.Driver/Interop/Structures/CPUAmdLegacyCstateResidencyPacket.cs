// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD legacy cstate residency packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdLegacyCstateResidencyPacket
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
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public uint Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD legacy cstate residency packet component.
        /// </summary>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdLegacyCstateResidencyPacket Create()
        {
            return new CPUAmdLegacyCstateResidencyPacket
            {
                Size    = (uint)Marshal.SizeOf<CPUAmdLegacyCstateResidencyPacket>(),
                Version = InteropConstants.CPU_ACCESS_VERSION,
            };
        }

        #endregion
    }
}
