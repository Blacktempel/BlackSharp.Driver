// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU Intel MCHBAR mailbox packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUIntelMchbarMailboxPacket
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
        /// Carries the mailbox value exchanged with the native API.
        /// </summary>
        public ushort Mailbox;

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
        /// Processes create for the CPU Intel MCHBAR mailbox packet component.
        /// </summary>
        /// <param name="segment">The segment used by the operation.</param>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <param name="barRegister">The BAR register used by the operation.</param>
        /// <param name="mailbox">The mailbox used by the operation.</param>
        /// <param name="command">The command used by the operation.</param>
        /// <param name="data">The raw data to process.</param>
        /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUIntelMchbarMailboxPacket Create(ushort segment, byte bus, byte device, byte function, byte barRegister, ushort mailbox, uint command, uint data, uint timeoutMicroseconds)
        {
            return new CPUIntelMchbarMailboxPacket
            {
                Size                = (uint)Marshal.SizeOf<CPUIntelMchbarMailboxPacket>(),
                Version             = InteropConstants.CPU_ACCESS_VERSION,
                Segment             = segment,
                Bus                 = bus,
                Device              = device,
                Function            = function,
                BarRegister         = barRegister,
                Mailbox             = mailbox,
                Command             = command,
                Data                = data,
                TimeoutMicroseconds = timeoutMicroseconds,
            };
        }

        #endregion
    }
}
