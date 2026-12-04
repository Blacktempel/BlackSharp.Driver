// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU CPUID packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUCpuidPacket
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
        /// Carries the leaf value exchanged with the native API.
        /// </summary>
        public uint                      Leaf;

        /// <summary>
        /// Carries the subleaf value exchanged with the native API.
        /// </summary>
        public uint                      Subleaf;

        /// <summary>
        /// Carries the eax value exchanged with the native API.
        /// </summary>
        public uint                      Eax;

        /// <summary>
        /// Carries the ebx value exchanged with the native API.
        /// </summary>
        public uint                      Ebx;

        /// <summary>
        /// Carries the ecx value exchanged with the native API.
        /// </summary>
        public uint                      Ecx;

        /// <summary>
        /// Carries the edx value exchanged with the native API.
        /// </summary>
        public uint                      Edx;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU CPUID packet component.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="leaf">The CPUID leaf to query.</param>
        /// <param name="subleaf">The CPUID subleaf to query.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUCpuidPacket Create(CPULogicalProcessorTarget target, uint leaf, uint subleaf)
        {
            return new CPUCpuidPacket
            {
                Size    = (uint)Marshal.SizeOf<CPUCpuidPacket>(),
                Version = InteropConstants.CPU_ACCESS_VERSION,
                Target  = target,
                Leaf    = leaf,
                Subleaf = subleaf,
            };
        }

        #endregion
    }
}
