// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Windows.Mutexes;
using BlackSharp.Driver.API;
using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Synchronization;
using LinuxErrorCodes = BlackSharp.Core.Interop.Linux.LinuxErrorCodes;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;
using Win32ErrorCodes = BlackSharp.Core.Interop.Windows.Win32ErrorCodes;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Tests the behavior of the driver when the shared hardware mutex is not acquired within its configured timeout.
    /// </summary>
    [TestClass]
    public sealed class DriverMutexTimeoutTests
    {
        #region Public

        /// <summary>
        /// Verifies the lock selected for each tested hardware address space.
        /// </summary>
        [TestMethod]
        public void HardwareAddressSpacesSelectTheirSharedLock()
        {
            // Act
            var portLock           = DriverHardwareAccessMutexes.GetAddressSpaceLock(DriverHardwareAccessSpace.IoPort          );
            var indexedPortLock    = DriverHardwareAccessMutexes.GetAddressSpaceLock(DriverHardwareAccessSpace.IndexedIoPort   );
            var smiLock            = DriverHardwareAccessMutexes.GetAddressSpaceLock(DriverHardwareAccessSpace.SmiCall         );
            var pciLock            = DriverHardwareAccessMutexes.GetAddressSpaceLock(DriverHardwareAccessSpace.PciConfiguration);
            var physicalMemoryLock = DriverHardwareAccessMutexes.GetAddressSpaceLock(DriverHardwareAccessSpace.PhysicalMemory  );

            // Assert
            Assert.AreEqual<HardwareAccessLock?>(HardwareAccessLock.IsaBus, portLock       );
            Assert.AreEqual<HardwareAccessLock?>(HardwareAccessLock.IsaBus, indexedPortLock);
            Assert.AreEqual<HardwareAccessLock?>(HardwareAccessLock.IsaBus, smiLock        );
            Assert.AreEqual<HardwareAccessLock?>(HardwareAccessLock.Pci   , pciLock        );

            Assert.IsNull(physicalMemoryLock);
        }

        /// <summary>
        /// Verifies that failed mutex acquisition produces an observable I/O timeout.
        /// </summary>
        /// <param name="operation">The hardware API operation that must fail before reaching the backend.</param>
        [TestMethod]
        [DataRow("CPU")]
        [DataRow("GPU")]
        [DataRow("Mainboard")]
        [DataRow("RawIO")]
        [DataRow("SMBusRead")]
        [DataRow("SMBusIdentify")]
        [DataRow("SMBusActivate")]
        public void ContendedHardwareRequestsReturnAnObservableTimeout(string operation)
        {
            // Arrange
            var accessLock = operation switch
            {
                "CPU" => HardwareAccessLock.CPU,
                "GPU" => HardwareAccessLock.Pci,
                "Mainboard" or "RawIO" => HardwareAccessLock.IsaBus,
                "SMBusRead" or "SMBusIdentify" or "SMBusActivate" => HardwareAccessLock.SMBus,
                _ => throw new ArgumentOutOfRangeException(nameof(operation)),
            };

            // Use a fresh name so other test hosts and hardware monitors cannot hold this tests mutex.
            using var mutex   = new WorldMutex($"BlackSharp.Driver.Tests.{Guid.NewGuid():N}");
            using var backend = new NoHardwareBackend(mutex, accessLock);
            using var ready   = new ManualResetEventSlim();
            using var release = new ManualResetEventSlim();

            bool acquired           = false;
            Exception threadFailure = null;

            var holder = new Thread(() =>
            {
                try
                {
                    acquired = mutex.Lock(1000);

                    if (!acquired)
                    {
                        ready.Set();

                        return;
                    }

                    try
                    {
                        ready.Set();
                        release.Wait();
                    }
                    finally
                    {
                        mutex.Unlock();
                    }
                }
                catch (Exception exception)
                {
                    threadFailure = exception;

                    ready.Set();
                }
            })
            {
                IsBackground = true,
            };

            holder.Start();

            try
            {
                // Verify the contention fixture before exercising the hardware API.
                Assert.IsTrue(ready.Wait(TimeSpan.FromSeconds(10)), "The mutex holder did not become ready.");

                Assert.IsNull(threadFailure);

                Assert.IsTrue(acquired, "The fixture must acquire its test mutex.");

                AssertTimeout(operation, backend);
            }
            finally
            {
                // Cleanup
                release.Set();

                Assert.IsTrue(holder.Join(TimeSpan.FromSeconds(10)), "The mutex holder did not exit.");
            }

            // Assert
            Assert.IsNull(threadFailure);
        }

        #endregion

        #region Private

        /// <summary>
        /// Checks the timeout result and verifies that the operation made no native request.
        /// </summary>
        /// <param name="operation">The hardware API operation to invoke.</param>
        /// <param name="backend">The backend that records native requests.</param>
        private static void AssertTimeout(string operation, NoHardwareBackend backend)
        {
            // Act
            var succeeded = Execute(operation, backend, out var failure, out var lastError);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsFalse(backend.WasCalled, "A timed-out lock must never fall through to hardware access.");
            Assert.IsTrue(failure.HasValue);

            var expectedError = PlatformOperatingSystem.IsWindows() ? Win32ErrorCodes.Timeout : LinuxErrorCodes.TimedOut;

            Assert.AreEqual(expectedError, failure.Value.NativeErrorCode);
            Assert.IsTrue(failure.Value.IsAccessMutexTimeout);
            Assert.IsFalse(failure.Value.IsInvalidResponse);

            if (lastError.HasValue)
            {
                Assert.AreEqual<int?>(expectedError, lastError);
            }

            Assert.AreEqual(failure, backend.LastIoctlFailure);
        }

        /// <summary>
        /// Invokes the hardware API selected by a contention test.
        /// </summary>
        /// <param name="operation">The name of the hardware API operation.</param>
        /// <param name="backend">The backend that must not receive a native request.</param>
        /// <param name="failure">Receives the observable timeout failure.</param>
        /// <param name="lastError">Receives the native error code for SMBus reads, or <see langword="null"/> for other requests.</param>
        /// <returns><see langword="true"/> when the selected hardware operation succeeds.</returns>
        /// <exception cref="ArgumentOutOfRangeException">The operation name is not supported by this test.</exception>
        private static bool Execute(string operation, NativeHardwareBackend backend, out DriverIoctlFailure? failure, out int? lastError)
        {
            lastError = null;

            switch (operation)
            {
                case "CPU":
                {
                    return DriverAPI.TryReadIntelPchTemperature(backend, out _, out failure);
                }
                case "GPU":
                {
                    return DriverAPI.TryReadNvidiaGpuThermalRegisters(backend, 0, 0, 0, 0, out _, out failure);
                }
                case "Mainboard":
                {
                    return DriverAPI.TryDetectMainboardChips(backend, out _, out failure);
                }
                case "RawIO":
                {
                    return DriverAPI.TryReadHardwareAccessValue(
                        backend,
                        DriverHardwareAccessSpace.IoPort,
                        0x80,
                        0,
                        1,
                        out _,
                        out failure);
                }
                case "SMBusIdentify":
                {
                    return DriverAPI.TryGetSMBusIdentificationResults(backend, out _, out failure);
                }
                case "SMBusRead":
                {
                    var packet    = new SMBusTransferPacket();
                    var succeeded = DriverAPI.TryReadSMBus(backend, ref packet, out var nativeError, out failure);

                    lastError = nativeError;

                    return succeeded;
                }
                case "SMBusActivate":
                {
                    return DriverAPI.TryActivateExperimentalSMBusControllers(backend, out failure);
                }
                default:
                {
                    throw new ArgumentOutOfRangeException(nameof(operation));
                }
            }
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// A backend that does not perform any hardware access, but records whether it was called.
        /// </summary>
        private sealed class NoHardwareBackend : NativeHardwareBackend
        {
            #region Constructor

            /// <summary>
            /// Initializes a backend that acquires a test-local mutex.
            /// </summary>
            /// <param name="mutex">The mutex shared with the holder thread.</param>
            /// <param name="expectedAccessLock">The lock domain expected for the request.</param>
            public NoHardwareBackend(WorldMutex mutex, HardwareAccessLock expectedAccessLock)
            {
                _mutex              = mutex;
                _expectedAccessLock = expectedAccessLock;
            }

            #endregion

            #region Fields

            /// <summary>
            /// The mutex shared with the holder thread.
            /// </summary>
            private readonly WorldMutex _mutex;

            /// <summary>
            /// The lock domain expected for the request.
            /// </summary>
            private readonly HardwareAccessLock _expectedAccessLock;

            #endregion

            #region Properties

            /// <summary>
            /// Gets whether a hardware request reached the backend despite mutex contention.
            /// </summary>
            public bool WasCalled { get; private set; }

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => string.Empty;

            #endregion

            #region Public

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
                WasCalled     = true;

                bytesReturned = 0;
                errorCode     = 0;

                throw new AssertFailedException("No native request is expected while the access mutex is held.");
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            #endregion

            #region Internal

            /// <inheritdoc/>
            internal override IDisposable AcquireHardwareAccess(HardwareAccessLock accessLock)
            {
                Assert.AreEqual(_expectedAccessLock, accessLock);

                var guard = new WorldMutexGuard(_mutex);

                if (guard.IsLockAcquired)
                {
                    return guard;
                }

                guard.Dispose();

                throw new TimeoutException("The test mutex could not be acquired within its configured timeout.");
            }

            #endregion
        }

        #endregion
    }
}
