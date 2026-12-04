// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Contains the result of a Linux DKMS driver installation check.
    /// </summary>
    public sealed class LinuxDkmsInstallationResult
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="LinuxDkmsInstallationResult"/> class.
        /// </summary>
        /// <param name="state">The installation outcome.</param>
        /// <param name="version">The embedded DKMS package version.</param>
        /// <param name="missingPackages">The missing operating-system package names.</param>
        /// <param name="error">The human-readable error.</param>
        /// <param name="output">The diagnostic installer output.</param>
        internal LinuxDkmsInstallationResult(
            LinuxDkmsInstallationState state,
            string version,
            IReadOnlyList<string> missingPackages,
            string error,
            string output)
        {
            State           = state;
            Version         = version;
            MissingPackages = missingPackages;
            Error           = error;
            Output          = output;
        }

        #endregion

        #region Properties

        /// <summary>
        /// Gets the installation outcome.
        /// </summary>
        public LinuxDkmsInstallationState State { get; }

        /// <summary>
        /// Gets the DKMS package version embedded in the assembly.
        /// </summary>
        public string Version { get; }

        /// <summary>
        /// Gets the Ubuntu or Debian package names required before retrying.
        /// </summary>
        public IReadOnlyList<string> MissingPackages { get; }

        /// <summary>
        /// Gets the human-readable error, or an empty string on success.
        /// </summary>
        public string Error { get; }

        /// <summary>
        /// Gets diagnostic output produced by the installer.
        /// </summary>
        public string Output { get; }

        /// <summary>
        /// Gets whether the requested driver version is installed and active.
        /// </summary>
        public bool IsSuccess => State == LinuxDkmsInstallationState.AlreadyInstalled
                              || State == LinuxDkmsInstallationState.Installed;

        #endregion
    }
}
