// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents driver hardware access packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct DriverHardwareAccessPacket
    {
        #region Fields

        /// <summary>
        /// Carries the current version value exchanged with the native API.
        /// </summary>
        public const uint CurrentVersion = 1;

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Carries the space value exchanged with the native API.
        /// </summary>
        public DriverHardwareAccessSpace     Space;

        /// <summary>
        /// Carries the operation value exchanged with the native API.
        /// </summary>
        public DriverHardwareAccessOperation Operation;

        /// <summary>
        /// Defines the expected size of length.
        /// </summary>
        public byte                          Length;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public uint                          Reserved;

        /// <summary>
        /// Carries the address value exchanged with the native API.
        /// </summary>
        public ulong Address;

        /// <summary>
        /// Defines the byte offset used to locate offset in the native payload.
        /// </summary>
        public uint  Offset;

        /// <summary>
        /// Carries the reserved 2 value exchanged with the native API.
        /// </summary>
        public uint  Reserved2;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public ulong Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the driver hardware access packet component.
        /// </summary>
        /// <param name="space">The space used by the operation.</param>
        /// <param name="operation">The operation used by the operation.</param>
        /// <param name="address">The address used by the operation.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <param name="value">The value to use for create.</param>
        /// <param name="reserved2">The reserved 2 used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static DriverHardwareAccessPacket Create(
            DriverHardwareAccessSpace space,
            DriverHardwareAccessOperation operation,
            ulong address,
            uint offset,
            byte length,
            ulong value = 0,
            uint reserved2 = 0)
        {
            return new DriverHardwareAccessPacket
            {
                Size      = (uint)Marshal.SizeOf<DriverHardwareAccessPacket>(),
                Version   = CurrentVersion,
                Space     = space,
                Operation = operation,
                Length    = length,
                Address   = address,
                Offset    = offset,
                Reserved2 = reserved2,
                Value     = value,
            };
        }

        #endregion
    }
}
