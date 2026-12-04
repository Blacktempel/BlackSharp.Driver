// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Models
{
    /// <summary>
    /// Represents driver version data.
    /// </summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct DriverVersion
    {
        #region Fields

        /// <summary>
        /// Carries the major value exchanged with the native API.
        /// </summary>
        public uint Major;

        /// <summary>
        /// Carries the minor value exchanged with the native API.
        /// </summary>
        public uint Minor;

        /// <summary>
        /// Carries the patch value exchanged with the native API.
        /// </summary>
        public uint Patch;

        #endregion
    }
}
