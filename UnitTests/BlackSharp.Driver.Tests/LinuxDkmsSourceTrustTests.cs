// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Services.Linux;
using BlackSharp.Driver.Tests.TestInfrastructure;
using System.IO.Compression;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies that the Linux DKMS source trust service correctly validates the integrity of the driver source code.
    /// </summary>
    [TestClass]
    public sealed class LinuxDkmsSourceTrustTests
    {
        #region Public

        /// <summary>
        /// Verifies that unsafe sources are rejected before installation.
        /// </summary>
        /// <param name="active">Whether the simulated current-version modules are already active.</param>
        /// <returns>A task that completes when the rejection and absence of privileged work have been verified.</returns>
        [TestMethod]
        [DataRow(true)]
        [DataRow(false)]
        public async Task InstallationRejectsUnsafeSourcesWithoutRepairOrDkmsProbe(bool active)
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                Active        = active,
                ActiveVersion = ReadEmbeddedVersion(),
                SourceTrusted = false,
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(
                environment,
                CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.Failed, result.State);
            Assert.AreEqual(0, environment.InstallationCount, "Unsafe sources must never trigger automatic repair.");
            Assert.AreEqual(0, environment.DkmsStatusCount, "DKMS must never execute mutable package configuration.");

            Assert.IsFalse(environment.SourceTrusted, "Source permissions must remain unchanged after rejection.");

            StringAssert.Contains(result.Error, "Remove unsafe sources explicitly");
        }

        /// <summary>
        /// Verifies that the DKMS source trust service correctly validates the integrity of the driver source code.
        /// </summary>
        /// <returns>A task that completes when the uninstallation rejection has been verified.</returns>
        [TestMethod]
        public async Task UninstallRejectsUnsafeSourcesBeforeRunningItsScript()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                SourceTrusted = false,
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.UninstallCoreAsync(
                environment,
                CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsUninstallationState.Failed, result.State);
            Assert.AreEqual(0, environment.UninstallationCount);
            Assert.AreEqual(0, environment.DkmsStatusCount);

            StringAssert.Contains(result.Error, "Remove unsafe sources explicitly");
        }

        /// <summary>
        /// Verifies that an untrusted source tree produced by the installer prevents the post-installation DKMS query.
        /// </summary>
        /// <returns>A task that completes when the post-installation source validation has been verified.</returns>
        [TestMethod]
        public async Task InstallationRejectsUnprotectedOutputBeforeItsDkmsProbe()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                ActiveVersion                           = ReadEmbeddedVersion(),
                ActivateAfterInstallation               = true,
                CreateUntrustedSourcesAfterInstallation = true,
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.EnsureInstalledCoreAsync(
                environment,
                CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsInstallationState.Failed, result.State);
            Assert.AreEqual(1, environment.InstallationCount);
            Assert.AreEqual(0, environment.DkmsStatusCount);
        }

        #endregion

        #region Private

        /// <summary>
        /// Reads the version of the embedded source package.
        /// </summary>
        /// <returns>The numeric source-package version embedded in the driver assembly.</returns>
        private static string ReadEmbeddedVersion()
        {
            using var resource = typeof(LinuxDkmsDriverInstaller).Assembly
                .GetManifestResourceStream("BlackSharp.Kernel.Linux.zip");

            using var archive = new ZipArchive(resource, ZipArchiveMode.Read);

            return LinuxDkmsDriverInstaller.ReadVersion(archive);
        }

        #endregion
    }
}
