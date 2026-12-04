// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Carries the status and value of one model-specific register read.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public readonly struct CPUMsrReadResult
    {
        #region Constructor

        /// <summary>
        /// Initializes a result for one requested register.
        /// </summary>
        /// <param name="register">The requested model-specific register.</param>
        /// <param name="statusCode">Zero on success or the platform error code on failure.</param>
        /// <param name="value">The register value; ignored when the read failed.</param>
        public CPUMsrReadResult(uint register, int statusCode, ulong value)
        {
            Register   = register;
            StatusCode = statusCode;
            Value      = statusCode == 0 ? value : 0;
        }

        #endregion

        #region Fields

        /// <summary>
        /// Identifies the requested model-specific register.
        /// </summary>
        public readonly uint  Register;

        /// <summary>
        /// Stores zero on success, a Windows NTSTATUS or a Linux errno.
        /// </summary>
        public readonly int   StatusCode;

        /// <summary>
        /// Stores the register value on success or zero on failure.
        /// </summary>
        public readonly ulong Value;

        #endregion

        #region Properties

        /// <summary>
        /// Gets whether the register was read successfully.
        /// </summary>
        public bool Succeeded => StatusCode == 0;

        #endregion
    }
}
