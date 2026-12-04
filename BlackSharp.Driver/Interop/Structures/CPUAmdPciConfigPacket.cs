// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD PCI config packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdPciConfigPacket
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
        /// Carries the width value exchanged with the native API.
        /// </summary>
        public byte   Width;

        /// <summary>
        /// Defines the byte offset used to locate offset in the native payload.
        /// </summary>
        public ushort Offset;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public ushort Reserved;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public uint   Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD PCI config packet component.
        /// </summary>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="width">The width used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdPciConfigPacket Create(byte bus, byte device, byte function, ushort offset, byte width)
        {
            return new CPUAmdPciConfigPacket
            {
                Size     = (uint)Marshal.SizeOf<CPUAmdPciConfigPacket>(),
                Version  = InteropConstants.CPU_ACCESS_VERSION,
                Bus      = bus,
                Device   = device,
                Function = function,
                Offset   = offset,
                Width    = width,
            };
        }

        #endregion
    }
}
