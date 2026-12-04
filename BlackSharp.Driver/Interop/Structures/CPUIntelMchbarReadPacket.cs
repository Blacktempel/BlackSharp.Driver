// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU Intel MCHBAR read packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUIntelMchbarReadPacket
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
        /// Carries the segment value exchanged with the native API.
        /// </summary>
        public ushort Segment;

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
        /// Identifies the hardware register used for BAR register.
        /// </summary>
        public byte   BarRegister;

        /// <summary>
        /// Carries the width value exchanged with the native API.
        /// </summary>
        public byte   Width;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public ushort Reserved;

        /// <summary>
        /// Defines the byte offset used to locate register offset in the native payload.
        /// </summary>
        public uint   RegisterOffset;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public ulong  Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU Intel MCHBAR read packet component.
        /// </summary>
        /// <param name="segment">The segment used by the operation.</param>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <param name="barRegister">The BAR register used by the operation.</param>
        /// <param name="width">The width used by the operation.</param>
        /// <param name="registerOffset">The register offset used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUIntelMchbarReadPacket Create(
            ushort segment,
            byte bus,
            byte device,
            byte function,
            byte barRegister,
            byte width,
            uint registerOffset)
        {
            return new CPUIntelMchbarReadPacket
            {
                Size           = (uint)Marshal.SizeOf<CPUIntelMchbarReadPacket>(),
                Version        = InteropConstants.CPU_ACCESS_VERSION,
                Segment        = segment,
                Bus            = bus,
                Device         = device,
                Function       = function,
                BarRegister    = barRegister,
                Width          = width,
                RegisterOffset = registerOffset,
            };
        }

        #endregion
    }
}
