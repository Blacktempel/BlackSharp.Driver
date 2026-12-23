// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Windows.Enums;
using BlackSharp.Core.Interop.Windows.Native;
using BlackSharp.Core.Logging;
using BlackSharp.Core.Security.Cryptography;
using BlackSharp.Core.Utilities;
using BlackSharp.Driver.API;
using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Integrity;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Resources;
using BlackSharp.Driver.Synchronization;
using BlackSharp.Driver.Tests.TestInfrastructure;
using Microsoft.Win32.SafeHandles;
using System.Runtime.InteropServices;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;
using Win32ErrorCodes = BlackSharp.Core.Interop.Windows.Win32ErrorCodes;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies the behavior of driver core.
    /// </summary>
    [TestClass]
    public sealed class DriverCoreTests
    {
        #region Public

        /// <summary>
        /// Verifies that options expose expected defaults.
        /// </summary>
        [TestMethod]
        public void OptionsExposeExpectedDefaults()
        {
            // Arrange
            var options = new DriverOptions();

            // Act and assert
            Assert.AreEqual("HAWK"                       , options.ServiceName           );
            Assert.AreEqual("HAWK"                       , options.DisplayName           );
            Assert.AreEqual(@"\\?\GLOBALROOT\Device\HAWK", options.DevicePath            );
            Assert.AreEqual("HAWK.sys"                   , options.DriverFileName        );
            Assert.AreEqual("HAWK.sys.gz"                , options.DriverResourceFileName);

            Assert.IsTrue(options.StopServiceOnDispose);
            Assert.IsTrue(options.DeleteExtractedDriverOnDispose);
            Assert.IsTrue(options.DeleteServiceOnDispose);

            if (PlatformOperatingSystem.IsWindows())
            {
                Assert.AreEqual(EmbeddedDriverIntegrity.HASH_HEX_LENGTH, options.ExpectedDriverHash.Length);

                Assert.IsTrue(options.ExpectedDriverHash.All(character =>
                    character >= '0' && character <= '9'
                 || character >= 'A' && character <= 'F'));
            }
            else
            {
                Assert.IsTrue(string.IsNullOrEmpty(options.ExpectedDriverHash));
            }

            Assert.AreEqual("libBlackSharp.NativeHardware.so"   , options.LinuxLibraryFileName        );
            Assert.AreEqual("libBlackSharp.NativeHardware.so.gz", options.LinuxLibraryResourceFileName);

            Assert.IsTrue(options.DeleteExtractedLinuxLibraryOnDispose);
            Assert.IsTrue(string.IsNullOrEmpty(options.ExpectedLinuxLibraryHash));
        }

        /// <summary>
        /// Verifies that expected driver hash matches embedded driver.
        /// </summary>
        [TestMethod]
        public void ExpectedDriverHashMatchesEmbeddedDriver()
        {
            // Arrange
            if (!PlatformOperatingSystem.IsWindows())
            {
                return;
            }

            var options = new DriverOptions();

            // Act
            using var embeddedDriver = ResourceFileExtractor.GetResourceFileGZipStream(options.DriverResourceFileName);

            using var sha3 = new SHA3_512();

            // Assert
            Assert.IsNotNull(embeddedDriver);

            var actualHash = StringUtilities.ToHexString(sha3.ComputeHash(embeddedDriver));

            Assert.AreEqual(options.ExpectedDriverHash, actualHash, true);
        }

        /// <summary>
        /// Verifies that the embedded Linux backend can be decompressed to a nonempty payload.
        /// </summary>
        [TestMethod]
        public void EmbeddedLinuxNativeBackendIsAvailable()
        {
            // Arrange
            if (!PlatformOperatingSystem.IsLinux())
            {
                return;
            }

            var options = new DriverOptions();

            using var embeddedLibrary = ResourceFileExtractor.GetResourceFileGZipStream(
                options.LinuxLibraryResourceFileName);

            // Act and assert
            using var extractedLibrary = new MemoryStream();

            Assert.IsNotNull(embeddedLibrary);

            embeddedLibrary.CopyTo(extractedLibrary);

            Assert.IsTrue(extractedLibrary.Length > 0);
        }

        /// <summary>
        /// Verifies that driver integrity validation accepts only matching hashes.
        /// </summary>
        [TestMethod]
        public void DriverIntegrityValidationAcceptsOnlyMatchingHashes()
        {
            // Act
            var filePath = Path.Combine(Path.GetTempPath(), Guid.NewGuid() + ".sys");

            // Assert
            try
            {
                File.WriteAllText(filePath, "synthetic HAWK driver");

                string expectedHash;

                using (var stream = File.OpenRead(filePath))
                using (var sha3 = new SHA3_512())
                {
                    expectedHash = StringUtilities.ToHexString(sha3.ComputeHash(stream));
                }

                var options = new DriverOptions
                {
                    ExpectedDriverHash = expectedHash
                };

                DriverDevice.ValidateExtractedDriver(options, filePath);

                options.ExpectedDriverHash = new string('0', EmbeddedDriverIntegrity.HASH_HEX_LENGTH);

                Assert.Throws<InvalidOperationException>(() =>
                    DriverDevice.ValidateExtractedDriver(options, filePath));

                options.ExpectedDriverHash = "not-a-hash";

                Assert.Throws<ArgumentException>(() =>
                    DriverDevice.ValidateExtractedDriver(options, filePath));
            }
            finally
            {
                if (File.Exists(filePath))
                {
                    File.Delete(filePath);
                }
            }
        }

        /// <summary>
        /// Checks the native packet sizes and the initial values supplied by the packet factories.
        /// </summary>
        [TestMethod]
        public void PacketFactoriesPopulateSizesVersionsDefaultsAndBuffers()
        {
            // Act and assert
            Assert.AreEqual(12, Marshal.SizeOf<DriverVersion>()             );
            Assert.AreEqual(40, Marshal.SizeOf<DriverHardwareAccessPacket>());
            Assert.AreEqual(36, Marshal.SizeOf<CPUCpuidPacket>()            );
            Assert.AreEqual(28, Marshal.SizeOf<CPUMsrPacket>()              );
            Assert.AreEqual(16, Marshal.SizeOf<CPUAmdFchPacket>()           );
            Assert.AreEqual(20, Marshal.SizeOf<CPUAmdPciConfigPacket>()     );
            Assert.AreEqual(24, Marshal.SizeOf<CPUAmdSmnPacket>()           );
            Assert.AreEqual(76, Marshal.SizeOf<CPUClockMeasurementPacket>() );
            Assert.AreEqual(32, Marshal.SizeOf<CPUIntelMchbarReadPacket>()  );
            Assert.AreEqual(40, Marshal.SizeOf<SMBusDescriptor>()           );
            Assert.AreEqual(56, Marshal.SizeOf<SMBusIdentificationResult>() );
            Assert.AreEqual(44, Marshal.SizeOf<SMBusTransferPacket>()       );

            var smBus = SMBusTransferPacket.Create();

            Assert.AreEqual(InteropConstants.SMBUS_TRANSFER_MAX_LENGTH, smBus.Data.Length);
            Assert.AreEqual(0u                                        , smBus.Index      );

            var register = MainboardChipRegisterAccessPacket.Create(
                2,
                MainboardChipRegisterSpace.Configuration,
                MainboardChipRegisterOperation.Write,
                0x2F,
                1,
                MainboardChipRegisterAccessFlags.UseBank,
                0xAA);

            Assert.AreEqual((uint)Marshal.SizeOf<MainboardChipRegisterAccessPacket>(), register.Size     );
            Assert.AreEqual(InteropConstants.MAINBOARD_CHIP_REGISTER_ACCESS_VERSION  , register.Version  );
            Assert.AreEqual(2u                                                       , register.ChipIndex);
            Assert.AreEqual((byte)1                                                  , register.Bank     );
            Assert.AreEqual(0xAAu                                                    , register.Value    );

            var configurationRead = MainboardChipConfigurationReadPacket.Create(0x2E, MainboardChipConfigurationMode.IteLegacy, 0x60, 0x04);

            Assert.AreEqual((uint)Marshal.SizeOf<MainboardChipConfigurationReadPacket>(), configurationRead.Size               );
            Assert.AreEqual(InteropConstants.MAINBOARD_CHIP_CONFIGURATION_VERSION       , configurationRead.Version            );
            Assert.AreEqual(MainboardChipConfigurationReadFlags.UseLogicalDevice        , configurationRead.Flags              );
            Assert.AreEqual((byte)0x04                                                  , configurationRead.LogicalDeviceNumber);

            var configurationControl = MainboardChipConfigurationControlPacket.Create(
                0x2E,
                MainboardChipConfigurationMode.WinbondNuvotonFintek,
                MainboardChipConfigurationControlOperation.DisableNuvotonHardwareMonitorIoSpaceLock,
                0xD423);

            Assert.AreEqual((uint)Marshal.SizeOf<MainboardChipConfigurationControlPacket>(), configurationControl.Size          );
            Assert.AreEqual(InteropConstants.MAINBOARD_CHIP_CONFIGURATION_VERSION          , configurationControl.Version       );
            Assert.AreEqual((ushort)0xD423                                                 , configurationControl.ExpectedChipID);

            var chip = new MainboardChipInfo
            {
                Size      = (uint)Marshal.SizeOf<MainboardChipInfo>(),
                Version   = InteropConstants.MAINBOARD_CHIP_INFO_VERSION,
                Vendor    = MainboardChipVendor.Ite,
                RawChipID = 0x86860000,
            };

            var transport = MainboardChipTransportRegistrationPacket.Create(chip);

            Assert.AreEqual((uint)Marshal.SizeOf<MainboardChipTransportRegistrationPacket>(), transport.Size          );
            Assert.AreEqual(InteropConstants.MAINBOARD_CHIP_TRANSPORT_VERSION               , transport.Version       );
            Assert.AreEqual(chip.RawChipID                                                  , transport.Chip.RawChipID);

            var access = DriverHardwareAccessPacket.Create(
                DriverHardwareAccessSpace.IndexedIoPort,
                DriverHardwareAccessOperation.Write,
                0x2E,
                0x07,
                1,
                0x10,
                0x4E);

            Assert.AreEqual((uint)Marshal.SizeOf<DriverHardwareAccessPacket>(), access.Size     );
            Assert.AreEqual(DriverHardwareAccessPacket.CurrentVersion         , access.Version  );
            Assert.AreEqual(DriverHardwareAccessSpace.IndexedIoPort           , access.Space    );
            Assert.AreEqual(DriverHardwareAccessOperation.Write               , access.Operation);
            Assert.AreEqual(0x10ul                                            , access.Value    );
            Assert.AreEqual(0x4Eu                                             , access.Reserved2);

            var smu = CPUAmdSmuPacket.Create(
                1,
                0x03B10528,
                0x03B10564,
                0x03B10998,
                0x10,
                new uint[] { 1, 2, 3, 4, 5, 6, 7 },
                2,
                1000);

            Assert.AreEqual(6u, smu.ArgumentCount   );
            Assert.AreEqual(6 , smu.Arguments.Length);
            Assert.AreEqual(6u, smu.Arguments[5]    );
            Assert.AreEqual(2u, smu.ResultCount     );

            var nvidia = NvidiaGpuThermalRegisterPacket.Create(0, 3, 0, 0);

            Assert.AreEqual((uint)Marshal.SizeOf<NvidiaGpuThermalRegisterPacket>(), nvidia.Size   );
            Assert.AreEqual(InteropConstants.GPU_ACCESS_VERSION                   , nvidia.Version);
            Assert.AreEqual((byte)3                                               , nvidia.Bus    );

            var nvidiaI2C = NvidiaGpuI2CReadPacket.Create(0, 3, 0, 0, 2, 0x2B, 0x80);

            Assert.AreEqual((uint)Marshal.SizeOf<NvidiaGpuI2CReadPacket>(), nvidiaI2C.Size           );
            Assert.AreEqual(InteropConstants.GPU_ACCESS_VERSION           , nvidiaI2C.Version        );
            Assert.AreEqual((byte)2                                       , nvidiaI2C.Route          );
            Assert.AreEqual((byte)0x2B                                    , nvidiaI2C.DeviceAddress  );
            Assert.AreEqual((byte)0x80                                    , nvidiaI2C.RegisterAddress);
        }

        /// <summary>
        /// Verifies that embedded controller convenience factory selects bound host controllers.
        /// </summary>
        [TestMethod]
        public void EmbeddedControllerConvenienceFactorySelectsBoundHostControllers()
        {
            // Act
            var intel = EmbeddedControllerMmioReadPacket.Create(EmbeddedControllerMmioReadKind.IntelPciBar, 0x10, 4);

            // Assert
            Assert.AreEqual((ushort)0, intel.Segment );
            Assert.AreEqual((byte)0  , intel.Bus     );
            Assert.AreEqual((byte)31 , intel.Device  );
            Assert.AreEqual((byte)0  , intel.Function);

            var amd = EmbeddedControllerMmioReadPacket.Create(EmbeddedControllerMmioReadKind.AmdPciConfigRange, 0x20, 4);

            Assert.AreEqual((ushort)0, amd.Segment );
            Assert.AreEqual((byte)0  , amd.Bus     );
            Assert.AreEqual((byte)20 , amd.Device  );
            Assert.AreEqual((byte)3  , amd.Function);

            var ite = EmbeddedControllerMmioReadPacket.Create(EmbeddedControllerMmioReadKind.IteH2Ram, 0x44, 1);

            Assert.AreEqual((ushort)0, ite.Segment       );
            Assert.AreEqual((byte)0  , ite.Bus           );
            Assert.AreEqual((byte)0  , ite.Device        );
            Assert.AreEqual((byte)0  , ite.Function      );
            Assert.AreEqual(0x44u    , ite.RegisterOffset);
            Assert.AreEqual((byte)1  , ite.Width         );
        }

        /// <summary>
        /// Verifies that embedded controller command factories preserve atomic command arguments.
        /// </summary>
        [TestMethod]
        public void EmbeddedControllerCommandFactoriesPreserveAtomicCommandArguments()
        {
            // Act
            var read = EmbeddedControllerCommandPacket.CreateRead(7, 0x80, 0x2A);

            // Assert
            Assert.AreEqual((uint)Marshal.SizeOf<EmbeddedControllerCommandPacket>(), read.Size     );
            Assert.AreEqual(InteropConstants.EMBEDDED_CONTROLLER_ACCESS_VERSION    , read.Version  );
            Assert.AreEqual(7u                                                     , read.ChipIndex);
            Assert.AreEqual(EmbeddedControllerCommandOperation.Read                , read.Operation);
            Assert.AreEqual((byte)0x80                                             , read.Command  );
            Assert.AreEqual((byte)0x2A                                             , read.Index    );

            var write = EmbeddedControllerCommandPacket.CreateWrite(9, 0x81, 0x64);

            Assert.AreEqual(9u                                      , write.ChipIndex);
            Assert.AreEqual(EmbeddedControllerCommandOperation.Write, write.Operation);
            Assert.AreEqual((byte)0x81                              , write.Command  );
            Assert.AreEqual((byte)0                                 , write.Index    );
            Assert.AreEqual((byte)0x64                              , write.Value    );
        }

        /// <summary>
        /// Verifies that a missing resource cannot be opened, matched to a file, or extracted.
        /// </summary>
        [TestMethod]
        public void ResourceExtractorReturnsFalseForMissingResourcesAndMismatches()
        {
            // Act and assert
            Assert.IsNull(ResourceFileExtractor.GetResourceFileGZipStream("missing-resource.gz"));

            Assert.IsFalse(ResourceFileExtractor.ResourceFileMatchesFilePath(
                Path.Combine(Path.GetTempPath(), Guid.NewGuid() + ".sys"),
                "missing-resource.gz"));

            var filePath = Path.Combine(Path.GetTempPath(), Guid.NewGuid() + ".sys");

            try
            {
                File.WriteAllText(filePath, "not the driver");

                Assert.IsFalse(ResourceFileExtractor.ResourceFileMatchesFilePath(filePath, "missing-resource.gz"));
                Assert.IsFalse(ResourceFileExtractor.ExtractResourceFileToFilePath(filePath, "missing-resource.gz"));
            }
            finally
            {
                if (File.Exists(filePath))
                {
                    File.SetAttributes(filePath, FileAttributes.Normal);

                    File.Delete(filePath);
                }
            }
        }

        /// <summary>
        /// Checks that the extracted file matches the embedded native payload.
        /// </summary>
        [TestMethod]
        public void ResourceExtractorExtractsAndMatchesEmbeddedPayload()
        {
            // Arrange
            var options          = new DriverOptions();
            var resourceFileName = options.DriverResourceFileName;
            var fileExtension    = ".sys";

            if (PlatformOperatingSystem.IsLinux())
            {
                resourceFileName = options.LinuxLibraryResourceFileName;
                fileExtension    = ".so";
            }
            else if (!PlatformOperatingSystem.IsWindows())
            {
                Assert.Inconclusive("Embedded native payloads are currently available only for Windows and Linux.");
                return;
            }

            var filePath = Path.Combine(Path.GetTempPath(), Guid.NewGuid() + fileExtension);

            // Act and assert
            try
            {
                Assert.IsTrue(ResourceFileExtractor.ExtractResourceFileToFilePath(filePath, resourceFileName));
                Assert.IsTrue(File.Exists(filePath));
                Assert.IsTrue(ResourceFileExtractor.ResourceFileMatchesFilePath(filePath, resourceFileName));

                File.SetAttributes(filePath, FileAttributes.Normal);
                using (var stream = new FileStream(filePath, FileMode.Append, FileAccess.Write, FileShare.None))
                {
                    stream.WriteByte(0);
                }

                Assert.IsFalse(ResourceFileExtractor.ResourceFileMatchesFilePath(filePath, resourceFileName));
            }
            finally
            {
                DriverDevice.TryDeleteExtractedFile(filePath);
            }
        }

        /// <summary>
        /// Verifies that the image validator opens an exact copy of the embedded driver.
        /// </summary>
        [TestMethod]
        public void DriverImageValidationRequiresTheEmbeddedPayload()
        {
            if (!PlatformOperatingSystem.IsWindows())
            {
                return;
            }

            // Arrange
            var directory = Path.Combine(Path.GetTempPath(), "BlackSharp.Driver.Extraction.Tests", Guid.NewGuid().ToString("N"));
            var filePath  = Path.Combine(directory, "HAWK.sys");

            var options = new DriverOptions();

            var missing = new DriverOptions
            {
                DriverResourceFileName = "missing-resource.gz",
                ExpectedDriverHash     = string.Empty,
            };

            try
            {
                Directory.CreateDirectory(directory);

                Assert.IsTrue(ResourceFileExtractor.ExtractResourceFileToFilePath(filePath, options.DriverResourceFileName));

                // Act and assert
                using (var stream = DriverDevice.OpenValidatedDriver(options, filePath))
                {
                    Assert.IsTrue(stream.Length > 0);
                    Assert.AreEqual(0, stream.Position);
                }

                Assert.ThrowsExactly<InvalidOperationException>(() => DriverDevice.OpenValidatedDriver(missing, filePath));
            }
            finally
            {
                DriverDevice.TryDeleteExtractedFile(filePath);

                if (Directory.Exists(directory))
                {
                    Directory.Delete(directory, true);
                }
            }
        }

        /// <summary>
        /// Verifies that driver API try methods return false for invalid handle.
        /// </summary>
        [TestMethod]
        public void DriverApiTryMethodsReturnFalseForInvalidHandle()
        {
            // Act and assert
            if (!PlatformOperatingSystem.IsWindows())
            {
                Assert.Inconclusive("DriverAPI P/Invoke calls are Windows-only.");
            }

            using var invalidHandle = new SafeFileHandle(new IntPtr(-1), false);

            Assert.IsFalse(DriverAPI.TryReadHardwareAccessValue(
                invalidHandle,
                DriverHardwareAccessSpace.IoPort,
                0x60,
                0,
                1,
                out var value,
                out _));

            Assert.AreEqual(0ul, value);

            Assert.IsFalse(DriverAPI.TryWriteHardwareAccessValue(
                invalidHandle,
                DriverHardwareAccessSpace.IoPort,
                0x60,
                0,
                1,
                0xAA,
                out _));

            Assert.IsFalse(DriverAPI.TryExecuteSmiCall(invalidHandle, 0x10, 0x20, out var smiResult, out _));

            Assert.AreEqual((ushort)0, smiResult);

            Assert.IsFalse(DriverAPI.TryWriteSmiCall(invalidHandle, 0x10, 0x20, 0x30, out _));

            Assert.IsFalse(DriverAPI.TryGetVersion(invalidHandle, out _, out var versionFailure));

            Assert.IsNotNull(versionFailure);
        }

        /// <summary>
        /// Verifies that driver API dispatches through native hardware backend.
        /// </summary>
        [TestMethod]
        public void DriverApiDispatchesThroughNativeHardwareBackend()
        {
            // Arrange
            using var backend = new TestNativeHardwareBackend();

            // Act
            Assert.IsTrue(DriverAPI.TryGetVersion(backend, out var version, out _));

            // Assert
            Assert.AreEqual(7u, version.Major);
            Assert.AreEqual(8u, version.Minor);
            Assert.AreEqual(9u, version.Patch);

            Assert.IsTrue(backend.WasCalled);
        }

        /// <summary>
        /// Verifies that driver initialization preserves the structured native result.
        /// </summary>
        [TestMethod]
        public void DriverInitializationPreservesStructuredResult()
        {
            // Arrange
            var result = new DriverInitializationResult
            {
                Size    = (uint)Marshal.SizeOf<DriverInitializationResult>(),
                Version = InteropConstants.HAWK_INITIALIZATION_RESULT_VERSION,
                State   = DriverInitializationState.Initialized,
                Stage   = DriverInitializationStage.Complete,
                Status  = 0,
                Attempt = 2,
            };

            using var backend = new InitializationNativeHardwareBackend(result);

            // Act
            Assert.IsTrue(DriverAPI.TryInitialize(backend, out var actual, out var failure));

            // Assert
            Assert.IsNull(failure);

            Assert.AreEqual(result.Size   , actual.Size   );
            Assert.AreEqual(result.Version, actual.Version);
            Assert.AreEqual(result.State  , actual.State  );
            Assert.AreEqual(result.Stage  , actual.Stage  );
            Assert.AreEqual(result.Status , actual.Status );
            Assert.AreEqual(result.Attempt, actual.Attempt);
        }

        /// <summary>
        /// Verifies that driver initialization failures expose stage and NTSTATUS.
        /// </summary>
        [TestMethod]
        public void DriverInitializationFailureExposesStageAndStatus()
        {
            // Arrange
            var result = new DriverInitializationResult
            {
                Size    = (uint)Marshal.SizeOf<DriverInitializationResult>(),
                Version = InteropConstants.HAWK_INITIALIZATION_RESULT_VERSION,
                State   = DriverInitializationState.Failed,
                Stage   = DriverInitializationStage.NvidiaInitialize,
                Status  = unchecked((int)0xC000009A),
                Attempt = 1,
            };

            using var backend = new InitializationNativeHardwareBackend(result);

            // Act
            Assert.IsFalse(DriverAPI.TryInitialize(backend, out var actual, out var failure));

            // Assert
            Assert.AreEqual(result.Stage, actual.Stage);
            Assert.AreEqual(result.Status, actual.Status);
            Assert.AreEqual(result.Status, failure?.DeviceStatusCode);
            Assert.AreEqual(failure, backend.LastIoctlFailure);
        }

        /// <summary>
        /// Verifies that stop preparation uses an empty request with an empty response.
        /// </summary>
        [TestMethod]
        public void PrepareForStopSendsTheExpectedControlRequest()
        {
            // Arrange
            using var backend = new StopPreparationBackend(0, 0);

            var expectedControlCode = Kernel32.CtlCode(
                InteropConstants.HAWK_DEVICE_TYPE,
                InteropConstants.HAWK_IOCTL_CORE_BASE + 0x04,
                IoControlMethod.Buffered,
                IoControlAccess.Read | IoControlAccess.Write);

            // Act
            var prepared = DriverAPI.TryPrepareForStop(backend, out var failure);

            // Assert
            Assert.IsTrue(prepared);
            Assert.IsNull(failure);

            Assert.AreEqual(expectedControlCode, backend.ControlCode);
            Assert.IsTrue(backend.HadEmptyBuffers);
        }

        /// <summary>
        /// Verifies that stop preparation rejects failed or malformed responses.
        /// </summary>
        /// <param name="errorCode">The native error returned by the test backend.</param>
        /// <param name="bytesReturned">The response size returned by the test backend.</param>
        /// <param name="invalidResponse">Whether the API should report an invalid response.</param>
        [TestMethod]
        [DataRow(21 , 0u, false)]
        [DataRow(170, 0u, false)]
        [DataRow(0  , 1u, true )]
        public void PrepareForStopRejectsFailedOrMalformedResponses(int errorCode, uint bytesReturned, bool invalidResponse)
        {
            // Arrange
            using var backend = new StopPreparationBackend(errorCode, bytesReturned);

            // Act
            var prepared = DriverAPI.TryPrepareForStop(backend, out var failure);

            // Assert
            Assert.IsFalse(prepared);
            Assert.IsNotNull(failure);

            Assert.AreEqual(errorCode      , failure.Value.NativeErrorCode  );
            Assert.AreEqual(bytesReturned  , failure.Value.BytesReturned    );
            Assert.AreEqual(invalidResponse, failure.Value.IsInvalidResponse);
        }

        /// <summary>
        /// Verifies that driver API retries changing SMBus controller snapshots.
        /// </summary>
        [TestMethod]
        public void DriverApiRetriesChangingSMBusControllerSnapshots()
        {
            // Arrange
            using var backend = new ChangingSMBusSnapshotBackend();

            // Act
            Assert.IsTrue(DriverAPI.TryGetSMBusIdentificationResults(backend, out var controllers, out _));

            // Assert
            CollectionAssert.AreEqual(
                new uint[] { 4, 9 },
                controllers.Select(controller => controller.DriverIndex).ToArray());
            Assert.AreEqual(2, backend.SizeQueryCount);
            Assert.AreEqual(2, backend.DataQueryCount);
        }

        /// <summary>
        /// Verifies that the mainboard chip size query consumes the error returned by the same backend call.
        /// </summary>
        [TestMethod]
        public void DriverApiUsesPerCallErrorForMainboardChipSizeQuery()
        {
            // Arrange
            using var backend = new MainboardChipSnapshotBackend();

            // Act
            Assert.IsTrue(DriverAPI.TryGetMainboardChipIdentificationResults(backend, out var chips, out _));

            // Assert
            Assert.AreEqual(1, chips.Count);
            Assert.AreEqual(0x12345678u, chips[0].ChipHandle);
            Assert.AreEqual(1, backend.SizeQueryCount);
            Assert.AreEqual(1, backend.DataQueryCount);
        }

        /// <summary>
        /// Verifies that the assembly logger applies its configured level to driver diagnostics.
        /// </summary>
        [TestMethod]
        [DoNotParallelize]
        public void DriverLogWritesToCoreLoggerAndFiltersLevels()
        {
            // Arrange
            var originalLevel = DriverLog.LogLevel;

            var filePath = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N") + ".log");

            var exception = new InvalidOperationException("synthetic");

            try
            {
                // Act
                DriverLog.ConfigureFilePath(filePath);
                DriverLog.LogLevel = LogLevel.Trace;

                DriverLog.Trace("trace");

                DriverLog.Debug("debug");

                DriverLog.Info("info");

                DriverLog.Warn("warn");

                DriverLog.Error("error");
                DriverLog.Error("error", exception);

                DriverLog.Fatal("fatal");

                // Assert
                var content = File.ReadAllText(filePath);

                StringAssert.Contains(content, "trace");
                StringAssert.Contains(content, "debug");
                StringAssert.Contains(content, "info");
                StringAssert.Contains(content, "warn");
                StringAssert.Contains(content, "error");
                StringAssert.Contains(content, "fatal");
                StringAssert.Contains(content, "synthetic");

                DriverLog.LogLevel = LogLevel.Disabled;

                DriverLog.Info("ignored");

                Assert.AreEqual(content, File.ReadAllText(filePath));
            }
            finally
            {
                DriverLog.ConfigureFilePath(null);
                DriverLog.LogLevel = originalLevel;

                if (File.Exists(filePath))
                {
                    File.Delete(filePath);
                }
            }
        }

        /// <summary>
        /// Verifies that signature diagnostics preserve every managed value.
        /// </summary>
        [TestMethod]
        public void SignatureDiagnosticPreservesManagedValues()
        {
            // Arrange
            _ = DriverDevice.LastOpenDiagnostic;
            var unixEpoch = new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc);

            // Act
            var diagnostic = new WindowsSignatureDiagnostic
            {
                WinVerifyTrustCompleted = true,
                WinVerifyTrustStatus    = 1,
                IsTrusted               = true,
                SignerSubject           = "subject",
                SignerIssuer            = "issuer",
                SignerThumbprint        = "thumbprint",
                SignerNotBeforeUtc      = unixEpoch,
                SignerNotAfterUtc       = unixEpoch.AddDays(1),
                ChainBuildSucceeded     = true,
                ChainStatus             = new[] { "status" },
                ChainElements           = new[] { "element" },
            };

            // Assert
            Assert.IsTrue(diagnostic.WinVerifyTrustCompleted);

            Assert.AreEqual(1, diagnostic.WinVerifyTrustStatus);

            Assert.IsTrue(diagnostic.IsTrusted);

            Assert.AreEqual("subject"           , diagnostic.SignerSubject     );
            Assert.AreEqual("issuer"            , diagnostic.SignerIssuer      );
            Assert.AreEqual("thumbprint"        , diagnostic.SignerThumbprint  );
            Assert.AreEqual(unixEpoch           , diagnostic.SignerNotBeforeUtc);
            Assert.AreEqual(unixEpoch.AddDays(1), diagnostic.SignerNotAfterUtc );

            Assert.IsTrue(diagnostic.ChainBuildSucceeded);

            CollectionAssert.AreEqual(new[] { "status" } , diagnostic.ChainStatus.ToArray()  );
            CollectionAssert.AreEqual(new[] { "element" }, diagnostic.ChainElements.ToArray());

            Assert.IsFalse(DriverHardwareAccessMutexes.TryAcquireHardwareAccess(
                DriverHardwareAccessSpace.PhysicalMemory,
                out var guard));
            Assert.IsNull(guard);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Provides a mainboard chip backend whose size query returns ERROR_MORE_DATA and the required byte count.
        /// </summary>
        sealed class MainboardChipSnapshotBackend : SimulatedHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => "mainboard-chip-snapshot";

            /// <summary>
            /// Gets the number of data queries received by the backend.
            /// </summary>
            public int DataQueryCount { get; private set; }

            /// <summary>
            /// Gets the number of size queries received by the backend.
            /// </summary>
            public int SizeQueryCount { get; private set; }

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
                var itemSize = (uint)Marshal.SizeOf<MainboardChipInfo>();

                if (outputBuffer == IntPtr.Zero)
                {
                    ++SizeQueryCount;

                    bytesReturned = itemSize;
                    errorCode     = Win32ErrorCodes.MoreData;

                    return false;
                }

                ++DataQueryCount;

                var chip = new MainboardChipInfo
                {
                    Size       = itemSize,
                    Version    = InteropConstants.MAINBOARD_CHIP_INFO_VERSION,
                    ChipHandle = 0x12345678,
                };

                Marshal.StructureToPtr(chip, outputBuffer, false);

                bytesReturned = itemSize;
                errorCode     = 0;

                return true;
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            #endregion
        }

        /// <summary>
        /// Provides the changing SMBus snapshot backend implementation used by the hardware monitoring system.
        /// </summary>
        sealed class ChangingSMBusSnapshotBackend : SimulatedHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => "changing-smbus-snapshot";

            /// <summary>
            /// Gets or sets the data query count.
            /// </summary>
            public int DataQueryCount { get; private set; }

            /// <summary>
            /// Gets or sets the size query count.
            /// </summary>
            public int SizeQueryCount { get; private set; }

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
                var itemSize = (uint)Marshal.SizeOf<SMBusIdentificationResult>();

                errorCode = 0;

                if (outputBuffer == IntPtr.Zero)
                {
                    ++SizeQueryCount;

                    bytesReturned = SizeQueryCount == 1
                        ? itemSize
                        : itemSize * 2;
                    errorCode = Win32ErrorCodes.MoreData;

                    return false;
                }

                ++DataQueryCount;

                if (DataQueryCount == 1)
                {
                    bytesReturned = itemSize * 2;
                    errorCode     = Win32ErrorCodes.MoreData;

                    return false;
                }

                var controllers = new[]
                {
                    CreateSMBusController(4),
                    CreateSMBusController(9),
                };

                for (int index = 0; index < controllers.Length; ++index)
                {
                    Marshal.StructureToPtr(controllers[index], IntPtr.Add(outputBuffer, index * (int)itemSize), false);
                }

                bytesReturned = itemSize * (uint)controllers.Length;
                return true;
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            #endregion

            #region Private

            /// <summary>
            /// Verifies that create SMBus controller.
            /// </summary>
            /// <param name="driverIndex">The driver index used by the operation.</param>
            /// <returns>A new SMBus controller instance.</returns>
            private static SMBusIdentificationResult CreateSMBusController(uint driverIndex)
            {
                return new SMBusIdentificationResult
                {
                    Descriptor = new SMBusDescriptor
                    {
                        Type = SMBusType.I801_Any,
                        Name = new byte[32],
                    },
                    IsIOEnabled = true,
                    DriverIndex = driverIndex,
                };
            }

            #endregion
        }

        /// <summary>
        /// Provides the test native hardware backend implementation used by the hardware monitoring system.
        /// </summary>
        sealed class TestNativeHardwareBackend : NativeHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => "test-native-backend";

            /// <summary>
            /// Gets or sets the was called.
            /// </summary>
            public bool WasCalled { get; private set; }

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
                var size = (uint)Marshal.SizeOf<DriverVersion>();

                WasCalled     = true;
                bytesReturned = 0;
                errorCode     = 0;

                if (outputBuffer == IntPtr.Zero || outputBufferSize < size)
                {
                    errorCode = Win32ErrorCodes.InsufficientBuffer;

                    return false;
                }

                Marshal.StructureToPtr(
                    new DriverVersion
                    {
                        Major = 7,
                        Minor = 8,
                        Patch = 9,
                    },
                    outputBuffer,
                    false);

                bytesReturned = size;

                return true;
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            #endregion
        }

        /// <summary>
        /// Records the stop preparation request and returns a configured result.
        /// </summary>
        private sealed class StopPreparationBackend : SimulatedHardwareBackend
        {
            #region Constructor

            /// <summary>
            /// Sets the result returned by this backend.
            /// </summary>
            /// <param name="errorCode">The native error code for the request.</param>
            /// <param name="bytesReturned">The reported number of output bytes.</param>
            public StopPreparationBackend(int errorCode, uint bytesReturned)
            {
                _errorCode     = errorCode;
                _bytesReturned = bytesReturned;
            }

            #endregion

            #region Fields

            /// <summary>
            /// The native error reported to the caller.
            /// </summary>
            private readonly int  _errorCode;

            /// <summary>
            /// The number of output bytes reported to the caller.
            /// </summary>
            private readonly uint _bytesReturned;

            #endregion

            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => string.Empty;

            /// <summary>
            /// Gets the control code received by this backend.
            /// </summary>
            public uint ControlCode { get; private set; }

            /// <summary>
            /// Gets whether the request supplied no input or output buffer.
            /// </summary>
            public bool HadEmptyBuffers { get; private set; }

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
                ControlCode     = controlCode;

                HadEmptyBuffers = inputBuffer == IntPtr.Zero
                               && inputBufferSize == 0
                               && outputBuffer == IntPtr.Zero
                               && outputBufferSize == 0;

                bytesReturned   = _bytesReturned;
                errorCode       = _errorCode;

                return errorCode == 0;
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            #endregion
        }

        /// <summary>
        /// Provides a native backend that returns one configured HAWK initialization result.
        /// </summary>
        sealed class InitializationNativeHardwareBackend : NativeHardwareBackend
        {
            #region Constructor

            /// <summary>
            /// Initializes a new instance of the <see cref="InitializationNativeHardwareBackend"/> class.
            /// </summary>
            public InitializationNativeHardwareBackend(DriverInitializationResult result)
            {
                _result = result;
            }

            #endregion

            #region Fields

            private readonly DriverInitializationResult _result;

            #endregion

            #region Properties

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
                var size = (uint)Marshal.SizeOf<DriverInitializationResult>();

                errorCode = 0;

                if (outputBuffer == IntPtr.Zero || outputBufferSize < size)
                {
                    bytesReturned = 0;
                    errorCode     = Win32ErrorCodes.InsufficientBuffer;

                    return false;
                }

                Marshal.StructureToPtr(_result, outputBuffer, false);
                bytesReturned = size;

                return true;
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            #endregion
        }

        #endregion
    }
}
