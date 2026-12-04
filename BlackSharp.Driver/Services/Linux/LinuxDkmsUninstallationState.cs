// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Describes the outcome of removing the Linux DKMS driver.
    /// </summary>
    public enum LinuxDkmsUninstallationState
    {
        /// <summary>
        /// The driver was removed successfully.
        /// </summary>
        Uninstalled,

        /// <summary>
        /// The current process needs root privileges to remove the driver.
        /// </summary>
        RequiresRoot,

        /// <summary>
        /// The driver could not be removed or its removal could not be verified.
        /// </summary>
        Failed
    }
}
