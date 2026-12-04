// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU MSR packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUMsrPacket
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
        /// Identifies the hardware register used for register.
        /// </summary>
        public uint                      Register;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public uint                      Reserved;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public ulong                     Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU MSR packet component.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">The value to use for create.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUMsrPacket Create(CPULogicalProcessorTarget target, uint register, ulong value = 0)
        {
            return new CPUMsrPacket
            {
                Size     = (uint)Marshal.SizeOf<CPUMsrPacket>(),
                Version  = InteropConstants.CPU_ACCESS_VERSION,
                Target   = target,
                Register = register,
                Value    = value,
            };
        }

        #endregion
    }
}
