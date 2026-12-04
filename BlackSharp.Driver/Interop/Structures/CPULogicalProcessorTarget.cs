// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU logical processor target data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPULogicalProcessorTarget
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="CPULogicalProcessorTarget"/> class.
        /// </summary>
        /// <param name="group">The processor group containing the target processor.</param>
        /// <param name="number">The processor number within its group.</param>
        public CPULogicalProcessorTarget(ushort group, ushort number)
        {
            Group  = group;
            Number = number;
        }

        #endregion

        #region Fields

        /// <summary>
        /// Carries the group value exchanged with the native API.
        /// </summary>
        public ushort Group;

        /// <summary>
        /// Carries the number value exchanged with the native API.
        /// </summary>
        public ushort Number;

        #endregion
    }
}
