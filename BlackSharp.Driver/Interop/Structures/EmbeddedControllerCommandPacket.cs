// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents embedded controller command packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct EmbeddedControllerCommandPacket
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
        /// Carries the generation-bound chip handle returned by the native driver.
        /// </summary>
        public uint ChipIndex;

        /// <summary>
        /// Carries the operation value exchanged with the native API.
        /// </summary>
        public EmbeddedControllerCommandOperation Operation;

        /// <summary>
        /// Carries the command value exchanged with the native API.
        /// </summary>
        public byte                               Command;

        /// <summary>
        /// Carries the index value exchanged with the native API.
        /// </summary>
        public byte                               Index;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public byte                               Value;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public uint                               Reserved;

        #endregion

        #region Public

        /// <summary>
        /// Creates read.
        /// </summary>
        /// <param name="chipIndex">The chip index used by the operation.</param>
        /// <param name="command">The command used by the operation.</param>
        /// <param name="index">The zero-based index of the target entry.</param>
        /// <returns>A new read instance.</returns>
        public static EmbeddedControllerCommandPacket CreateRead(uint chipIndex, byte command, byte index)
        {
            return new EmbeddedControllerCommandPacket
            {
                Size      = (uint)Marshal.SizeOf<EmbeddedControllerCommandPacket>(),
                Version   = InteropConstants.EMBEDDED_CONTROLLER_ACCESS_VERSION,
                ChipIndex = chipIndex,
                Operation = EmbeddedControllerCommandOperation.Read,
                Command   = command,
                Index     = index,
            };
        }

        /// <summary>
        /// Creates write.
        /// </summary>
        /// <param name="chipIndex">The chip index used by the operation.</param>
        /// <param name="command">The command used by the operation.</param>
        /// <param name="value">The value to use for create write.</param>
        /// <returns>A new write instance.</returns>
        public static EmbeddedControllerCommandPacket CreateWrite(uint chipIndex, byte command, byte value)
        {
            return new EmbeddedControllerCommandPacket
            {
                Size      = (uint)Marshal.SizeOf<EmbeddedControllerCommandPacket>(),
                Version   = InteropConstants.EMBEDDED_CONTROLLER_ACCESS_VERSION,
                ChipIndex = chipIndex,
                Operation = EmbeddedControllerCommandOperation.Write,
                Command   = command,
                Value     = value,
            };
        }

        #endregion
    }
}
