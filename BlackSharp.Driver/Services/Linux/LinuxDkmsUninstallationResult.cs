// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Contains the result of removing the Linux DKMS driver.
    /// </summary>
    public sealed class LinuxDkmsUninstallationResult
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="LinuxDkmsUninstallationResult"/> class.
        /// </summary>
        /// <param name="state">The removal outcome.</param>
        /// <param name="error">The human-readable error.</param>
        /// <param name="output">The diagnostic uninstaller output.</param>
        internal LinuxDkmsUninstallationResult(
            LinuxDkmsUninstallationState state,
            string error,
            string output)
        {
            State  = state;
            Error  = error;
            Output = output;
        }

        #endregion

        #region Properties

        /// <summary>
        /// Gets the removal outcome.
        /// </summary>
        public LinuxDkmsUninstallationState State { get; }

        /// <summary>
        /// Gets the human-readable error, or an empty string on success.
        /// </summary>
        public string Error { get; }

        /// <summary>
        /// Gets diagnostic output produced by the uninstaller.
        /// </summary>
        public string Output { get; }

        /// <summary>
        /// Gets whether the driver was removed successfully.
        /// </summary>
        public bool IsSuccess => State == LinuxDkmsUninstallationState.Uninstalled;

        #endregion
    }
}
