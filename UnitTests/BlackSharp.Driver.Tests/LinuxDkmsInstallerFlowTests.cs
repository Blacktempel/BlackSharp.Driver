// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Services.Linux;
using BlackSharp.Driver.Tests.TestInfrastructure;
using System.IO.Compression;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies the complete Linux DKMS installation flow in a simulated environment.
    /// </summary>
    [TestClass]
    public sealed class LinuxDkmsInstallerFlowTests
    {
        #region Public

        /// <summary>
        /// Verifies environment validation, platform validation and early cancellation.
        /// </summary>
        [TestMethod]
        public async Task InstallationFlowRejectsInvalidEnvironmentPlatformAndCancellation()
        {
            // Arrange
            var unsupportedEnvironment = new TestLinuxDkmsEnvironment { Linux = false };
            var environment            = new TestLinuxDkmsEnvironment();

            using var source = new CancellationTokenSource();
            source.Cancel();

            // Act
            var invalidEnvironment  = LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(null, CancellationToken.None);
            var unsupportedPlatform = LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(unsupportedEnvironment, CancellationToken.None);
            var canceled            = LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(environment, source.Token);

            // Assert
            await Assert.ThrowsExactlyAsync<ArgumentNullException        >(() => invalidEnvironment);
            await Assert.ThrowsExactlyAsync<PlatformNotSupportedException>(() => unsupportedPlatform);
            await Assert.ThrowsExactlyAsync<OperationCanceledException   >(() => canceled);

            Assert.AreEqual(0, environment.InstallationCount);
        }

        /// <summary>
        /// Verifies unsupported distributions and complete missing-dependency reporting.
        /// </summary>
        [TestMethod]
        public async Task InstallationFlowReportsUnsupportedDistributionAndMissingDependencies()
        {
            // Arrange
            var unsupportedEnvironment = new TestLinuxDkmsEnvironment { OperatingSystemRelease = null };
            var environment            = new TestLinuxDkmsEnvironment { HasKernelHeaders = false };

            environment.AvailableCommands.Clear();

            // Act
            var unsupported = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(unsupportedEnvironment, CancellationToken.None);
            var missing     = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(environment           , CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.UnsupportedDistribution, unsupported.State);
            Assert.IsFalse(unsupported.IsSuccess);
            Assert.IsFalse(string.IsNullOrWhiteSpace(unsupported.Error));
            Assert.AreEqual(LinuxDkmsInstallationState.MissingDependencies, missing.State);
            CollectionAssert.AreEqual(
                new[]
                {
                    "dkms",
                    "build-essential",
                    "kmod",
                    "mawk",
                    "unzip",
                    "sed",
                    "linux-headers-6.8.0-test",
                },
                missing.MissingPackages.ToArray());
        }

        /// <summary>
        /// Verifies that a non-root process recognizes the active installation when <c>make</c> is unavailable.
        /// </summary>
        [TestMethod]
        public async Task InstallationFlowRecognizesCurrentActiveVersionAsNonRoot()
        {
            // Arrange
            var version     = ReadEmbeddedVersion();
            var environment = new TestLinuxDkmsEnvironment
            {
                Active        = true,
                ActiveVersion = version,
                Elevated      = false,
            };

            environment.AvailableCommands.Remove("make");

            // Act
            var result = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.AlreadyInstalled, result.State);
            Assert.AreEqual(version, result.Version);

            Assert.IsTrue(result.IsSuccess);

            Assert.AreEqual(0, environment.InstallationCount);
            Assert.AreEqual(1, environment.DkmsStatusCount);
        }

        /// <summary>
        /// Verifies that a required installation reports missing root privileges and never runs the installer.
        /// </summary>
        [TestMethod]
        public async Task InstallationFlowRequiresRootToInstall()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment { Elevated = false };

            // Act
            var result = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.RequiresRoot, result.State);

            Assert.IsFalse(result.IsSuccess);

            Assert.IsEmpty(environment.ScriptArguments);

            Assert.AreEqual(0, environment.InstallationCount);

            StringAssert.Contains(result.Error, "root");
        }

        /// <summary>
        /// Verifies embedded archive bytes and shell argument segments.
        /// </summary>
        [TestMethod]
        public async Task InstallationFlowPassesEmbeddedArchiveToShell()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                ActiveVersion             = ReadEmbeddedVersion(),
                ActivateAfterInstallation = true,
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.Installed, result.State);
            Assert.IsTrue(result.IsSuccess);
            Assert.AreEqual(1, environment.InstallationCount);

            var arguments = environment.ScriptArguments;

            Assert.IsTrue(arguments.Count > 3);

            Assert.AreEqual("-c", arguments[0]);

            StringAssert.Contains(arguments[1], "mktemp -d /run/");
            StringAssert.Contains(arguments[1], "umask 077");
            StringAssert.Contains(arguments[1], "scripts/install.sh");

            Assert.AreEqual("blacksharp-hardware", arguments[2]);

            var archiveArguments = arguments.Skip(3).ToArray();
            Assert.IsTrue(archiveArguments.All(argument => argument.Length <= 32 * 1024));

            using var embedded = typeof(LinuxDkmsDriverInstaller).Assembly.GetManifestResourceStream("BlackSharp.Kernel.Linux.zip");
            using var archive   = new MemoryStream();
            embedded.CopyTo(archive);

            CollectionAssert.AreEqual(archive.ToArray(), Convert.FromBase64String(string.Concat(archiveArguments)));
        }

        /// <summary>
        /// Verifies the status and output for both DKMS installer outcomes.
        /// </summary>
        [TestMethod]
        public async Task InstallationFlowReportsProcessSuccessAndFailure()
        {
            // Arrange
            var failedEnvironment = new TestLinuxDkmsEnvironment
            {
                InstallationExitCode = 7,
                InstallationOutput   = "installer output",
                InstallationError    = "installer error",
            };

            var version = ReadEmbeddedVersion();

            var installedEnvironment = new TestLinuxDkmsEnvironment
            {
                ActiveVersion             = version,
                ActivateAfterInstallation = true,
                InstallationOutput        = "installed",
            };

            // Act
            var failed    = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(failedEnvironment, CancellationToken.None);
            var installed = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(installedEnvironment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.Failed, failed.State);

            StringAssert.Contains(failed.Error, "7");
            StringAssert.Contains(failed.Output, "installer output");
            StringAssert.Contains(failed.Output, "installer error");

            Assert.AreEqual(LinuxDkmsInstallationState.Installed, installed.State);
            Assert.AreEqual("installed", installed.Output);
        }

        /// <summary>
        /// Verifies inactive, stale and exceptional post-installation outcomes.
        /// </summary>
        [TestMethod]
        public async Task InstallationFlowReportsInactiveStaleAndExceptionalOutcomes()
        {
            // Arrange
            var version = ReadEmbeddedVersion();
            var staleEnvironment = new TestLinuxDkmsEnvironment
            {
                Active                    = true,
                ActiveVersion             = version,
                ActivateAfterInstallation = true,
                HasOldDkmsVersion         = true,
            };

            // Act
            var inactive    = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(new TestLinuxDkmsEnvironment(), CancellationToken.None);
            var stale       = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(staleEnvironment, CancellationToken.None);
            var exceptional = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(
                new TestLinuxDkmsEnvironment { ThrowDuringInstallation = true },
                CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.Failed, inactive.State);
            Assert.AreEqual(LinuxDkmsInstallationState.Failed, stale.State);
            Assert.AreEqual(LinuxDkmsInstallationState.Failed, exceptional.State);

            StringAssert.Contains(exceptional.Error, "Simulated installation failure");
        }

        /// <summary>
        /// Verifies the concrete environment and process-result implementation through stable public boundaries.
        /// </summary>
        [TestMethod]
        public async Task ConcreteEnvironmentProvidesFileProcessAndPlatformServices()
        {
            var environment = new LinuxDkmsEnvironment();
            var filePath = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N") + ".txt");

            try
            {
                File.WriteAllText(filePath, "first" + Environment.NewLine + "second");

                Assert.IsTrue(environment.FileExists(filePath));

                Assert.AreEqual(2, environment.ReadAllLines(filePath).Length);

                StringAssert.Contains(environment.ReadAllText(filePath), "second");

                Assert.AreEqual(PlatformOperatingSystem.IsLinux(), environment.IsLinux());

                if (environment.IsLinux())
                {
                    _ = environment.IsElevated();
                }
                else
                {
                    Assert.ThrowsExactly<PlatformNotSupportedException>(() => environment.IsElevated());
                }

                var process = await environment.RunProcessAsync(
                    "dotnet",
                    new[] { "--version" },
                    null,
                    CancellationToken.None);

                Assert.AreEqual(0, process.ExitCode);

                Assert.IsFalse(string.IsNullOrWhiteSpace(process.StandardOutput));
                Assert.IsTrue(string.IsNullOrWhiteSpace(process.StandardError));

                Assert.AreEqual(process.StandardOutput, process.CombinedOutput);

                var combined = new LinuxProcessResult(1, "output", "error");

                Assert.AreEqual(1, combined.ExitCode);

                StringAssert.Contains(combined.CombinedOutput, "output");
                StringAssert.Contains(combined.CombinedOutput, "error");
            }
            finally
            {
                File.Delete(filePath);
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Reads the version from the embedded DKMS source archive.
        /// </summary>
        /// <returns>The version recorded in the archive.</returns>
        private static string ReadEmbeddedVersion()
        {
            using var stream = typeof(LinuxDkmsDriverInstaller).Assembly
                .GetManifestResourceStream("BlackSharp.Kernel.Linux.zip");

            using var archive = new ZipArchive(stream, ZipArchiveMode.Read);

            return LinuxDkmsDriverInstaller.ReadVersion(archive);
        }

        #endregion
    }
}
