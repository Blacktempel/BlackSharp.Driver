// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Carries the HAWK initialization result across the native I/O control boundary.
    /// </summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct DriverInitializationResult
    {
        #region Fields

        /// <summary>
        /// Carries the structure size exchanged with the native API.
        /// </summary>
        public uint                      Size;

        /// <summary>
        /// Carries the structure version exchanged with the native API.
        /// </summary>
        public uint                      Version;

        /// <summary>
        /// Carries the current initialization state.
        /// </summary>
        public DriverInitializationState State;

        /// <summary>
        /// Carries the stage that completed or failed most recently.
        /// </summary>
        public DriverInitializationStage Stage;

        /// <summary>
        /// Carries the native status returned by the initialization attempt.
        /// </summary>
        public int                       Status;

        /// <summary>
        /// Carries the number of full initialization attempts made by the driver.
        /// </summary>
        public uint                      Attempt;

        #endregion
    }
}
