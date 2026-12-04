// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Integrity
{
    /// <summary>
    /// Provides the embedded driver integrity implementation used by the hardware monitoring system.
    /// </summary>
    internal static partial class EmbeddedDriverIntegrity
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of HASH BYTE LENGTH.
        /// </summary>
        internal const int HASH_BYTE_LENGTH = 64;

        /// <summary>
        /// Defines the expected size of HASH HEX LENGTH.
        /// </summary>
        internal const int HASH_HEX_LENGTH  = HASH_BYTE_LENGTH * 2;

        #endregion

        #region Properties

        /// <summary>
        /// Gets the expected driver hash.
        /// </summary>
        internal static string ExpectedDriverHash
        {
            get
            {
                var hash = string.Empty;

                SetExpectedDriverHash(ref hash);

                return hash;
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Sets expected hash of the driver file.
        /// </summary>
        /// <param name="hash">Expected hash to set.</param>
        /// <remarks>This method is generated at compile time.</remarks>
        static partial void SetExpectedDriverHash(ref string hash);

        #endregion
    }
}
