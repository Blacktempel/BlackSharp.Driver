// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Provides operating-system services required by Linux DKMS installation and removal.
    /// </summary>
    internal interface ILinuxDkmsEnvironment
    {
        #region Public

        /// <summary>
        /// Determines whether the current operating system is Linux.
        /// </summary>
        /// <returns><see langword="true"/> when the current operating system is Linux; otherwise, <see langword="false"/>.</returns>
        bool IsLinux();

        /// <summary>
        /// Determines whether the current process has root privileges.
        /// </summary>
        /// <returns><see langword="true"/> when the current process has root privileges; otherwise, <see langword="false"/>.</returns>
        bool IsElevated();

        /// <summary>
        /// Determines whether a file exists.
        /// </summary>
        /// <param name="path">The path to inspect.</param>
        /// <returns><see langword="true"/> when the file exists; otherwise, <see langword="false"/>.</returns>
        bool FileExists(string path);

        /// <summary>
        /// Determines whether a directory exists.
        /// </summary>
        /// <param name="path">The path to inspect.</param>
        /// <returns><see langword="true"/> when the directory exists; otherwise, <see langword="false"/>.</returns>
        bool DirectoryExists(string path);

        /// <summary>
        /// Determines whether all package source trees are protected before invoking DKMS.
        /// </summary>
        /// <returns><see langword="true"/> when the source trees are root-owned, protected and link-free.</returns>
        bool AreInstalledSourcesTrusted();

        /// <summary>
        /// Reads all lines from a text file.
        /// </summary>
        /// <param name="path">The path to read.</param>
        /// <returns>The lines read from the file.</returns>
        string[] ReadAllLines(string path);

        /// <summary>
        /// Reads all text from a file.
        /// </summary>
        /// <param name="path">The path to read.</param>
        /// <returns>The text read from the file.</returns>
        string ReadAllText(string path);

        /// <summary>
        /// Runs a process while capturing its output and honoring cancellation.
        /// </summary>
        /// <param name="fileName">The executable file name.</param>
        /// <param name="arguments">The individual command-line arguments.</param>
        /// <param name="workingDirectory">The optional command working directory.</param>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns>The completed process result.</returns>
        Task<LinuxProcessResult> RunProcessAsync(
            string fileName,
            IReadOnlyList<string> arguments,
            string workingDirectory,
            CancellationToken cancellationToken);

        #endregion
    }
}
