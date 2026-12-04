// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU Intel dmr mailbox packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUIntelDmrMailboxPacket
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
        /// Carries the drhd index value exchanged with the native API.
        /// </summary>
        public uint   DrhdIndex;

        /// <summary>
        /// Carries the mailbox value exchanged with the native API.
        /// </summary>
        public ushort Mailbox;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public ushort Reserved;

        /// <summary>
        /// Carries the command value exchanged with the native API.
        /// </summary>
        public uint   Command;

        /// <summary>
        /// Carries the data value exchanged with the native API.
        /// </summary>
        public uint   Data;

        /// <summary>
        /// Defines the maximum duration allowed for timeout microseconds.
        /// </summary>
        public uint   TimeoutMicroseconds;

        /// <summary>
        /// Carries the status value exchanged with the native API.
        /// </summary>
        public uint   Status;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU Intel dmr mailbox packet component.
        /// </summary>
        /// <param name="drhdIndex">The drhd index used by the operation.</param>
        /// <param name="mailbox">The mailbox used by the operation.</param>
        /// <param name="command">The command used by the operation.</param>
        /// <param name="data">The raw data to process.</param>
        /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUIntelDmrMailboxPacket Create(uint drhdIndex, ushort mailbox, uint command, uint data, uint timeoutMicroseconds)
        {
            return new CPUIntelDmrMailboxPacket
            {
                Size                = (uint)Marshal.SizeOf<CPUIntelDmrMailboxPacket>(),
                Version             = InteropConstants.CPU_ACCESS_VERSION,
                DrhdIndex           = drhdIndex,
                Mailbox             = mailbox,
                Command             = command,
                Data                = data,
                TimeoutMicroseconds = timeoutMicroseconds,
            };
        }

        #endregion
    }
}
