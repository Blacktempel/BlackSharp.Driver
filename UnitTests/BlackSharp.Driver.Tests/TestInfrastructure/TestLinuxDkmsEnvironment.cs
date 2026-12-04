// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Services.Linux;

namespace BlackSharp.Driver.Tests.TestInfrastructure
{
    /// <summary>
    /// Provides deterministic operating-system services for Linux DKMS installer tests.
    /// </summary>
    internal sealed class TestLinuxDkmsEnvironment : ILinuxDkmsEnvironment
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="TestLinuxDkmsEnvironment"/> class.
        /// </summary>
        public TestLinuxDkmsEnvironment()
        {
            AvailableCommands = new HashSet<string>(new[]
            {
                "awk",
                "cc",
                "depmod",
                "dkms",
                "make",
                "modprobe",
                "sed",
                "unzip",
            }, StringComparer.Ordinal);
        }

        #endregion

        #region Properties

        /// <summary>
        /// Gets the command names reported as available.
        /// </summary>
        public HashSet<string> AvailableCommands { get; }

        /// <summary>
        /// Gets or sets a value indicating whether the requested modules are active.
        /// </summary>
        public bool Active { get; set; }

        /// <summary>
        /// Gets or sets the version reported by active kernel modules.
        /// </summary>
        public string ActiveVersion { get; set; } = string.Empty;

        /// <summary>
        /// Gets or sets a value indicating whether successful installation activates the requested modules.
        /// </summary>
        public bool ActivateAfterInstallation { get; set; }

        /// <summary>
        /// Gets or sets whether successful installation creates an untrusted source tree.
        /// </summary>
        public bool CreateUntrustedSourcesAfterInstallation { get; set; }

        /// <summary>
        /// Gets or sets a value indicating whether the active kernel headers are available.
        /// </summary>
        public bool HasKernelHeaders { get; set; } = true;

        /// <summary>
        /// Gets or sets a value indicating whether DKMS reports an older package version.
        /// </summary>
        public bool HasOldDkmsVersion { get; set; }

        /// <summary>
        /// Gets or sets whether DKMS reports a BlackSharp package registration.
        /// </summary>
        public bool HasDkmsRegistration { get; set; } = true;

        /// <summary>
        /// Gets or sets whether the BlackSharp module startup configuration remains.
        /// </summary>
        public bool HasStartupConfiguration { get; set; }

        /// <summary>
        /// Gets or sets the exit code returned by DKMS status.
        /// </summary>
        public int DkmsStatusExitCode { get; set; }

        /// <summary>
        /// Gets or sets the exit code returned by the installation process.
        /// </summary>
        public int InstallationExitCode { get; set; }

        /// <summary>
        /// Gets or sets the standard error returned by the installation process.
        /// </summary>
        public string InstallationError { get; set; } = string.Empty;

        /// <summary>
        /// Gets or sets the standard output returned by the installation process.
        /// </summary>
        public string InstallationOutput { get; set; } = string.Empty;

        /// <summary>
        /// Gets or sets a value indicating whether installation process execution throws.
        /// </summary>
        public bool ThrowDuringInstallation { get; set; }

        /// <summary>
        /// Gets or sets the exit code returned by the uninstallation process.
        /// </summary>
        public int UninstallationExitCode { get; set; }

        /// <summary>
        /// Gets or sets the standard error returned by the uninstallation process.
        /// </summary>
        public string UninstallationError { get; set; } = string.Empty;

        /// <summary>
        /// Gets or sets the standard output returned by the uninstallation process.
        /// </summary>
        public string UninstallationOutput { get; set; } = string.Empty;

        /// <summary>
        /// Gets or sets whether successful uninstallation removes the simulated installation artifacts.
        /// </summary>
        public bool DeactivateAfterUninstallation { get; set; }

        /// <summary>
        /// Gets or sets whether uninstallation process execution throws.
        /// </summary>
        public bool ThrowDuringUninstallation { get; set; }

        /// <summary>
        /// Gets or sets a value indicating whether the simulated operating system is Linux.
        /// </summary>
        public bool Linux { get; set; } = true;

        /// <summary>
        /// Gets or sets the active kernel release.
        /// </summary>
        public string KernelRelease { get; set; } = "6.8.0-test";

        /// <summary>
        /// Gets or sets the operating-system release file contents.
        /// </summary>
        public string[] OperatingSystemRelease { get; set; } = new[] { "ID=ubuntu" };

        /// <summary>
        /// Gets or sets whether the simulated process is running as root.
        /// </summary>
        public bool Elevated { get; set; } = true;

        /// <summary>
        /// Gets or sets whether all simulated package source trees are protected.
        /// </summary>
        public bool SourceTrusted { get; set; } = true;

        /// <summary>
        /// Gets the number of DKMS status queries executed against protected sources.
        /// </summary>
        public int DkmsStatusCount { get; private set; }

        /// <summary>
        /// Gets the number of simulated installer invocations.
        /// </summary>
        public int InstallationCount { get; private set; }

        /// <summary>
        /// Gets the number of simulated uninstaller invocations.
        /// </summary>
        public int UninstallationCount { get; private set; }

        /// <summary>
        /// Gets the arguments of the most recent installer or uninstaller invocation.
        /// </summary>
        public IReadOnlyList<string> ScriptArguments { get; private set; } = Array.Empty<string>();

        #endregion

        #region Public

        /// <inheritdoc/>
        public bool AreInstalledSourcesTrusted()
        {
            return SourceTrusted;
        }

        /// <inheritdoc/>
        public bool IsLinux()
        {
            return Linux;
        }

        /// <inheritdoc/>
        public bool IsElevated()
        {
            return Elevated;
        }

        /// <inheritdoc/>
        public bool FileExists(string path)
        {
            if (string.Equals(path, "/etc/os-release", StringComparison.Ordinal))
            {
                return OperatingSystemRelease != null;
            }

            if (path.EndsWith(Path.Combine("build", "Makefile"), StringComparison.Ordinal))
            {
                return HasKernelHeaders;
            }

            if (path.StartsWith("/sys/module/", StringComparison.Ordinal)
             && path.EndsWith("/version", StringComparison.Ordinal))
            {
                return Active;
            }

            if (string.Equals(path, "/etc/modules-load.d/blacksharp-hardware.conf", StringComparison.Ordinal)
             || string.Equals(path, "/etc/modprobe.d/blacksharp-hardware.conf", StringComparison.Ordinal))
            {
                return HasStartupConfiguration;
            }

            return false;
        }

        /// <inheritdoc/>
        public bool DirectoryExists(string path)
        {
            return string.Equals(path, "/sys/module/blacksharp_hw", StringComparison.Ordinal)
                || string.Equals(path, "/sys/module/blacksharp_i801", StringComparison.Ordinal)
                ? Active
                : false;
        }

        /// <inheritdoc/>
        public string[] ReadAllLines(string path)
        {
            return OperatingSystemRelease;
        }

        /// <inheritdoc/>
        public string ReadAllText(string path)
        {
            return ActiveVersion;
        }

        /// <inheritdoc/>
        public Task<LinuxProcessResult> RunProcessAsync(
            string fileName,
            IReadOnlyList<string> arguments,
            string workingDirectory,
            CancellationToken cancellationToken)
        {
            cancellationToken.ThrowIfCancellationRequested();

            if (string.Equals(fileName, "uname", StringComparison.Ordinal))
            {
                return Result(0, KernelRelease + Environment.NewLine);
            }

            if (string.Equals(fileName, "/bin/sh", StringComparison.Ordinal)
             && arguments.Count == 2
             && string.Equals(arguments[0], "-c", StringComparison.Ordinal))
            {
                var command = arguments[1]
                    .Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries)
                    .Skip(2)
                    .First();

                return Result(AvailableCommands.Contains(command) ? 0 : 1);
            }

            if (string.Equals(fileName, "dkms", StringComparison.Ordinal))
            {
                if (!SourceTrusted)
                {
                    throw new InvalidOperationException("DKMS must not inspect an untrusted source tree.");
                }

                ++DkmsStatusCount;

                var status = HasDkmsRegistration
                    ? "blacksharp-hardware/" + ActiveVersion + ", " + KernelRelease + ": installed"
                    : string.Empty;

                if (HasOldDkmsVersion)
                {
                    status += Environment.NewLine + "blacksharp-hardware/0.0.1, " + KernelRelease + ": installed";
                }

                return Result(DkmsStatusExitCode, status);
            }

            if (fileName != "/bin/sh"
             || workingDirectory != "/"
             || arguments.Count < 3
             || arguments[0] != "-c"
             || arguments[2] != "blacksharp-hardware")
            {
                throw new InvalidOperationException("Unexpected DKMS script command.");
            }

            ScriptArguments = arguments.ToArray();

            if (arguments.Count == 3)
            {
                ++UninstallationCount;

                if (ThrowDuringUninstallation)
                {
                    throw new InvalidOperationException("Simulated uninstallation failure.");
                }

                if (UninstallationExitCode == 0 && DeactivateAfterUninstallation)
                {
                    Active                  = false;
                    HasDkmsRegistration     = false;
                    HasStartupConfiguration = false;
                }

                return Result(UninstallationExitCode, UninstallationOutput, UninstallationError);
            }

            ++InstallationCount;

            if (ThrowDuringInstallation)
            {
                throw new InvalidOperationException("Simulated installation failure.");
            }

            if (InstallationExitCode == 0)
            {
                if (ActivateAfterInstallation)
                {
                    Active = true;
                }

                if (CreateUntrustedSourcesAfterInstallation)
                {
                    SourceTrusted = false;
                }
            }

            return Result(InstallationExitCode, InstallationOutput, InstallationError);
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates a completed process result for a simulated operating-system command.
        /// </summary>
        /// <param name="exitCode">The simulated process exit code.</param>
        /// <param name="standardOutput">The simulated standard output.</param>
        /// <param name="standardError">The simulated standard error.</param>
        /// <returns>A completed task containing the deterministic process result.</returns>
        private static Task<LinuxProcessResult> Result(
            int exitCode,
            string standardOutput = "",
            string standardError = "")
        {
            return Task.FromResult(new LinuxProcessResult(exitCode, standardOutput, standardError));
        }

        #endregion
    }
}
