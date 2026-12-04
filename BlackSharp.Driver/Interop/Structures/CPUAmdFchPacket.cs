// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD fch packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdFchPacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint                 Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint                 Version;

        /// <summary>
        /// Identifies the hardware register used for register.
        /// </summary>
        public ushort               Register;

        /// <summary>
        /// Carries the width value exchanged with the native API.
        /// </summary>
        public byte                 Width;

        /// <summary>
        /// Carries the operation value exchanged with the native API.
        /// </summary>
        public CPURegisterOperation Operation;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public uint                 Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD fch packet component.
        /// </summary>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="width">The width used by the operation.</param>
        /// <param name="operation">The operation used by the operation.</param>
        /// <param name="value">The value to use for create.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdFchPacket Create(ushort register, byte width, CPURegisterOperation operation, uint value = 0)
        {
            return new CPUAmdFchPacket
            {
                Size      = (uint)Marshal.SizeOf<CPUAmdFchPacket>(),
                Version   = InteropConstants.CPU_ACCESS_VERSION,
                Register  = register,
                Width     = width,
                Operation = operation,
                Value     = value,
            };
        }

        #endregion
    }
}
