// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Backends.Linux;
using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Tests.TestInfrastructure;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Tests.Backends.Linux
{
    /// <summary>
    /// Verifies native context dispatch, error propagation and protection against concurrent disposal.
    /// </summary>
    [TestClass]
    public sealed class LinuxNativeHardwareBackendTests
    {
        #region Public

        /// <summary>
        /// Verifies native context creation and version reads through the packaged Linux library.
        /// </summary>
        [TestMethod]
        public void PackagedLinuxLibraryCreatesAContextAndReturnsItsVersion()
        {
            // Arrange
            if (!PlatformOperatingSystem.IsLinux())
            {
                Assert.Inconclusive("Loading the packaged Linux library requires Linux.");
            }

            using var backend = LinuxNativeHardwareBackend.Open(new DriverOptions());

            // Act
            var succeeded = DriverAPI.TryGetVersion(backend, out _, out var failure);

            // Assert
            Assert.IsTrue(backend.IsAvailable);
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            // Act
            backend.Dispose();

            // Assert
            Assert.IsFalse(backend.IsAvailable);
        }

        /// <summary>
        /// Verifies that non-Legion requests use the same native context as Legion requests.
        /// </summary>
        [TestMethod]
        public void EveryRequestUsesTheOwnedNativeContext()
        {
            // Arrange
            using var calls = new LinuxNativeBackendTestContext();
            using var backend = calls.CreateBackend();

            // Act
            var ordinary = backend.TryControl(0U,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out var firstLength, out var firstError);

            var firstContext = calls.LastContext;

            var legion = backend.TryControl(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out var secondLength, out var secondError);

            // Assert
            Assert.IsTrue(ordinary);
            Assert.IsTrue(legion);
            Assert.IsTrue(backend.IsAvailable);

            Assert.AreEqual(calls.Address, firstContext);
            Assert.AreEqual(calls.Address, calls.LastContext);
            Assert.AreEqual(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL, calls.LastControlCode);
            Assert.AreEqual(40U, firstLength);
            Assert.AreEqual(40U, secondLength);
            Assert.AreEqual(0, firstError);
            Assert.AreEqual(0, secondError);
            Assert.AreEqual(2, calls.Calls);
            Assert.AreEqual(0, calls.DestroyCalls);

            // Act
            backend.Dispose();

            // Assert
            Assert.AreEqual(1, calls.DestroyCalls);
        }

        /// <summary>
        /// Verifies that unavailable backends reject both non-Legion requests and Legion requests.
        /// </summary>
        /// <param name="legionRequest">Whether the request uses the Legion operation code.</param>
        [TestMethod]
        [DataRow(false)]
        [DataRow(true)]
        public void InitializationFailureRejectsEveryRequest(bool legionRequest)
        {
            // Arrange
            using var calls = new LinuxNativeBackendTestContext();

            using var backend = new LinuxNativeHardwareBackend(
                new DriverOptions(), string.Empty, null, calls.Control, 13);

            var controlCode = legionRequest ? DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL : 0U;

            // Act
            var succeeded = backend.TryControl(controlCode,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out var length, out var error);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsFalse(backend.IsAvailable);

            Assert.AreEqual(0U, length);
            Assert.AreEqual(13, error);
            Assert.AreEqual(0, calls.Calls);
        }

        /// <summary>
        /// Verifies that a native failure preserves its response length with the per-call error code.
        /// </summary>
        [TestMethod]
        public void FailedRequestKeepsNativeErrorAndContext()
        {
            // Arrange
            using var calls = new LinuxNativeBackendTestContext { Result = 0, ReturnedBytes = 44, ErrorCode = 234 };
            using var backend = calls.CreateBackend();

            // Act
            var succeeded = backend.TryControl(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out var length, out var error);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsTrue(backend.IsAvailable);

            Assert.AreEqual(44U, length);
            Assert.AreEqual(234, error);
            Assert.AreEqual(0, calls.DestroyCalls);
        }

        /// <summary>
        /// Verifies that the native context remains usable after an invocation exception is reported as an I/O error.
        /// </summary>
        [TestMethod]
        public void InvocationExceptionLeavesTheContextAvailableForRetry()
        {
            // Arrange
            using var calls = new LinuxNativeBackendTestContext { ThrowOnControl = true };
            using var backend = calls.CreateBackend();

            // Act
            var failed = backend.TryControl(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out var failedLength, out var failedError);

            // Arrange
            calls.ThrowOnControl = false;

            // Act
            var retried = backend.TryControl(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out _, out _);

            // Assert
            Assert.IsFalse(failed);
            Assert.IsTrue(retried);

            Assert.AreEqual(0U, failedLength);
            Assert.AreEqual(5, failedError);
            Assert.AreEqual(2, calls.Calls);
            Assert.AreEqual(0, calls.DestroyCalls);

            // Act
            backend.Dispose();

            // Assert
            Assert.AreEqual(1, calls.DestroyCalls);
        }

        /// <summary>
        /// Verifies that disposal closes the context once and prevents later requests.
        /// </summary>
        [TestMethod]
        public void DisposeRejectsLaterRequestsAndClosesOnce()
        {
            // Arrange
            using var calls = new LinuxNativeBackendTestContext();
            var backend = calls.CreateBackend();

            // Act
            backend.Dispose();
            backend.Dispose();

            var succeeded = backend.TryControl(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out var length, out var error);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsFalse(backend.IsAvailable);

            Assert.AreEqual(0U, length);
            Assert.AreEqual(5, error);
            Assert.AreEqual(0, calls.Calls);
            Assert.AreEqual(1, calls.DestroyCalls);
        }

        /// <summary>
        /// Verifies that disposing one backend leaves the other context available.
        /// </summary>
        [TestMethod]
        public void BackendsHaveIndependentContextLifetimes()
        {
            // Arrange
            using var firstCalls = new LinuxNativeBackendTestContext(42);
            using var secondCalls = new LinuxNativeBackendTestContext(43);

            using var first = firstCalls.CreateBackend();
            using var second = secondCalls.CreateBackend();

            // Act
            first.Dispose();

            var succeeded = second.TryControl(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                IntPtr.Zero, 0, IntPtr.Zero, 0, out _, out _);

            // Assert
            Assert.IsTrue(succeeded);
            Assert.IsFalse(first.IsAvailable);
            Assert.IsTrue(second.IsAvailable);

            Assert.AreEqual(secondCalls.Address, secondCalls.LastContext);
            Assert.AreEqual(1, firstCalls.DestroyCalls);
            Assert.AreEqual(0, secondCalls.DestroyCalls);
        }

        /// <summary>
        /// Verifies that disposal retains the native context until all dispatcher calls have completed.
        /// </summary>
        /// <param name="requestCount">The number of simultaneously blocked native calls.</param>
        /// <returns>A task that completes after the request results have been checked.</returns>
        [TestMethod]
        [DataRow(1)]
        [DataRow(2)]
        public async Task DisposeRetainsTheContextForActiveRequests(int requestCount)
        {
            // Arrange
            using var calls = new LinuxNativeBackendTestContext(42, requestCount) { BlockControl = true };
            using var backend = calls.CreateBackend();
            var requests = new Task<bool>[requestCount];

            try
            {
                // Start each dispatcher call on its own thread so the completion gate does not exhaust the pool.
                for (int index = 0; index < requestCount; ++index)
                {
                    requests[index] = Task.Factory.StartNew(() => backend.TryControl(
                        DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                        IntPtr.Zero, 0, IntPtr.Zero, 0, out _, out _),
                        CancellationToken.None, TaskCreationOptions.LongRunning, TaskScheduler.Default);
                }

                Assert.IsTrue(calls.RequestsEntered.Wait(TimeSpan.FromSeconds(10)),
                    "The native requests must reach the completion gate.");

                // Act
                backend.Dispose();

                // Assert
                Assert.IsFalse(backend.IsAvailable);

                Assert.AreEqual(0, calls.DestroyCalls);

                // Act
                calls.ContinueControl.Set();
                var results = await Task.WhenAll(requests);

                // Assert
                Assert.IsTrue(results.All(result => result));

                Assert.AreEqual(requestCount, calls.Calls);
                Assert.AreEqual(1, calls.DestroyCalls);

                Assert.IsFalse(calls.DestroyedWhileActive);
            }
            finally
            {
                // Release blocked calls even when an earlier assertion fails.
                calls.ContinueControl.Set();

                await Task.WhenAll(requests.Where(request => request != null));
            }
        }

        #endregion
    }
}
