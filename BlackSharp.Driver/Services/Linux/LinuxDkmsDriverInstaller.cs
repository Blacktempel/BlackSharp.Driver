// SPDX-License-Identifier: MPL-2.0

using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Installs, activates and removes the embedded Linux DKMS driver.
    /// </summary>
    public static class LinuxDkmsDriverInstaller
    {
        #region Fields

        /// <summary>
        /// Defines the DKMS package name used by the embedded Linux kernel modules.
        /// </summary>
        private const string DkmsPackageName = "blacksharp-hardware";

        /// <summary>
        /// Defines the embedded DKMS source-package resource name.
        /// </summary>
        private const string ResourceName    = "BlackSharp.Kernel.Linux.zip";

        /// <summary>
        /// System search path used by privileged DKMS scripts on Ubuntu and Debian.
        /// </summary>
        private const string SystemShellEnvironment =
            "PATH=/usr/sbin:/usr/bin:/sbin:/bin\n"
          + "export PATH\n"
          + "cd /\n"
          + "umask 077\n";

        /// <summary>
        /// Shell program that decodes the embedded archive into a root-only directory and runs its installer.
        /// </summary>
        private const string InstallBootstrap =
            "set -eu\n"
          + SystemShellEnvironment
          + "test \"$(id -u)\" = 0\n"
          + "test -d /run\n"
          + "test ! -L /run\n"
          + "unsafe_parent=$(find /run -maxdepth 0 \\( ! -user root -o -perm /022 \\) -print)\n"
          + "test -z \"$unsafe_parent\"\n"
          + "unset UNZIP UNZIPOPT ZIPINFO ZIPINFOOPT\n"
          + "staging=$(mktemp -d /run/BlackSharp.Driver-DKMS-XXXXXXXX)\n"
          + "trap 'rm -rf -- \"$staging\"' 0\n"
          + "trap 'exit 1' HUP INT TERM\n"
          + "printf '%s' \"$@\" | base64 -d > \"$staging/bundle.zip\"\n"
          + "unzip -qq \"$staging/bundle.zip\" -d \"$staging/source\"\n"
          + "/bin/sh \"$staging/source/scripts/install.sh\"\n";

        /// <summary>
        /// Maximum size of the compressed archive carried through the Linux process argument list.
        /// </summary>
        private const int MaximumInstallArchiveBytes = 256 * 1024;

        /// <summary>
        /// Maximum character count of each ASCII archive argument, below Linux's per-argument byte limit.
        /// </summary>
        private const int ArchiveArgumentLength = 32 * 1024;

        /// <summary>
        /// Maximum encoded size of the uninstall shell program.
        /// </summary>
        private const int MaximumUninstallScriptBytes = 16 * 1024;

        /// <summary>
        /// Provides the native operating-system services used by public DKMS requests.
        /// </summary>
        private static readonly ILinuxDkmsEnvironment s_environment = new LinuxDkmsEnvironment();

        #endregion

        #region Public

        /// <summary>
        /// Checks whether the embedded DKMS driver is active and installs it if needed.
        /// </summary>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns>The installation result, including <see cref="LinuxDkmsInstallationState.RequiresRoot"/> when installation needs root privileges.</returns>
        /// <exception cref="PlatformNotSupportedException">Thrown when the current operating system is not Linux.</exception>
        public static Task<LinuxDkmsInstallationResult> EnsureInstalledAsync(
            CancellationToken cancellationToken = default)
        {
            return EnsureInstalledCoreAsync(s_environment, cancellationToken);
        }

        /// <summary>
        /// Removes the installed versions of the embedded DKMS driver.
        /// </summary>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns>The uninstallation result, including <see cref="LinuxDkmsUninstallationState.RequiresRoot"/> when the process lacks root privileges.</returns>
        /// <exception cref="PlatformNotSupportedException">Thrown when the current operating system is not Linux.</exception>
        public static Task<LinuxDkmsUninstallationResult> UninstallAsync(
            CancellationToken cancellationToken = default)
        {
            return UninstallCoreAsync(s_environment, cancellationToken);
        }

        #endregion

        #region Internal

        /// <summary>
        /// Ensures that the embedded DKMS package is installed and active.
        /// </summary>
        /// <param name="environment">The operating-system services used by the installation flow.</param>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns>The DKMS installation result.</returns>
        internal static async Task<LinuxDkmsInstallationResult> EnsureInstalledCoreAsync(
            ILinuxDkmsEnvironment environment,
            CancellationToken cancellationToken)
        {
            if (environment == null)
            {
                throw new ArgumentNullException(nameof(environment));
            }

            EnsureLinux(environment);

            cancellationToken.ThrowIfCancellationRequested();

            string version;

            // Read the embedded DKMS source package version from the archive before checking for distribution support.
            using (var resource = GetResourceStream())
            using (var archive = new ZipArchive(resource, ZipArchiveMode.Read, false))
            {
                version = ReadVersion(archive);
            }

            if (!IsSupportedDistribution(environment))
            {
                return Result(
                    LinuxDkmsInstallationState.UnsupportedDistribution,
                    version,
                    "The embedded DKMS installer currently supports Ubuntu and Debian only.");
            }

            // Read the current kernel release to determine the required Linux headers package.
            var kernelResult = await environment
                .RunProcessAsync("uname", new[] { "-r" }, null, cancellationToken)
                .ConfigureAwait(false);

            var kernelRelease = kernelResult.StandardOutput.Trim();

            // DKMS status may execute package configuration. Never migrate or repair mutable sources.
            if (!environment.AreInstalledSourcesTrusted())
            {
                return Result(
                    LinuxDkmsInstallationState.Failed,
                    version,
                    "Unsafe DKMS source trees were found. Remove unsafe sources explicitly before retrying.");
            }

            if (await IsCurrentInstallationActiveAsync(
                    environment,
                    version,
                    kernelRelease,
                    cancellationToken).ConfigureAwait(false))
            {
                return Result(LinuxDkmsInstallationState.AlreadyInstalled, version);
            }

            if (!environment.IsElevated())
            {
                return Result(
                    LinuxDkmsInstallationState.RequiresRoot,
                    version,
                    "Installing the DKMS driver requires root privileges.");
            }

            var missingPackages = await FindMissingPackagesAsync(
                environment,
                kernelRelease,
                cancellationToken).ConfigureAwait(false);

            if (missingPackages.Count != 0)
            {
                return new LinuxDkmsInstallationResult(
                    LinuxDkmsInstallationState.MissingDependencies,
                    version,
                    missingPackages,
                    "Required operating-system packages are missing: " + string.Join(", ", missingPackages),
                    string.Empty);
            }

            try
            {
                var processResult = await RunDkmsScriptAsync(
                    environment, CreateInstallArguments(), cancellationToken).ConfigureAwait(false);

                if (processResult.ExitCode != 0)
                {
                    var output = processResult.CombinedOutput;

                    var error = $"The DKMS installer exited with code {processResult.ExitCode}.";

                    return Result(LinuxDkmsInstallationState.Failed, version, AppendProcessOutput(error, output), output);
                }

                // Verify that the requested DKMS version is now installed and active.
                if (!environment.AreInstalledSourcesTrusted()
                 || !await IsCurrentInstallationActiveAsync(
                        environment,
                        version,
                        kernelRelease,
                        cancellationToken).ConfigureAwait(false))
                {
                    return Result(
                        LinuxDkmsInstallationState.Failed,
                        version,
                        "The installer completed, but the source trees are not protected or the requested kernel modules are not active.",
                        processResult.CombinedOutput);
                }

                return Result(
                    LinuxDkmsInstallationState.Installed,
                    version,
                    output: processResult.CombinedOutput);
            }
            catch (OperationCanceledException)
            {
                throw;
            }
            catch (Exception exception)
            {
                return Result(LinuxDkmsInstallationState.Failed, version, exception.Message);
            }
        }

        /// <summary>
        /// Runs the embedded DKMS uninstaller for the current installation.
        /// </summary>
        /// <param name="environment">The operating-system services used by the removal flow.</param>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns>The DKMS uninstallation result.</returns>
        internal static async Task<LinuxDkmsUninstallationResult> UninstallCoreAsync(
            ILinuxDkmsEnvironment environment,
            CancellationToken cancellationToken)
        {
            if (environment == null)
            {
                throw new ArgumentNullException(nameof(environment));
            }

            EnsureLinux(environment);

            cancellationToken.ThrowIfCancellationRequested();

            if (!environment.IsElevated())
            {
                return new LinuxDkmsUninstallationResult(
                    LinuxDkmsUninstallationState.RequiresRoot,
                    "Removing the DKMS driver requires root privileges.",
                    string.Empty);
            }

            if (!environment.AreInstalledSourcesTrusted())
            {
                return new LinuxDkmsUninstallationResult(
                    LinuxDkmsUninstallationState.Failed,
                    "Unsafe DKMS source trees were found. Remove unsafe sources explicitly before retrying.",
                    string.Empty);
            }

            try
            {
                var processResult = await RunDkmsScriptAsync(
                    environment, CreateUninstallArguments(), cancellationToken).ConfigureAwait(false);

                if (processResult.ExitCode != 0)
                {
                    var output = processResult.CombinedOutput;

                    var error = $"The DKMS uninstaller exited with code {processResult.ExitCode}.";

                    return new LinuxDkmsUninstallationResult(
                        LinuxDkmsUninstallationState.Failed,
                        AppendProcessOutput(error, output),
                        output);
                }

                if (!await IsInstallationRemovedAsync(environment, cancellationToken).ConfigureAwait(false))
                {
                    return new LinuxDkmsUninstallationResult(
                        LinuxDkmsUninstallationState.Failed,
                        "The uninstaller completed, but BlackSharp DKMS modules or configuration remain.",
                        processResult.CombinedOutput);
                }

                return new LinuxDkmsUninstallationResult(
                    LinuxDkmsUninstallationState.Uninstalled,
                    string.Empty,
                    processResult.CombinedOutput);
            }
            catch (OperationCanceledException)
            {
                throw;
            }
            catch (Exception exception)
            {
                return new LinuxDkmsUninstallationResult(
                    LinuxDkmsUninstallationState.Failed,
                    exception.Message,
                    string.Empty);
            }
        }

        /// <summary>
        /// Reads and validates the DKMS version stored in the embedded archive.
        /// </summary>
        /// <param name="archive">The embedded DKMS archive.</param>
        /// <returns>The validated DKMS package version.</returns>
        /// <exception cref="InvalidDataException">Thrown when the archive contains no valid VERSION entry.</exception>
        internal static string ReadVersion(ZipArchive archive)
        {
            var entry = archive.GetEntry("VERSION")
                     ?? throw new InvalidDataException("The embedded DKMS archive contains no VERSION entry.");

            using var reader = new StreamReader(entry.Open(), Encoding.UTF8, true);
            var version = reader.ReadToEnd().Trim();

            if (!Regex.IsMatch(version, "^\\d+\\.\\d+\\.\\d+$"))
            {
                throw new InvalidDataException("The embedded DKMS VERSION entry is invalid.");
            }

            return version;
        }

        /// <summary>
        /// Determines whether parsed operating-system release data identifies Ubuntu, Debian or a derivative.
        /// </summary>
        /// <param name="lines">The operating-system release file lines.</param>
        /// <returns><see langword="true"/> when the distribution is supported; otherwise, <see langword="false"/>.</returns>
        internal static bool IsSupportedDistribution(IEnumerable<string> lines)
        {
            var values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);

            foreach (var line in lines ?? Array.Empty<string>())
            {
                if (string.IsNullOrWhiteSpace(line))
                {
                    continue;
                }

                var separatorIndex = line.IndexOf('=');

                if (separatorIndex <= 0)
                {
                    continue;
                }

                values[line.Substring(0, separatorIndex)] = line.Substring(separatorIndex + 1).Trim().Trim('"');
            }

            values.TryGetValue("ID", out var id);
            values.TryGetValue("ID_LIKE", out var idLike);

            var identities = ((id ?? string.Empty) + " " + (idLike ?? string.Empty))
                .Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);

            return identities.Any(identity => string.Equals(identity, "ubuntu", StringComparison.OrdinalIgnoreCase)
                                           || string.Equals(identity, "debian", StringComparison.OrdinalIgnoreCase));
        }

        /// <summary>
        /// Quotes one process argument for runtimes that use a single command-line string.
        /// </summary>
        /// <param name="argument">The argument to quote.</param>
        /// <returns>The command-line-safe argument.</returns>
        internal static string QuoteArgument(string argument)
        {
            if (argument.Length != 0 && argument.All(character => char.IsLetterOrDigit(character)
             || character == '/' || character == '.' || character == '-' || character == '_' || character == '='))
            {
                return argument;
            }

            var quoted = new StringBuilder().Append('"');
            var backslashes = 0;

            foreach (var character in argument)
            {
                if (character == '\\')
                {
                    ++backslashes;
                    continue;
                }

                // Only backslashes before a quote need escaping, in ProcessStartInfo.Arguments.
                quoted.Append('\\', character == '"' ? backslashes * 2 + 1 : backslashes).Append(character);
                backslashes = 0;
            }

            return quoted.Append('\\', backslashes * 2).Append('"').ToString();
        }

        /// <summary>
        /// Creates a DKMS installation result with all required dependencies available.
        /// </summary>
        /// <param name="state">The installation outcome.</param>
        /// <param name="version">The embedded DKMS package version.</param>
        /// <param name="error">The human-readable error.</param>
        /// <param name="output">The diagnostic installer output.</param>
        /// <returns>The created DKMS installation result.</returns>
        internal static LinuxDkmsInstallationResult Result(
            LinuxDkmsInstallationState state,
            string version,
            string error = "",
            string output = "")
        {
            return new LinuxDkmsInstallationResult(state, version, Array.Empty<string>(), error, output);
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates the bootstrap and archive arguments passed to the elevated shell.
        /// </summary>
        /// <returns>The bootstrap and archive arguments passed to the elevated shell.</returns>
        /// <exception cref="InvalidDataException">The embedded archive exceeds the argument budget.</exception>
        private static IReadOnlyList<string> CreateInstallArguments()
        {
            using var resource = GetResourceStream();

            if (resource.Length <= 0 || resource.Length > MaximumInstallArchiveBytes)
            {
                throw new InvalidDataException("The embedded DKMS archive exceeds the elevation argument budget.");
            }

            using var archive = new MemoryStream((int)resource.Length);
            resource.CopyTo(archive);

            var encodedArchive = Convert.ToBase64String(archive.GetBuffer(), 0, (int)archive.Length);
            var arguments      = new List<string> { "-c", InstallBootstrap, DkmsPackageName };

            // Split the ASCII archive into positional arguments and preserve their original order.
            for (int offset = 0; offset < encodedArchive.Length; offset += ArchiveArgumentLength)
            {
                var length = Math.Min(ArchiveArgumentLength, encodedArchive.Length - offset);

                arguments.Add(encodedArchive.Substring(offset, length));
            }

            return arguments.AsReadOnly();
        }

        /// <summary>
        /// Reads the embedded uninstaller into a single shell program argument.
        /// </summary>
        /// <returns>The inline shell program and its argument zero.</returns>
        /// <exception cref="InvalidDataException">The embedded uninstaller is missing or exceeds the script argument budget.</exception>
        private static IReadOnlyList<string> CreateUninstallArguments()
        {
            using var resource = GetResourceStream();
            using var archive = new ZipArchive(resource, ZipArchiveMode.Read, false);

            var entry = archive.GetEntry("scripts/uninstall.sh")
                     ?? throw new InvalidDataException("The embedded DKMS archive contains no uninstaller.");

            if (entry.Length <= 0 || entry.Length > MaximumUninstallScriptBytes)
            {
                throw new InvalidDataException("The embedded DKMS uninstaller exceeds the script argument budget.");
            }

            using var reader = new StreamReader(entry.Open(), Encoding.UTF8, true);
            var script       = reader.ReadToEnd().Replace("\r\n", "\n");

            return Array.AsReadOnly(new[] { "-c", "set -eu\n" + SystemShellEnvironment + script, DkmsPackageName });
        }

        /// <summary>
        /// Runs a DKMS script in the root directory with the current process credentials.
        /// </summary>
        /// <param name="environment">The operating-system services used to start the shell.</param>
        /// <param name="shellArguments">The complete argument list for the shell.</param>
        /// <param name="cancellationToken">Cancels the process wait.</param>
        /// <returns>The shell's exit code and captured output.</returns>
        private static Task<LinuxProcessResult> RunDkmsScriptAsync(
            ILinuxDkmsEnvironment environment,
            IReadOnlyList<string> shellArguments,
            CancellationToken cancellationToken)
        {
            cancellationToken.ThrowIfCancellationRequested();

            return environment.RunProcessAsync("/bin/sh", shellArguments, "/", cancellationToken);
        }

        /// <summary>
        /// Appends nonblank shell output to an error message.
        /// </summary>
        /// <param name="error">The error message.</param>
        /// <param name="output">The captured shell output.</param>
        /// <returns>The error message and any nonblank output.</returns>
        private static string AppendProcessOutput(string error, string output)
        {
            return string.IsNullOrWhiteSpace(output) ? error : error + " " + output.Trim();
        }

        /// <summary>
        /// Verifies that no BlackSharp module, DKMS registration or startup configuration remains.
        /// </summary>
        /// <param name="environment">The operating-system services used to inspect the installation.</param>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns><see langword="true"/> when the inspected installation artifacts are absent.</returns>
        private static async Task<bool> IsInstallationRemovedAsync(
            ILinuxDkmsEnvironment environment,
            CancellationToken cancellationToken)
        {
            if (environment.DirectoryExists("/sys/module/blacksharp_hw")
             || environment.DirectoryExists("/sys/module/blacksharp_i801")
             || environment.FileExists("/etc/modules-load.d/blacksharp-hardware.conf")
             || environment.FileExists("/etc/modprobe.d/blacksharp-hardware.conf"))
            {
                return false;
            }

            // A nominal status query may execute package configuration. Validate remaining sources
            // before checking DKMS registrations after a successful uninstaller invocation.
            if (!environment.AreInstalledSourcesTrusted())
            {
                return false;
            }

            var status = await environment.RunProcessAsync(
                "dkms",
                new[] { "status", "-m", DkmsPackageName },
                null,
                cancellationToken).ConfigureAwait(false);

            return !status.StandardOutput
                .Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries)
                .Any(line => line.TrimStart().StartsWith(DkmsPackageName + "/", StringComparison.Ordinal)
                          || line.TrimStart().StartsWith(DkmsPackageName + ",", StringComparison.Ordinal));
        }

        /// <summary>
        /// Finds the Ubuntu or Debian packages required by the DKMS installation.
        /// </summary>
        /// <param name="environment">The operating-system services used by the installation flow.</param>
        /// <param name="kernelRelease">The active Linux kernel release.</param>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns>The missing package names.</returns>
        private static async Task<List<string>> FindMissingPackagesAsync(
            ILinuxDkmsEnvironment environment,
            string kernelRelease,
            CancellationToken cancellationToken)
        {
            var packages = new List<string>();

            if (!await CommandExistsAsync(environment, "dkms", cancellationToken).ConfigureAwait(false))
            {
                packages.Add("dkms");
            }

            if (!await CommandExistsAsync(environment, "make", cancellationToken).ConfigureAwait(false)
             || !await CommandExistsAsync(environment, "cc", cancellationToken).ConfigureAwait(false))
            {
                packages.Add("build-essential");
            }

            if (!await CommandExistsAsync(environment, "modprobe", cancellationToken).ConfigureAwait(false)
             || !await CommandExistsAsync(environment, "depmod", cancellationToken).ConfigureAwait(false))
            {
                packages.Add("kmod");
            }

            if (!await CommandExistsAsync(environment, "awk", cancellationToken).ConfigureAwait(false))
            {
                packages.Add("mawk");
            }

            if (!await CommandExistsAsync(environment, "unzip", cancellationToken).ConfigureAwait(false))
            {
                packages.Add("unzip");
            }

            if (!await CommandExistsAsync(environment, "sed", cancellationToken).ConfigureAwait(false))
            {
                packages.Add("sed");
            }

            if (string.IsNullOrWhiteSpace(kernelRelease)
             || !environment.FileExists(Path.Combine("/lib/modules", kernelRelease, "build", "Makefile")))
            {
                packages.Add("linux-headers-" + kernelRelease);
            }

            return packages.Distinct(StringComparer.Ordinal).ToList();
        }

        /// <summary>
        /// Determines whether a command is available through the current shell environment.
        /// </summary>
        /// <param name="environment">The operating-system services used by the installation flow.</param>
        /// <param name="command">The command name.</param>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns><see langword="true"/> when the command is available; otherwise, <see langword="false"/>.</returns>
        private static async Task<bool> CommandExistsAsync(
            ILinuxDkmsEnvironment environment,
            string command,
            CancellationToken cancellationToken)
        {
            var result = await environment.RunProcessAsync(
                "/bin/sh",
                new[] { "-c", "command -v " + command + " >/dev/null 2>&1" },
                null,
                cancellationToken).ConfigureAwait(false);

            return result.ExitCode == 0;
        }

        /// <summary>
        /// Determines whether only the requested DKMS version is installed and its modules are active.
        /// </summary>
        /// <param name="environment">The operating-system services used by the installation flow.</param>
        /// <param name="version">The requested DKMS package version.</param>
        /// <param name="kernelRelease">The active Linux kernel release.</param>
        /// <param name="cancellationToken">A token that signals when the operation should be canceled.</param>
        /// <returns><see langword="true"/> when the requested version is installed and active; otherwise, <see langword="false"/>.</returns>
        private static async Task<bool> IsCurrentInstallationActiveAsync(
            ILinuxDkmsEnvironment environment,
            string version,
            string kernelRelease,
            CancellationToken cancellationToken)
        {
            if (!environment.FileExists("/sys/module/blacksharp_hw/version")
             || !environment.FileExists("/sys/module/blacksharp_i801/version")
             || !string.Equals(
                    environment.ReadAllText("/sys/module/blacksharp_hw/version").Trim(),
                    version,
                    StringComparison.Ordinal)
             || !string.Equals(
                    environment.ReadAllText("/sys/module/blacksharp_i801/version").Trim(),
                    version,
                    StringComparison.Ordinal)
             || !await CommandExistsAsync(environment, "dkms", cancellationToken).ConfigureAwait(false))
            {
                return false;
            }

            var status = await environment.RunProcessAsync(
                "dkms",
                new[] { "status", "-m", DkmsPackageName },
                null,
                cancellationToken).ConfigureAwait(false);

            if (status.ExitCode != 0)
            {
                return false;
            }

            var currentMarker = DkmsPackageName + "/" + version + ", " + kernelRelease;

            var hasCurrent = status.StandardOutput.IndexOf(currentMarker, StringComparison.Ordinal) >= 0
                          && status.StandardOutput.IndexOf(": installed", StringComparison.Ordinal) >= 0;

            var hasOldVersion = status.StandardOutput
                .Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries)
                .Any(line => line.StartsWith(DkmsPackageName + "/", StringComparison.Ordinal)
                          && !line.StartsWith(DkmsPackageName + "/" + version + ",", StringComparison.Ordinal));

            return hasCurrent && !hasOldVersion;
        }

        /// <summary>
        /// Opens the embedded DKMS source-package resource.
        /// </summary>
        /// <returns>The embedded resource stream.</returns>
        /// <exception cref="InvalidOperationException">Thrown when the embedded resource is missing.</exception>
        private static Stream GetResourceStream()
        {
            return typeof(LinuxDkmsDriverInstaller).Assembly.GetManifestResourceStream(ResourceName)
                ?? throw new InvalidOperationException("The embedded Linux DKMS source package is missing.");
        }

        /// <summary>
        /// Determines whether the current distribution is Ubuntu, Debian or a derivative.
        /// </summary>
        /// <returns><see langword="true"/> when the distribution is supported; otherwise, <see langword="false"/>.</returns>
        private static bool IsSupportedDistribution(ILinuxDkmsEnvironment environment)
        {
            if (!environment.FileExists("/etc/os-release"))
            {
                return false;
            }

            return IsSupportedDistribution(environment.ReadAllLines("/etc/os-release"));
        }

        /// <summary>
        /// Ensures that the current operating system is Linux.
        /// </summary>
        /// <exception cref="PlatformNotSupportedException">Thrown when the current operating system is not Linux.</exception>
        private static void EnsureLinux(ILinuxDkmsEnvironment environment)
        {
            if (!environment.IsLinux())
            {
                throw new PlatformNotSupportedException("The embedded DKMS driver can only be installed on Linux.");
            }
        }

        #endregion
    }
}
