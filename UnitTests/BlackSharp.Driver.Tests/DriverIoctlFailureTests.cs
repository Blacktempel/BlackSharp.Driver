// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Tests.TestInfrastructure;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Checks IOCTL failure reporting with opt-in logging.
    /// </summary>
    [TestClass]
    public sealed class DriverIoctlFailureTests
    {
        #region Public

        /// <summary>
        /// Verifies that failed control requests are not logged unless explicitly enabled.
        /// </summary>
        [TestMethod]
        [DoNotParallelize]
        public void IoctlFailureLoggingRequiresExplicitOptIn()
        {
            // Arrange
            var directory = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));

            try
            {
                DriverLog.ConfigureFilePath(Path.Combine(directory, DriverLog.LogFileName));
                DriverLog.IoctlLoggingEnabled = false;

                using var backend = new FailingBackend();
                using var device  = new DriverDevice(backend);

                // Act
                var succeeded = backend.TryControlObserved(0xDEADBEEF, IntPtr.Zero, 4, IntPtr.Zero, 8, out _, out _, out var failure);

                // Assert
                Assert.IsFalse(succeeded);
                Assert.IsTrue(failure.HasValue);

                Assert.AreEqual(failure, device.LastIoctlFailure);

                Assert.IsFalse(File.Exists(DriverLog.IoctlLogger.FilePath));
            }
            finally
            {
                DriverLog.IoctlLoggingEnabled = false;
                DriverLog.ConfigureFilePath(null);

                if (Directory.Exists(directory))
                {
                    Directory.Delete(directory, true);
                }
            }
        }

        /// <summary>
        /// Verifies that the caller receives native failure details and repeated failures produce separate log entries.
        /// The test also checks the logger's default limits.
        /// </summary>
        [TestMethod]
        [DoNotParallelize]
        public void NativeFailuresRemainAvailableAndAreNotAggregated()
        {
            // Arrange
            var directory = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));
            var driverPath = Path.Combine(directory, DriverLog.LogFileName);

            try
            {
                DriverLog.ConfigureFilePath(driverPath);
                DriverLog.IoctlLoggingEnabled = true;

                using var backend = new FailingBackend();
                using var device  = new DriverDevice(backend);

                // Act
                var firstResult  = backend.TryControlObserved(0xDEADBEEF, IntPtr.Zero, 4, IntPtr.Zero, 8, out var firstBytes, out var firstError, out var firstFailure);
                var secondResult = backend.TryControlObserved(0xDEADBEEF, IntPtr.Zero, 4, IntPtr.Zero, 8, out _, out _, out _);

                var recordedFailure = device.LastIoctlFailure;

                // Assert
                Assert.IsFalse(firstResult);
                Assert.IsFalse(secondResult);

                Assert.AreEqual(3u, firstBytes);
                Assert.AreEqual(234, firstError);

                Assert.IsTrue(firstFailure.HasValue);

                Assert.AreEqual(0xDEADBEEFu, firstFailure.Value.ControlCode);
                Assert.AreEqual(234, firstFailure.Value.NativeErrorCode);
                Assert.IsFalse(firstFailure.Value.IsAccessMutexTimeout);
                Assert.AreEqual(4u, firstFailure.Value.InputBufferSize);
                Assert.AreEqual(8u, firstFailure.Value.OutputBufferSize);
                Assert.AreEqual(3u, firstFailure.Value.BytesReturned);
                Assert.AreEqual(firstFailure, recordedFailure);
                Assert.AreEqual(5L * 1024 * 1024, DriverLog.IoctlLogger.MaximumFileSizeBytes);
                Assert.AreEqual(3, DriverLog.IoctlLogger.RetainedFileCount);

                var lines = File.ReadAllLines(DriverLog.IoctlLogger.FilePath);

                Assert.AreEqual(2, lines.Length);

                StringAssert.Contains(lines[0], "ControlCode=0xDEADBEEF");
                StringAssert.Contains(lines[0], "NativeErrorCode=234");

                Assert.AreEqual(lines[0].Substring(lines[0].IndexOf("Reason=", StringComparison.Ordinal)),
                                lines[1].Substring(lines[1].IndexOf("Reason=", StringComparison.Ordinal)));

                // Act
                backend.Succeed = true;
                var success = backend.TryControlObserved(0xDEADBEEF, IntPtr.Zero, 0, IntPtr.Zero, 0, out _, out _, out var successFailure);

                // Assert
                Assert.IsTrue(success);
                Assert.IsFalse(successFailure.HasValue);
                Assert.IsFalse(device.LastIoctlFailure.HasValue);
            }
            finally
            {
                DriverLog.IoctlLoggingEnabled = false;
                DriverLog.ConfigureFilePath(null);

                if (Directory.Exists(directory))
                {
                    Directory.Delete(directory, true);
                }
            }
        }

        /// <summary>
        /// Verifies a short response remains diagnosable even when the native transport reports success.
        /// </summary>
        [TestMethod]
        [DoNotParallelize]
        public void ShortDriverResponseIsReportedAsInvalidIoctlResponse()
        {
            // Arrange
            var directory = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N"));

            try
            {
                DriverLog.ConfigureFilePath(Path.Combine(directory, DriverLog.LogFileName));
                DriverLog.IoctlLoggingEnabled = true;

                using var backend = new FailingBackend { Succeed = true };
                using var device  = new DriverDevice(backend);

                // Act
                var succeeded = device.TryReadHardwareAccessValue(
                    DriverHardwareAccessSpace.IoPort,
                    0x80,
                    0,
                    1,
                    out _,
                    out var failure);

                // Assert
                Assert.IsFalse(succeeded);
                Assert.IsTrue(failure.HasValue);
                Assert.IsTrue(failure.Value.IsInvalidResponse);
                Assert.IsFalse(failure.Value.IsAccessMutexTimeout);

                Assert.AreEqual(0, failure.Value.NativeErrorCode);
                Assert.AreEqual(0u, failure.Value.BytesReturned);

                StringAssert.Contains(File.ReadAllText(DriverLog.IoctlLogger.FilePath), "Reason=InvalidResponse");
            }
            finally
            {
                DriverLog.IoctlLoggingEnabled = false;
                DriverLog.ConfigureFilePath(null);

                if (Directory.Exists(directory))
                {
                    Directory.Delete(directory, true);
                }
            }
        }

        /// <summary>
        /// Verifies that both public facades return the native error from the same failed request.
        /// </summary>
        [TestMethod]
        public void PublicTryMethodsReturnNativeIoctlFailurePerCall()
        {
            // Arrange
            using var backend = new FailingBackend();
            using var device  = new DriverDevice(backend);

            // Act
            var firstSucceeded = device.TryReadHardwareAccessValue(
                DriverHardwareAccessSpace.IoPort,
                0x80,
                0,
                1,
                out _,
                out var deviceFailure);

            var secondSucceeded = BlackSharp.Driver.API.DriverAPI.TryReadHardwareAccessValue(
                backend,
                DriverHardwareAccessSpace.IoPort,
                0x81,
                0,
                1,
                out _,
                out var apiFailure);

            // Assert
            Assert.IsFalse(firstSucceeded);
            Assert.IsFalse(secondSucceeded);
            Assert.IsTrue(deviceFailure.HasValue);
            Assert.IsTrue(apiFailure.HasValue);

            Assert.AreEqual(234, deviceFailure.Value.NativeErrorCode);
            Assert.AreEqual(234, apiFailure.Value.NativeErrorCode);
            Assert.AreEqual(deviceFailure.Value.ControlCode, apiFailure.Value.ControlCode);
            Assert.AreEqual(3u, deviceFailure.Value.BytesReturned);

            // Act
            var invalidInputSucceeded = device.TryReadAcpiThermalZoneTemperature(
                string.Empty,
                out _,
                out var invalidInputFailure);

            // Assert
            Assert.IsFalse(invalidInputSucceeded);
            Assert.IsFalse(invalidInputFailure.HasValue);
        }

        /// <summary>
        /// Verifies that typed CPU, GPU, EC, SMBus, SMI and network calls return their own transport failures.
        /// </summary>
        [TestMethod]
        public void TypedIoctlFacadesReturnFailureToTheirCallers()
        {
            // Arrange
            using var backend = new FailingBackend();
            using var device  = new DriverDevice(backend);
            var transfer      = SMBusTransferPacket.Create();

            // Act
            var cpu     = device.TryReadIntelPchTemperature(out _, out var cpuFailure);
            var gpu     = device.TryReadNvidiaGpuThermalRegisters(0, 0, 0, 0, out _, out var gpuFailure);
            var ec      = device.TryReadEmbeddedControllerMmioValue(EmbeddedControllerMmioReadKind.IntelPciBar, 0, 1, out _, out var ecFailure);
            var smbus   = device.TryReadSMBus(ref transfer, out var smbusError, out var smbusFailure);
            var smi     = device.TryExecuteSmiCall((ushort)1, 0, out _, out var smiFailure);
            var network = device.TryReadAquantiaTemperature(0, out _, out var networkFailure);

            // Assert
            Assert.IsFalse(cpu);
            Assert.IsFalse(gpu);
            Assert.IsFalse(ec);
            Assert.IsFalse(smbus);
            Assert.IsFalse(smi);
            Assert.IsFalse(network);

            Assert.AreEqual(234, smbusError);
            Assert.AreEqual(234, cpuFailure?.NativeErrorCode);
            Assert.AreEqual(234, gpuFailure?.NativeErrorCode);
            Assert.AreEqual(234, ecFailure?.NativeErrorCode);
            Assert.AreEqual(234, smbusFailure?.NativeErrorCode);
            Assert.AreEqual(234, smiFailure?.NativeErrorCode);
            Assert.AreEqual(234, networkFailure?.NativeErrorCode);
        }

        /// <summary>
        /// Verifies that both driver APIs return the same details for the failed thermtrip request.
        /// </summary>
        [TestMethod]
        public void CpuDriverMethodsExposeTheirIoctlFailure()
        {
            // Arrange
            using var backend = new FailingBackend();
            using var device  = new DriverDevice(backend);

            // Act
            var apiSucceeded       = DriverAPI.TryReadAmdLegacyThermtrip(backend, 1, 2, out _, out var apiFailure);
            var deviceSucceeded    = device.TryReadAmdLegacyThermtrip(1, 2, out _, out var deviceFailure);
            var versionSucceeded   = device.TryGetVersion(out _, out var versionFailure);
            var detectionSucceeded = device.TryDetectMainboardChips(out _, out var detectionFailure);

            // Assert
            Assert.IsFalse(apiSucceeded);
            Assert.IsFalse(deviceSucceeded);

            Assert.AreEqual(234, apiFailure?.NativeErrorCode);
            Assert.AreEqual(3u, apiFailure?.BytesReturned);
            Assert.AreEqual(apiFailure?.ControlCode, deviceFailure?.ControlCode);
            Assert.AreEqual(234, deviceFailure?.NativeErrorCode);

            Assert.IsFalse(versionSucceeded);
            Assert.IsFalse(detectionSucceeded);

            Assert.AreEqual(234, versionFailure?.NativeErrorCode);
            Assert.AreEqual(234, detectionFailure?.NativeErrorCode);
        }

        /// <summary>
        /// Checks that a short version reply is reported as an invalid response.
        /// </summary>
        [TestMethod]
        public void TryDriverMethodExposesInvalidResponseFailure()
        {
            // Arrange
            using var backend = new FailingBackend { Succeed = true };
            using var device  = new DriverDevice(backend);

            // Act
            var succeeded = device.TryGetVersion(out _, out var failure);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsTrue(failure?.IsInvalidResponse);

            Assert.AreEqual(0, failure?.NativeErrorCode);
            Assert.AreEqual(0u, failure?.BytesReturned);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Simulates a native failure with a returned size and error code.
        /// </summary>
        private sealed class FailingBackend : SimulatedHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => string.Empty;

            /// <summary>
            /// Gets or sets whether the next control request succeeds.
            /// </summary>
            public bool Succeed { get; set; }

            #endregion

            #region Public

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            /// <inheritdoc/>
            public override bool TryControl(
                uint controlCode,
                IntPtr inputBuffer,
                uint inputBufferSize,
                IntPtr outputBuffer,
                uint outputBufferSize,
                out uint bytesReturned,
                out int errorCode)
            {
                bytesReturned = Succeed ? 0u : 3u;
                errorCode     = Succeed ? 0 : 234;

                return Succeed;
            }

            #endregion
        }

        #endregion
    }
}
