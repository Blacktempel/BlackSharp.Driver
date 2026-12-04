// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD SMU packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdSmuPacket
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
        /// Carries the host bridge index value exchanged with the native API.
        /// </summary>
        public uint HostBridgeIndex;

        /// <summary>
        /// Identifies the hardware register used for message register.
        /// </summary>
        public uint MessageRegister;

        /// <summary>
        /// Identifies the hardware register used for response register.
        /// </summary>
        public uint ResponseRegister;

        /// <summary>
        /// Identifies the hardware register used for argument register.
        /// </summary>
        public uint ArgumentRegister;

        /// <summary>
        /// Carries the message value exchanged with the native API.
        /// </summary>
        public uint Message;

        /// <summary>
        /// Defines the expected size of argument count.
        /// </summary>
        public uint ArgumentCount;

        /// <summary>
        /// Defines the expected size of result count.
        /// </summary>
        public uint ResultCount;

        /// <summary>
        /// Defines the maximum duration allowed for timeout microseconds.
        /// </summary>
        public uint TimeoutMicroseconds;

        /// <summary>
        /// Stores the known arguments entries used by this component.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 6)]
        public uint[] Arguments;

        /// <summary>
        /// Carries the response value exchanged with the native API.
        /// </summary>
        public uint   Response;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD SMU packet component.
        /// </summary>
        /// <param name="hostBridgeIndex">The host bridge index used by the operation.</param>
        /// <param name="messageRegister">The message register used by the operation.</param>
        /// <param name="responseRegister">The response register used by the operation.</param>
        /// <param name="argumentRegister">The argument register used by the operation.</param>
        /// <param name="message">The message used by the operation.</param>
        /// <param name="arguments">The arguments used by the operation.</param>
        /// <param name="resultCount">The result count produced by the operation.</param>
        /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdSmuPacket Create(uint hostBridgeIndex, uint messageRegister, uint responseRegister, uint argumentRegister, uint message, uint[] arguments, uint resultCount, uint timeoutMicroseconds)
        {
            var values = new uint[6];

            if (arguments != null)
            {
                Array.Copy(arguments, values, Math.Min(arguments.Length, values.Length));
            }

            return new CPUAmdSmuPacket
            {
                Size                = (uint)Marshal.SizeOf<CPUAmdSmuPacket>(),
                Version             = InteropConstants.CPU_ACCESS_VERSION,
                HostBridgeIndex     = hostBridgeIndex,
                MessageRegister     = messageRegister,
                ResponseRegister    = responseRegister,
                ArgumentRegister    = argumentRegister,
                Message             = message,
                ArgumentCount       = (uint)(arguments == null ? 0 : Math.Min(arguments.Length, values.Length)),
                ResultCount         = resultCount,
                TimeoutMicroseconds = timeoutMicroseconds,
                Arguments           = values,
            };
        }

        #endregion
    }
}
