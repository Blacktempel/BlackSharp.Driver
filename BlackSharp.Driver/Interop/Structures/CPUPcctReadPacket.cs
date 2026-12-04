// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU pcct read packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUPcctReadPacket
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
        /// Carries the subspace index value exchanged with the native API.
        /// </summary>
        public uint SubspaceIndex;

        /// <summary>
        /// Defines the byte offset used to locate region offset in the native payload.
        /// </summary>
        public uint RegionOffset;

        /// <summary>
        /// Defines the expected size of length.
        /// </summary>
        public uint Length;

        /// <summary>
        /// Carries the bytes returned value exchanged with the native API.
        /// </summary>
        public uint BytesReturned;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU pcct read packet component.
        /// </summary>
        /// <param name="subspaceIndex">The subspace index used by the operation.</param>
        /// <param name="regionOffset">The region offset used by the operation.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUPcctReadPacket Create(uint subspaceIndex, uint regionOffset, uint length)
        {
            return new CPUPcctReadPacket
            {
                Size          = (uint)Marshal.SizeOf<CPUPcctReadPacket>(),
                Version       = InteropConstants.CPU_ACCESS_VERSION,
                SubspaceIndex = subspaceIndex,
                RegionOffset  = regionOffset,
                Length        = length,
            };
        }

        #endregion
    }
}
