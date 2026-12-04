// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD legacy thermtrip packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdLegacyThermtripPacket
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
        /// Carries the CPU index value exchanged with the native API.
        /// </summary>
        public uint CpuIndex;

        /// <summary>
        /// Carries the core index value exchanged with the native API.
        /// </summary>
        public uint CoreIndex;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public uint Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD legacy thermtrip packet component.
        /// </summary>
        /// <param name="cpuIndex">The CPU index used by the operation.</param>
        /// <param name="coreIndex">The core index used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdLegacyThermtripPacket Create(uint cpuIndex, uint coreIndex)
        {
            return new CPUAmdLegacyThermtripPacket
            {
                Size      = (uint)Marshal.SizeOf<CPUAmdLegacyThermtripPacket>(),
                Version   = InteropConstants.CPU_ACCESS_VERSION,
                CpuIndex  = cpuIndex,
                CoreIndex = coreIndex,
            };
        }

        #endregion
    }
}
