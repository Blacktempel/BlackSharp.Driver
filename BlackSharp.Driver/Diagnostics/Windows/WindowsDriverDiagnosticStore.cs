// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Diagnostics.Windows
{
    /// <summary>
    /// Publishes the most recent completed Windows driver-open diagnostic atomically.
    /// </summary>
    internal static class WindowsDriverDiagnosticStore
    {
        #region Fields

        private static DriverOpenDiagnostic s_last;

        #endregion

        #region Properties

        /// <summary>
        /// Gets the most recent completed diagnostic.
        /// </summary>
        internal static DriverOpenDiagnostic Last => Volatile.Read(ref s_last);

        #endregion

        #region Internal

        /// <summary>
        /// Clears diagnostics retained from an earlier open attempt.
        /// </summary>
        internal static void Reset()
        {
            Volatile.Write(ref s_last, null);
        }

        /// <summary>
        /// Publishes a completed diagnostic.
        /// </summary>
        /// <param name="diagnostic">The diagnostic to publish.</param>
        internal static void Publish(DriverOpenDiagnostic diagnostic)
        {
            Volatile.Write(ref s_last, diagnostic);
        }

        #endregion
    }
}
