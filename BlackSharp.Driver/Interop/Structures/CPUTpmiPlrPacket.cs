// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU tpmi plr packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUTpmiPlrPacket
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
        /// Carries the plr index value exchanged with the native API.
        /// </summary>
        public byte   PlrIndex;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public ushort Reserved;

        /// <summary>
        /// Defines the maximum duration allowed for timeout microseconds.
        /// </summary>
        public uint   TimeoutMicroseconds;

        /// <summary>
        /// Carries the value 0 value exchanged with the native API.
        /// </summary>
        public ulong  Value0;

        /// <summary>
        /// Carries the value 1 value exchanged with the native API.
        /// </summary>
        public ulong  Value1;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU tpmi plr packet component.
        /// </summary>
        /// <param name="segment">The segment used by the operation.</param>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <param name="plrIndex">The plr index used by the operation.</param>
        /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUTpmiPlrPacket Create(ushort segment, byte bus, byte device, byte function, byte plrIndex, uint timeoutMicroseconds)
        {
            return new CPUTpmiPlrPacket
            {
                Size                = (uint)Marshal.SizeOf<CPUTpmiPlrPacket>(),
                Version             = InteropConstants.CPU_ACCESS_VERSION,
                Segment             = segment,
                Bus                 = bus,
                Device              = device,
                Function            = function,
                PlrIndex            = plrIndex,
                TimeoutMicroseconds = timeoutMicroseconds,
            };
        }

        #endregion
    }
}
