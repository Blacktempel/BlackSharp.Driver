// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Services.Linux;
using BlackSharp.Driver.Tests.TestInfrastructure;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies DKMS removal through a simulated operating-system environment.
    /// </summary>
    [TestClass]
    public sealed class LinuxDkmsUninstallerFlowTests
    {
        #region Public

        /// <summary>
        /// Verifies environment validation, platform validation and cancellation.
        /// </summary>
        [TestMethod]
        public async Task UninstallationRejectsInvalidEnvironmentPlatformAndCancellation()
        {
            // Arrange
            var environment            = new TestLinuxDkmsEnvironment();
            var unsupportedEnvironment = new TestLinuxDkmsEnvironment { Linux = false };

            using var cancellation = new CancellationTokenSource();
            cancellation.Cancel();

            // Act
            var invalidEnvironment  = LinuxDkmsDriverInstaller.UninstallCoreAsync(null, CancellationToken.None);
            var unsupportedPlatform = LinuxDkmsDriverInstaller.UninstallCoreAsync(unsupportedEnvironment, CancellationToken.None);
            var canceled            = LinuxDkmsDriverInstaller.UninstallCoreAsync(environment, cancellation.Token);

            // Assert
            await Assert.ThrowsExactlyAsync<ArgumentNullException        >(() => invalidEnvironment);
            await Assert.ThrowsExactlyAsync<PlatformNotSupportedException>(() => unsupportedPlatform);
            await Assert.ThrowsExactlyAsync<OperationCanceledException   >(() => canceled);

            Assert.AreEqual(0, environment.UninstallationCount);

            if (!PlatformOperatingSystem.IsLinux())
            {
                await Assert.ThrowsExactlyAsync<PlatformNotSupportedException>(() =>
                    LinuxDkmsDriverInstaller.UninstallAsync(CancellationToken.None));
            }
        }

        /// <summary>
        /// Verifies root-driven removal using the embedded uninstaller.
        /// </summary>
        [TestMethod]
        public async Task UninstallationRunsDirectlyAndVerifiesRemoval()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                Active                        = true,
                HasStartupConfiguration       = true,
                DeactivateAfterUninstallation = true,
                OperatingSystemRelease        = null,
                HasKernelHeaders              = false,
                UninstallationOutput          = "removed",
            };

            environment.AvailableCommands.Clear();

            // Act
            var result = await LinuxDkmsDriverInstaller.UninstallCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsUninstallationState.Uninstalled, result.State);

            Assert.IsTrue(result.IsSuccess);

            Assert.AreEqual("removed", result.Output);
            Assert.AreEqual(string.Empty, result.Error);

            Assert.IsFalse(environment.Active);
            Assert.IsFalse(environment.HasDkmsRegistration);
        }

        /// <summary>
        /// Verifies successful idempotent removal of an absent driver.
        /// </summary>
        [TestMethod]
        public async Task UninstallationSucceedsWhenNothingIsInstalled()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                HasDkmsRegistration = false,
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.UninstallCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsUninstallationState.Uninstalled, result.State);
            Assert.IsTrue(result.IsSuccess);
        }

        /// <summary>
        /// Verifies that the embedded uninstaller is delivered to the shell as an inline program.
        /// </summary>
        [TestMethod]
        public async Task UninstallationPassesEmbeddedScriptToShell()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                Active                         = true,
                HasStartupConfiguration        = true,
                DeactivateAfterUninstallation = true,
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.UninstallCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsUninstallationState.Uninstalled, result.State);
            Assert.IsTrue(result.IsSuccess);
            Assert.AreEqual(1, environment.UninstallationCount);

            var arguments = environment.ScriptArguments;

            Assert.HasCount(3, arguments);

            Assert.AreEqual("-c", arguments[0]);

            StringAssert.Contains(arguments[1], "dkms remove");
            StringAssert.Contains(arguments[1], "PATH=/usr/sbin:/usr/bin:/sbin:/bin");

            Assert.AreEqual("blacksharp-hardware", arguments[2]);
        }

        /// <summary>
        /// Verifies that a non-root process cannot run the uninstaller.
        /// </summary>
        [TestMethod]
        public async Task UninstallationRequiresRoot()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                Active                  = true,
                HasStartupConfiguration = true,
                Elevated                = false,
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.UninstallCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsUninstallationState.RequiresRoot, result.State);

            Assert.IsFalse(result.IsSuccess);

            StringAssert.Contains(result.Error, "root");

            Assert.IsEmpty(environment.ScriptArguments);

            Assert.AreEqual(0, environment.UninstallationCount);
            Assert.AreEqual(0, environment.DkmsStatusCount);

            Assert.IsTrue(environment.Active);
            Assert.IsTrue(environment.HasStartupConfiguration);
        }

        /// <summary>
        /// Verifies that a failed uninstaller exit returns its exit status and captured output.
        /// </summary>
        [TestMethod]
        public async Task UninstallationReportsProcessFailure()
        {
            // Arrange
            var environment = new TestLinuxDkmsEnvironment
            {
                UninstallationExitCode = 7,
                UninstallationOutput   = "uninstaller output",
                UninstallationError    = "uninstaller error",
            };

            // Act
            var result = await LinuxDkmsDriverInstaller.UninstallCoreAsync(environment, CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsUninstallationState.Failed, result.State);

            StringAssert.Contains(result.Error, "7");
            StringAssert.Contains(result.Output, "uninstaller output");
            StringAssert.Contains(result.Output, "uninstaller error");
        }

        /// <summary>
        /// Verifies complete-removal checks after a successful process exit.
        /// </summary>
        [TestMethod]
        public async Task UninstallationRejectsRemainingArtifactsAndProcessExceptions()
        {
            // Arrange
            var loadedModule = new TestLinuxDkmsEnvironment { Active = true };
            var registeredPackage = new TestLinuxDkmsEnvironment();

            var startupConfiguration = new TestLinuxDkmsEnvironment
            {
                HasDkmsRegistration     = false,
                HasStartupConfiguration = true,
            };

            var exception = new TestLinuxDkmsEnvironment { ThrowDuringUninstallation = true };

            // Act
            var loadedResult        = await LinuxDkmsDriverInstaller.UninstallCoreAsync(loadedModule        , CancellationToken.None);
            var registeredResult    = await LinuxDkmsDriverInstaller.UninstallCoreAsync(registeredPackage   , CancellationToken.None);
            var configurationResult = await LinuxDkmsDriverInstaller.UninstallCoreAsync(startupConfiguration, CancellationToken.None);
            var exceptionResult     = await LinuxDkmsDriverInstaller.UninstallCoreAsync(exception           , CancellationToken.None);

            // Assert
            Assert.AreEqual(LinuxDkmsUninstallationState.Failed, loadedResult.State);
            Assert.AreEqual(LinuxDkmsUninstallationState.Failed, registeredResult.State);
            Assert.AreEqual(LinuxDkmsUninstallationState.Failed, configurationResult.State);
            Assert.AreEqual(LinuxDkmsUninstallationState.Failed, exceptionResult.State);

            StringAssert.Contains(exceptionResult.Error, "Simulated uninstallation failure");

            Assert.IsFalse(exceptionResult.IsSuccess);
        }

        #endregion
    }
}
