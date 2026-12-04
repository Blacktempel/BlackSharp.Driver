// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Describes the outcome of ensuring that the Linux DKMS driver is installed.
    /// </summary>
    public enum LinuxDkmsInstallationState
    {
        /// <summary>
        /// Identifies that the requested driver version was already installed and active.
        /// </summary>
        AlreadyInstalled,

        /// <summary>
        /// Identifies that the driver was installed and activated successfully.
        /// </summary>
        Installed,

        /// <summary>
        /// Identifies that one or more operating-system packages are missing.
        /// </summary>
        MissingDependencies,

        /// <summary>
        /// Identifies that the current Linux distribution is not officially supported.
        /// </summary>
        UnsupportedDistribution,

        /// <summary>
        /// The current process needs root privileges to install or activate the driver.
        /// </summary>
        RequiresRoot,

        /// <summary>
        /// The driver could not be installed or verified.
        /// </summary>
        Failed
    }
}
