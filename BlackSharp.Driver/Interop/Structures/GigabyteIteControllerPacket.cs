// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents a dedicated GIGABYTE ITE controller request exchanged with HAWK.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct GigabyteIteControllerPacket
    {
        #region Fields

        /// <summary>
        /// Stores the size of this structure.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Carries the requested controller operation.
        /// </summary>
        public GigabyteIteControllerOperation Operation;

        /// <summary>
        /// Supplies or receives the current controller enable state.
        /// </summary>
        public byte                           Enabled;

        /// <summary>
        /// Receives the enable state captured when the session was acquired.
        /// </summary>
        public byte                           OriginalEnabled;

        /// <summary>
        /// Receives whether the device handle owns an active controller session.
        /// </summary>
        public byte                           SessionActive;

        /// <summary>
        /// Must be zero.
        /// </summary>
        public uint                           Reserved;

        #endregion

        #region Public

        /// <summary>
        /// Creates a GIGABYTE ITE controller request.
        /// </summary>
        /// <param name="operation">The requested operation.</param>
        /// <param name="enabled">The desired enable state for a set operation.</param>
        /// <returns>A new request packet.</returns>
        public static GigabyteIteControllerPacket Create(
            GigabyteIteControllerOperation operation,
            bool enabled = false)
        {
            return new GigabyteIteControllerPacket
            {
                Size      = (uint)Marshal.SizeOf<GigabyteIteControllerPacket>(),
                Version   = InteropConstants.EMBEDDED_CONTROLLER_ACCESS_VERSION,
                Operation = operation,
                Enabled   = enabled ? (byte)1 : (byte)0,
            };
        }

        #endregion
    }
}
