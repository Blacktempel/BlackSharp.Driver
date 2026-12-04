// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU Intel BIOS mailbox packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUIntelBiosMailboxPacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint                      Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint                      Version;

        /// <summary>
        /// Carries the target value exchanged with the native API.
        /// </summary>
        public CPULogicalProcessorTarget Target;

        /// <summary>
        /// Carries the mailbox value exchanged with the native API.
        /// </summary>
        public ushort                    Mailbox;

        /// <summary>
        /// Carries the command value exchanged with the native API.
        /// </summary>
        public ushort                    Command;

        /// <summary>
        /// Carries the data value exchanged with the native API.
        /// </summary>
        public uint                      Data;

        /// <summary>
        /// Defines the maximum duration allowed for timeout microseconds.
        /// </summary>
        public uint                      TimeoutMicroseconds;

        /// <summary>
        /// Carries the status value exchanged with the native API.
        /// </summary>
        public uint                      Status;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU Intel BIOS mailbox packet component.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="mailbox">The mailbox used by the operation.</param>
        /// <param name="command">The command used by the operation.</param>
        /// <param name="data">The raw data to process.</param>
        /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUIntelBiosMailboxPacket Create(CPULogicalProcessorTarget target, ushort mailbox, ushort command, uint data, uint timeoutMicroseconds)
        {
            return new CPUIntelBiosMailboxPacket
            {
                Size                = (uint)Marshal.SizeOf<CPUIntelBiosMailboxPacket>(),
                Version             = InteropConstants.CPU_ACCESS_VERSION,
                Target              = target,
                Mailbox             = mailbox,
                Command             = command,
                Data                = data,
                TimeoutMicroseconds = timeoutMicroseconds,
            };
        }

        #endregion
    }
}
