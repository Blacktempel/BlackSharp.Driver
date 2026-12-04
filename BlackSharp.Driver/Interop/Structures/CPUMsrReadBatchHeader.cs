// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Frames a contiguous array of MSR read results for one logical processor.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    internal struct CPUMsrReadBatchHeader
    {
        #region Fields

        /// <summary>
        /// Stores the combined header and entry size in bytes.
        /// </summary>
        public uint                      Size;

        /// <summary>
        /// Stores the CPU access protocol version.
        /// </summary>
        public uint                      Version;

        /// <summary>
        /// Identifies the processor shared by all entries.
        /// </summary>
        public CPULogicalProcessorTarget Target;

        /// <summary>
        /// Stores the number of entries immediately following this header.
        /// </summary>
        public uint                      Count;

        #endregion
    }
}
