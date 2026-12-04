// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU Intel oc mailbox packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUIntelOcMailboxPacket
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
        /// Carries the command value exchanged with the native API.
        /// </summary>
        public byte                      Command;

        /// <summary>
        /// Carries the domain value exchanged with the native API.
        /// </summary>
        public byte                      Domain;

        /// <summary>
        /// Carries the parameter value exchanged with the native API.
        /// </summary>
        public ushort                    Parameter;

        /// <summary>
        /// Carries the data value exchanged with the native API.
        /// </summary>
        public uint                      Data;

        /// <summary>
        /// Defines the maximum duration allowed for timeout microseconds.
        /// </summary>
        public uint                      TimeoutMicroseconds;

        /// <summary>
        /// Carries the completion code value exchanged with the native API.
        /// </summary>
        public byte                      CompletionCode;

        /// <summary>
        /// Stores the known reserved entries used by this component.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 3)]
        public byte[] Reserved;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU Intel oc mailbox packet component.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="command">The command used by the operation.</param>
        /// <param name="domain">The domain used by the operation.</param>
        /// <param name="parameter">The parameter used by the operation.</param>
        /// <param name="data">The raw data to process.</param>
        /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUIntelOcMailboxPacket Create(CPULogicalProcessorTarget target, byte command, byte domain, ushort parameter, uint data, uint timeoutMicroseconds)
        {
            return new CPUIntelOcMailboxPacket
            {
                Size                = (uint)Marshal.SizeOf<CPUIntelOcMailboxPacket>(),
                Version             = InteropConstants.CPU_ACCESS_VERSION,
                Target              = target,
                Command             = command,
                Domain              = domain,
                Parameter           = parameter,
                Data                = data,
                TimeoutMicroseconds = timeoutMicroseconds,
                Reserved            = new byte[3],
            };
        }

        #endregion
    }
}
