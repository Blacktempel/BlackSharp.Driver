// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Tests.TestInfrastructure;
using System.Runtime.InteropServices;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies the managed driver facade against a deterministic in-memory backend.
    /// </summary>
    [TestClass]
    [DoNotParallelize]
    public sealed class DriverAPITests
    {
        #region Public

        /// <summary>
        /// Verifies Cedar telemetry units, validity flags and rejection of a truncated native response.
        /// </summary>
        [TestMethod]
        [DataRow(true , true )]
        [DataRow(true , false)]
        [DataRow(false, true )]
        public void CedarTelemetryRequiresACompleteResponse(bool completeResponse, bool dispIOAvailable)
        {
            // Arrange
            using var backend = new CedarGpuTelemetryBackend(completeResponse, dispIOAvailable);
            using var device  = new DriverDevice(backend);

            // Act
            var succeeded = device.TryReadAmdCedarGpuTelemetry(0, 1, 2, 3, out var packet, out var failure);

            // Assert
            if (completeResponse)
            {
                Assert.IsTrue(succeeded);

                Assert.AreEqual(dispIOAvailable ? -0.5 : (double?)null, packet.DispIOTemperatureCelsius);
                Assert.AreEqual(46.0, packet.ThermalDiodeTemperatureCelsius);
                Assert.AreEqual(648.0, packet.EngineClockMegahertz);
                Assert.AreEqual(405.125, packet.MemoryClockMegahertz);
                Assert.AreEqual(0.0, packet.FanPWMPercent);

                Assert.IsNull(failure);
            }
            else
            {
                Assert.IsFalse(succeeded);

                Assert.IsNull(packet.DispIOTemperatureCelsius);
                Assert.IsNull(packet.ThermalDiodeTemperatureCelsius);
                Assert.IsNull(packet.EngineClockMegahertz);
                Assert.IsNull(packet.MemoryClockMegahertz);
                Assert.IsNull(packet.FanPWMPercent);

                Assert.IsNotNull(failure);
            }
        }

        /// <summary>
        /// Verifies that a hardware backend is required when constructing a driver device.
        /// </summary>
        [TestMethod]
        public void ConstructorWithoutBackendThrowsArgumentNullException()
        {
            Assert.ThrowsExactly<ArgumentNullException>(() => new DriverDevice(null));
        }

        /// <summary>
        /// Verifies one control request returns ordered MSR read results.
        /// </summary>
        [TestMethod]
        public void MSRReadBatchPreservesPerRegisterResults()
        {
            // Arrange
            using var backend = new MSRBatchBackend(false);
            using var device = new DriverDevice(backend);

            var target = new CPULogicalProcessorTarget(1, 2);
            Span<CPUMsrReadResult> results = stackalloc CPUMsrReadResult[2];

            // Act
            var succeeded = device.TryReadMSRs(target, new uint[] { 0x10, 0xE8 }, results, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            Assert.AreEqual(1, backend.CallCount);
            Assert.AreEqual(0x10u, results[0].Register);

            Assert.IsTrue(results[0].Succeeded);

            Assert.AreEqual(123UL, results[0].Value);
            Assert.AreEqual(0xE8u, results[1].Register);

            Assert.IsFalse(results[1].Succeeded);

            Assert.AreEqual(MSRBatchBackend.AccessDeniedStatus, results[1].StatusCode);
            Assert.AreEqual(0UL, results[1].Value);
        }

        /// <summary>
        /// Verifies a malformed register result does not overwrite the caller's result span.
        /// </summary>
        [TestMethod]
        public void MSRReadBatchRejectsMismatchedResponseRegister()
        {
            // Arrange
            using var backend = new MSRBatchBackend(true);
            var target = new CPULogicalProcessorTarget(1, 2);

            Span<CPUMsrReadResult> results = stackalloc CPUMsrReadResult[2];
            results[0] = new CPUMsrReadResult(1, 0, 5);

            // Act
            var succeeded = DriverAPI.TryReadMSRs(backend, target, new uint[] { 0x10, 0xE8 }, results, out var failure);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsTrue(failure.HasValue);
            Assert.IsTrue(failure.Value.IsInvalidResponse);

            Assert.AreEqual(5UL, results[0].Value);
        }

        /// <summary>
        /// Verifies that the AMD bus calibration request carries its target, kind and duration.
        /// </summary>
        [TestMethod]
        public void AmdLegacyBusCalibrationPreservesClockRequest()
        {
            // Arrange
            using var backend = new PassThroughBackend();
            var target = new CPULogicalProcessorTarget(1, 2);

            // Act
            var succeeded = DriverAPI.TryMeasureCPUClock(
                backend, target, CPUClockMeasurementKind.AmdLegacyBusCalibration, 500, out var packet, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            Assert.AreEqual(target, packet.Target);
            Assert.AreEqual(CPUClockMeasurementKind.AmdLegacyBusCalibration, packet.Kind);
            Assert.AreEqual(500u, packet.DurationMicroseconds);
        }

        /// <summary>
        /// Verifies that CPU API requests preserve their managed packet contracts.
        /// </summary>
        [TestMethod]
        public void CPUApiRequestsRoundTripThroughBackend()
        {
            // Arrange
            using var backend = new PassThroughBackend();

            var target = new CPULogicalProcessorTarget(1, 2);

            // Act and assert
            Assert.IsTrue(DriverAPI.TryExecuteCPUID(backend, target, 1, 2, out _, out _));

            Assert.IsTrue(DriverAPI.TryReadMSR(backend, target, 0x10, out _, out _));

            Assert.IsTrue(DriverAPI.TryWriteMSR(backend, target, 0x10, 0x20, out _));

            Assert.IsTrue(DriverAPI.TryMeasureCPUClock(backend, target, CPUClockMeasurementKind.TimestampCounter, 100, out _, out _));

            Assert.IsTrue(DriverAPI.TryMeasureIntelLastLevelCacheMisses(backend, target, 100, out var cacheMisses, out _));

            Assert.AreEqual(CPUClockMeasurementKind.IntelLastLevelCacheMisses, cacheMisses.Kind);

            var oc = CPUIntelOcMailboxPacket.Create(target, 1, 2, 3, 4, 5);
            Assert.IsTrue(DriverAPI.TryReadIntelOcMailbox(backend, oc, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteIntelOcMailbox(backend, oc, out _, out _));

            var bios = CPUIntelBiosMailboxPacket.Create(target, 1, 2, 3, 4);
            Assert.IsTrue(DriverAPI.TryReadIntelBiosMailbox(backend, bios, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteIntelBiosMailbox(backend, bios, out _, out _));

            var mchbar = CPUIntelMchbarMailboxPacket.Create(0, 1, 2, 3, 4, 5, 6, 7, 8);
            Assert.IsTrue(DriverAPI.TryReadIntelMCHBARMailbox(backend, mchbar, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteIntelMCHBARMailbox(backend, mchbar, out _, out _));

            var pci = CPUIntelPciMailboxPacket.Create(0, 1, 2, 3, 4, 5, 6, 7, 8, 9);
            Assert.IsTrue(DriverAPI.TryReadIntelPCIMailbox(backend, pci, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteIntelPCIMailbox(backend, pci, out _, out _));

            var dmr = CPUIntelDmrMailboxPacket.Create(1, 2, 3, 4, 5);
            Assert.IsTrue(DriverAPI.TryReadIntelDMRMailbox(backend, dmr, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteIntelDMRMailbox(backend, dmr, out _, out _));

            var mchbarRead = CPUIntelMchbarReadPacket.Create(0, 1, 2, 3, 4, 4, 8);
            Assert.IsTrue(DriverAPI.TryReadIntelMCHBAR(backend, mchbarRead, out _, out _));

            var sideband = CPUIntelSidebandPacket.Create(target, 0, 1, 2, 3, 4, 5, 4, CPURegisterOperation.Write, 6);
            Assert.IsTrue(DriverAPI.TryReadIntelSideband(backend, sideband, out _, out _));

            Assert.IsTrue(DriverAPI.TryGetAmdPMTConfiguration(backend, 1, out _, out _));

            Assert.IsTrue(DriverAPI.TryReadAmdSMN(backend, 1, 2, out _, out _));

            Assert.IsTrue(DriverAPI.TryWriteAmdSMN(backend, 1, 2, 3, out _));

            var smu = CPUAmdSmuPacket.Create(1, 2, 3, 4, 5, new uint[] { 6, 7 }, 1, 100);
            Assert.IsTrue(DriverAPI.TryExecuteAmdSMUCommand(backend, smu, out _, out _));
            Assert.IsTrue(DriverAPI.TryReadAmdFCH(backend, 1, 1, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteAmdFCH(backend, 1, 1, 2, out _));
            Assert.IsTrue(DriverAPI.TryReadAmdPciConfig(backend, 1, 2, 3, 4, 4, out _, out _));

            Assert.IsTrue(DriverAPI.TryReadAmdLegacyThermtrip(backend, 1, 2, out _, out _));

            Assert.IsTrue(DriverAPI.TryReadAmdLegacyCstateResidency(backend, out _, out _));

            Assert.IsTrue(DriverAPI.TryReadPCCT(backend, 1, 2, 8, out var pcctData, out _));
            CollectionAssert.AreEqual(new byte[8], pcctData);

            var plr = CPUTpmiPlrPacket.Create(0, 1, 2, 3, 4, 100);
            Assert.IsTrue(DriverAPI.TryReadTPMIPLR(backend, plr, out _, out _));
            Assert.IsTrue(DriverAPI.TryClearTPMIPLR(backend, plr, out _, out _));

            Assert.IsTrue(backend.CallCount >= 20);
        }

        /// <summary>
        /// Verifies the generic, embedded-controller, mainboard, SMBus and GPU API requests.
        /// </summary>
        [TestMethod]
        public void RemainingApiRequestsRoundTripThroughBackend()
        {
            // Arrange
            using var backend = new PassThroughBackend();

            // Act and assert
            Assert.IsTrue(DriverAPI.TryReadHardwareAccessValue(backend, DriverHardwareAccessSpace.IoPort, 0x60, 0, 1, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteHardwareAccessValue(backend, DriverHardwareAccessSpace.IoPort, 0x60, 0, 1, 2, out _));

            Assert.IsFalse(DriverAPI.TryExecuteSmiCall(backend, (byte)1, 2, out _, out _));
            Assert.IsFalse(DriverAPI.TryExecuteSmiCall(backend, (ushort)1, 2, out _, out _));
            Assert.IsFalse(DriverAPI.TryExecuteSmiCall(backend, 1, 2, 3, out _, out _));

            Assert.IsTrue(DriverAPI.TryWriteSmiCall(backend, (byte)1, 2, 3, out _));
            Assert.IsTrue(DriverAPI.TryWriteSmiCall(backend, (ushort)1, 2, out _));
            Assert.IsTrue(DriverAPI.TryWriteSmiCall(backend, 1, 2, 3, out _));
            Assert.IsTrue(DriverAPI.TryWriteSmiCall(backend, 1, 2, 3, 4, out _));

            Assert.IsTrue(DriverAPI.TryGetVersion(backend, out _, out _));
            Assert.IsTrue(DriverAPI.TryDetectMainboardChips(backend, out _, out _));

            Assert.IsTrue(DriverAPI.TryGetMainboardChipIdentificationResults(backend, out var chips, out _));
            Assert.AreEqual(0, chips.Count);

            Assert.IsTrue(DriverAPI.TryReadMainboardChipConfiguration(backend, 0x2E, MainboardChipConfigurationMode.IteLegacy, 0x20, 4, out _, out _));
            Assert.IsTrue(DriverAPI.TryDisableNuvotonHardwareMonitorIoSpaceLock(backend, 0x2E, 0x1234, out _));
            var chip = new MainboardChipInfo();
            Assert.IsTrue(DriverAPI.TryRegisterMainboardChipTransport(backend, chip, out _, out _));
            Assert.IsTrue(DriverAPI.TryReadMainboardChipRegister(backend, 0, MainboardChipRegisterSpace.Configuration, 1, 2, MainboardChipRegisterAccessFlags.UseBank, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteMainboardChipRegister(backend, 0, MainboardChipRegisterSpace.Configuration, 1, 2, 3, MainboardChipRegisterAccessFlags.UseBank, out _));

            Assert.IsTrue(DriverAPI.TryGetSMBusIdentificationResults(backend, out var controllers, out _));
            Assert.AreEqual(0, controllers.Count);
            Assert.IsTrue(DriverAPI.TryGetSMBusCandidateResults(backend, out var candidates, out _));
            Assert.AreEqual(0, candidates.Count);

            Assert.IsTrue(DriverAPI.TryActivateExperimentalSMBusControllers(backend, out _));

            var smBus = SMBusTransferPacket.Create();
            Assert.IsTrue(DriverAPI.TryReadSMBus(backend, ref smBus, out _, out _));
            Assert.IsTrue(DriverAPI.TryReadSMBus(backend, ref smBus, out var readError, out _));
            Assert.AreEqual(0, readError);

            Assert.IsTrue(DriverAPI.TryWriteSMBus(backend, smBus, out _, out _));
            Assert.IsTrue(DriverAPI.TryWriteSMBus(backend, smBus, out var writeError, out _));
            Assert.AreEqual(0, writeError);

            Assert.IsTrue(DriverAPI.TryReadEmbeddedControllerMmioValue(backend, EmbeddedControllerMmioReadKind.IntelPciBar, 1, 4, out _, out _));

            Assert.IsTrue(DriverAPI.TryReadEmbeddedControllerCommandByte(backend, 1, 2, 3, out _, out _));

            Assert.IsTrue(DriverAPI.TryWriteEmbeddedControllerCommandByte(backend, 1, 2, 3, out _));

            Assert.IsFalse(DriverAPI.TryAcquireGigabyteIteController(backend, out var enabled, out _));
            Assert.IsFalse(enabled);
            Assert.IsFalse(DriverAPI.TrySetGigabyteIteControllerEnabled(backend, true, out _));
            Assert.IsFalse(DriverAPI.TrySetGigabyteIteControllerEnabled(backend, false, out _));
            Assert.IsTrue (DriverAPI.TryReleaseGigabyteIteController(backend, out _));

            Assert.IsTrue(DriverAPI.TryReadNvidiaGpuThermalRegisters(backend, 0, 1, 2, 3, out _, out _));

            Assert.IsTrue(DriverAPI.TryReadNvidiaGpuI2CByte(backend, 0, 1, 2, 3, 4, 5, 6, out _, out _));
            Assert.IsTrue(DriverAPI.TryReadNvidiaGpuMemoryTemperatures(backend, 0, 1, 2, 3, out _, out _));
            Assert.IsTrue(DriverAPI.TryReadAmdGpuMemoryTemperatures(backend, 0, 1, 2, 3, out _, out _));
        }

        /// <summary>
        /// Checks that the device forwards requests to its backend until it is disposed.
        /// </summary>
        [TestMethod]
        public void DriverDeviceDelegatesOperationsAndEnforcesLifetime()
        {
            // Arrange
            var backend = new PassThroughBackend();

            using var device = new DriverDevice(backend);

            // Act and assert
            var target = new CPULogicalProcessorTarget(0, 0);

            Assert.AreSame(backend, device.Backend);

            Assert.AreEqual(backend.ExtractedFilePath, device.ExtractedNativeFilePath);
            Assert.AreEqual(backend.ExtractedFilePath, device.ExtractedDriverPath    );

            Assert.IsTrue(device.TryGetVersion(out _, out _));
            Assert.IsTrue(device.TryDetectMainboardChips(out _, out _));

            Assert.IsTrue(device.TryGetMainboardChipIdentificationResults(out var chips, out _));
            Assert.AreEqual(0, chips.Count);

            Assert.IsTrue(device.TryRegisterMainboardChipTransport(new MainboardChipInfo(), out _, out _));
            Assert.IsTrue(device.TryExecuteCPUID(target, 1, 0, out _, out _));

            Assert.IsTrue(device.TryReadMSR(target, 1, out _, out _));

            Assert.IsTrue(device.TryWriteMSR(target, 1, 2, out _));

            Assert.IsTrue(device.TryMeasureCPUClock(target, CPUClockMeasurementKind.TimestampCounter, 100, out _, out _));

            Assert.IsTrue(device.TryMeasureIntelLastLevelCacheMisses(target, 100, out var cacheMisses, out _));
            Assert.AreEqual(CPUClockMeasurementKind.IntelLastLevelCacheMisses, cacheMisses.Kind);

            var oc = CPUIntelOcMailboxPacket.Create(target, 1, 2, 3, 4, 5);
            Assert.IsTrue(device.TryReadIntelOcMailbox(oc, out _, out _));
            Assert.IsTrue(device.TryWriteIntelOcMailbox(oc, out _, out _));

            var bios = CPUIntelBiosMailboxPacket.Create(target, 1, 2, 3, 4);
            Assert.IsTrue(device.TryReadIntelBiosMailbox(bios, out _, out _));
            Assert.IsTrue(device.TryWriteIntelBiosMailbox(bios, out _, out _));

            var mchbar = CPUIntelMchbarMailboxPacket.Create(0, 1, 2, 3, 4, 5, 6, 7, 8);
            Assert.IsTrue(device.TryReadIntelMCHBARMailbox(mchbar, out _, out _));
            Assert.IsTrue(device.TryWriteIntelMCHBARMailbox(mchbar, out _, out _));

            var pci = CPUIntelPciMailboxPacket.Create(0, 1, 2, 3, 4, 5, 6, 7, 8, 9);
            Assert.IsTrue(device.TryReadIntelPCIMailbox(pci, out _, out _));
            Assert.IsTrue(device.TryWriteIntelPCIMailbox(pci, out _, out _));

            var dmr = CPUIntelDmrMailboxPacket.Create(1, 2, 3, 4, 5);
            Assert.IsTrue(device.TryReadIntelDMRMailbox(dmr, out _, out _));
            Assert.IsTrue(device.TryWriteIntelDMRMailbox(dmr, out _, out _));

            var mchbarRead = CPUIntelMchbarReadPacket.Create(0, 1, 2, 3, 4, 4, 8);
            Assert.IsTrue(device.TryReadIntelMCHBAR(mchbarRead, out _, out _));

            var sideband = CPUIntelSidebandPacket.Create(target, 0, 1, 2, 3, 4, 5, 4, CPURegisterOperation.Read);
            Assert.IsTrue(device.TryReadIntelSideband(sideband, out _, out _));
            Assert.IsTrue(device.TryGetAmdPMTConfiguration(1, out _, out _));

            Assert.IsTrue(device.TryReadAmdSMN(1, 2, out _, out _));

            Assert.IsTrue(device.TryWriteAmdSMN(1, 2, 3, out _));
            Assert.IsTrue(device.TryExecuteAmdSMUCommand(CPUAmdSmuPacket.Create(1, 2, 3, 4, 5, new uint[] { 6 }, 1, 100), out _, out _));
            Assert.IsTrue(device.TryReadAmdFCH(1, 1, out _, out _));
            Assert.IsTrue(device.TryWriteAmdFCH(1, 1, 2, out _));
            Assert.IsTrue(device.TryReadAmdPciConfig(1, 2, 3, 4, 4, out _, out _));

            Assert.IsTrue(device.TryReadAmdLegacyThermtrip(1, 2, out _, out _));

            Assert.IsTrue(device.TryReadAmdLegacyCstateResidency(out _, out _));

            Assert.IsTrue(device.TryReadPCCT(1, 2, 4, out var pcct, out _));
            CollectionAssert.AreEqual(new byte[4], pcct);

            var plr = CPUTpmiPlrPacket.Create(0, 1, 2, 3, 4, 100);
            Assert.IsTrue(device.TryReadTPMIPLR(plr, out _, out _));
            Assert.IsTrue(device.TryClearTPMIPLR(plr, out _, out _));

            var smBus = SMBusTransferPacket.Create();
            Assert.IsTrue(device.TryReadHardwareAccessValue(DriverHardwareAccessSpace.IoPort, 1, 2, 1, out _, out _));
            Assert.IsTrue(device.TryWriteHardwareAccessValue(DriverHardwareAccessSpace.IoPort, 1, 2, 1, 3, out _));

            Assert.IsFalse(device.TryExecuteSmiCall((byte)1, 2, out _, out _));
            Assert.IsFalse(device.TryExecuteSmiCall((ushort)1, 2, out _, out _));
            Assert.IsFalse(device.TryExecuteSmiCall(1, 2, 3, out _, out _));

            Assert.IsTrue(device.TryWriteSmiCall((byte)1, 2, 3, out _));
            Assert.IsTrue(device.TryWriteSmiCall((ushort)1, 2, out _));
            Assert.IsTrue(device.TryWriteSmiCall(1, 2, 3, out _));
            Assert.IsTrue(device.TryWriteSmiCall(1, 2, 3, 4, out _));

            Assert.IsTrue(device.TryReadEmbeddedControllerMmioValue(EmbeddedControllerMmioReadKind.IntelPciBar, 1, 4, out _, out _));

            if (!PlatformOperatingSystem.IsLinux())
            {
                Assert.IsTrue(device.TryReadChromeOsEcSensorMemoryMap(out var chromeOsEcData, out _));
                Assert.AreEqual(32, chromeOsEcData.Length);
                Assert.IsFalse(device.TryReadChromeOsEcTemperatureSensorName(0, out _, out _));
            }

            Assert.IsTrue(device.TryReadEmbeddedControllerCommandByte(0, 1, 2, out _, out _));

            Assert.IsTrue(device.TryWriteEmbeddedControllerCommandByte(0, 1, 2, out _));

            Assert.IsFalse(device.TryAcquireGigabyteIteController(out var enabled, out _));
            Assert.IsFalse(enabled);
            Assert.IsFalse(device.TrySetGigabyteIteControllerEnabled(true, out _));
            Assert.IsTrue (device.TryReleaseGigabyteIteController(out _));

            Assert.IsTrue(device.TryReadMainboardChipConfiguration(0x2E, MainboardChipConfigurationMode.IteLegacy, 1, 2, out _, out _));
            Assert.IsTrue(device.TryDisableNuvotonHardwareMonitorIoSpaceLock(0x2E, 0x1234, out _));
            Assert.IsTrue(device.TryReadMainboardChipRegister(0, MainboardChipRegisterSpace.Configuration, 1, 2, MainboardChipRegisterAccessFlags.UseBank, out _, out _));
            Assert.IsTrue(device.TryWriteMainboardChipRegister(0, MainboardChipRegisterSpace.Configuration, 1, 2, 3, MainboardChipRegisterAccessFlags.UseBank, out _));

            Assert.IsTrue(device.TryGetSMBusIdentificationResults(out var controllers, out _));
            Assert.AreEqual(0, controllers.Count);
            Assert.IsTrue(device.TryGetSMBusCandidateResults(out var candidates, out _));
            Assert.AreEqual(0, candidates.Count);

            Assert.IsTrue(device.TryActivateExperimentalSMBusControllers(out _));

            Assert.IsTrue(device.TryReadSMBus(ref smBus, out _, out _));
            Assert.IsTrue(device.TryReadSMBus(ref smBus, out var readError, out _));
            Assert.AreEqual(0, readError);

            Assert.IsTrue(device.TryWriteSMBus(smBus, out _, out _));
            Assert.IsTrue(device.TryWriteSMBus(smBus, out var writeError, out _));
            Assert.AreEqual(0, writeError);

            Assert.IsTrue(device.TryReadNvidiaGpuThermalRegisters(0, 1, 2, 3, out _, out _));

            Assert.IsTrue(device.TryReadNvidiaGpuI2CByte(0, 1, 2, 3, 4, 5, 6, out _, out _));
            Assert.IsTrue(device.TryReadNvidiaGpuMemoryTemperatures(0, 1, 2, 3, out _, out _));
            Assert.IsTrue(device.TryReadAmdGpuMemoryTemperatures(0, 1, 2, 3, out _, out _));

            device.Dispose();
            device.Dispose();

            Assert.Throws<ObjectDisposedException>(() => device.TryGetVersion(out _, out _));
            Assert.Throws<ObjectDisposedException>(() => device.TryReadChromeOsEcSensorMemoryMap(out _, out _));
            Assert.Throws<ObjectDisposedException>(() => device.TryReadChromeOsEcTemperatureSensorName(0, out _, out _));

            Assert.AreEqual(1, backend.DisposeCount);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Checks the Cedar request and supplies synthetic telemetry fields.
        /// </summary>
        private sealed class CedarGpuTelemetryBackend : SimulatedHardwareBackend
        {
            #region Constructor

            /// <summary>
            /// Selects the response length and availability of the display-I/O reading.
            /// </summary>
            /// <param name="completeResponse">Whether to return the complete packet.</param>
            /// <param name="dispIOAvailable">Whether to mark the display-I/O measurement valid.</param>
            public CedarGpuTelemetryBackend(bool completeResponse, bool dispIOAvailable)
            {
                _completeResponse = completeResponse;
                _dispIOAvailable  = dispIOAvailable;
            }

            #endregion

            #region Fields

            /// <summary>
            /// Indicates whether the fake backend returns the full response.
            /// </summary>
            private readonly bool _completeResponse;

            /// <summary>
            /// Controls the presence of the display-I/O measurement in the response.
            /// </summary>
            private readonly bool _dispIOAvailable;

            #endregion

            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => "in-memory";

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
                Assert.AreEqual(0x80006310u, controlCode);
                Assert.AreEqual(40u, inputBufferSize);
                Assert.AreEqual(40u, outputBufferSize);
                Assert.AreEqual(16, Marshal.OffsetOf<AmdCedarGpuTelemetryPacket>(nameof(AmdCedarGpuTelemetryPacket.Fields)).ToInt32());

                var packet = Marshal.PtrToStructure<AmdCedarGpuTelemetryPacket>(inputBuffer);

                Assert.AreEqual(40u, packet.Size);
                Assert.AreEqual(1u, packet.Version);
                Assert.AreEqual((ushort)0, packet.Segment);
                Assert.AreEqual((byte)1  , packet.Bus);
                Assert.AreEqual((byte)2  , packet.Device);
                Assert.AreEqual((byte)3  , packet.Function);
                Assert.AreEqual((byte)0  , packet.Reserved0);
                Assert.AreEqual((ushort)0, packet.Reserved1);

                packet.Fields = AmdCedarGpuTelemetryFields.ThermalDiodeTemperature
                              | AmdCedarGpuTelemetryFields.EngineClock
                              | AmdCedarGpuTelemetryFields.MemoryClock
                              | AmdCedarGpuTelemetryFields.FanPWM;

                if (_dispIOAvailable)
                {
                    packet.Fields |= AmdCedarGpuTelemetryFields.DispIOTemperature;
                }

                packet.DispIOHalfDegreesCelsius   = -1;
                packet.ThermalDiodeDegreesCelsius = 46;
                packet.EngineClockKilohertz       = 648000;
                packet.MemoryClockKilohertz       = 405125;
                packet.FanPWMBasisPoints          = 0;

                Marshal.StructureToPtr(packet, outputBuffer, false);

                bytesReturned = _completeResponse ? outputBufferSize : outputBufferSize - 1;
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
        /// Supplies two deterministic MSR results through the binary batch buffer.
        /// </summary>
        private sealed class MSRBatchBackend : SimulatedHardwareBackend
        {
            #region Constructor

            /// <summary>
            /// Initializes a backend with either a matching or mismatched second response register.
            /// </summary>
            /// <param name="changeSecondRegister">Whether to replace the second response address.</param>
            public MSRBatchBackend(bool changeSecondRegister)
            {
                _changeSecondRegister = changeSecondRegister;
            }

            #endregion

            #region Fields

            /// <summary>
            /// Holds the synthetic access-denied NTSTATUS.
            /// </summary>
            public const int AccessDeniedStatus = unchecked((int)0xC0000022);

            /// <summary>
            /// Controls whether the second result uses a different register.
            /// </summary>
            private readonly bool _changeSecondRegister;

            #endregion

            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => "in-memory";

            /// <summary>
            /// Gets the number of received control requests.
            /// </summary>
            public int CallCount { get; private set; }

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
                ++CallCount;

                // Check the native frame and fill its two entries.
                Assert.AreEqual(0x80006178u, controlCode);
                Assert.AreEqual(48u, inputBufferSize);
                Assert.AreEqual(48u, outputBufferSize);
                Assert.AreEqual(inputBuffer, outputBuffer);
                Assert.AreEqual(1, Marshal.ReadInt32(inputBuffer, 4));
                Assert.AreEqual((short)1, Marshal.ReadInt16(inputBuffer, 8));
                Assert.AreEqual((short)2, Marshal.ReadInt16(inputBuffer, 10));
                Assert.AreEqual(2, Marshal.ReadInt32(inputBuffer, 12));
                Assert.AreEqual(0x10, Marshal.ReadInt32(inputBuffer, 16));
                Assert.AreEqual(0xE8, Marshal.ReadInt32(inputBuffer, 32));

                Marshal.StructureToPtr(new CPUMsrReadResult(0x10, 0, 123), IntPtr.Add(outputBuffer, 16), false);
                Marshal.StructureToPtr(new CPUMsrReadResult(_changeSecondRegister ? 0xE7u : 0xE8u, AccessDeniedStatus, 0), IntPtr.Add(outputBuffer, 32), false);

                bytesReturned = outputBufferSize;
                errorCode = 0;

                return true;
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
            }

            #endregion
        }

        /// <summary>
        /// Echoes request packets into response buffers for API tests.
        /// </summary>
        sealed class PassThroughBackend : SimulatedHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => "in-memory";

            /// <summary>
            /// Gets the number of received control calls.
            /// </summary>
            public int CallCount { get; private set; }

            /// <summary>
            /// Gets the number of dispose calls.
            /// </summary>
            public int DisposeCount { get; private set; }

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
                ++CallCount;
                bytesReturned = outputBufferSize;
                errorCode     = 0;

                if (inputBuffer != IntPtr.Zero && outputBuffer != IntPtr.Zero)
                {
                    var length = checked((int)Math.Min(inputBufferSize, outputBufferSize));
                    var data   = new byte[length];

                    Marshal.Copy(inputBuffer, data, 0, length);
                    Marshal.Copy(data, 0, outputBuffer, length);
                }

                return true;
            }

            /// <inheritdoc/>
            public override void Dispose()
            {
                ++DisposeCount;
            }

            #endregion
        }

        #endregion
    }
}
