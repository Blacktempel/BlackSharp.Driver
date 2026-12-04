// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Tests.TestInfrastructure;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies Legion packet layout, request dispatch and managed response validation.
    /// </summary>
    [TestClass]
    public sealed class LenovoLegionDriverAPITests
    {
        #region Public

        /// <summary>
        /// Verifies the forty-byte native ABI and initialized request fields.
        /// </summary>
        [TestMethod]
        public void PacketMatchesNativeLayout()
        {
            // Arrange
            var packet = LenovoLegionEcPacket.Create(LenovoLegionEcOperation.SetTarget, 1, 175, 240);

            // Act
            var size = Marshal.SizeOf<LenovoLegionEcPacket>();

            // Assert
            Assert.AreEqual(40, size);
            Assert.AreEqual(40U, packet.Size);
            Assert.AreEqual(1U, packet.Version);
            Assert.AreEqual(1U, packet.FanIndex);
            Assert.AreEqual(175U, packet.TargetRaw);
            Assert.AreEqual((byte)240, packet.ExpectedMaximumRaw);

            Assert.AreEqual( 8L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.Operation         )).ToInt64());
            Assert.AreEqual(16L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.TargetRaw         )).ToInt64());
            Assert.AreEqual(24L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.Fan1Raw           )).ToInt64());
            Assert.AreEqual(28L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.Fan2Raw           )).ToInt64());
            Assert.AreEqual(32L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.CpuTemperature    )).ToInt64());
            Assert.AreEqual(35L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.Fan1TargetRaw     )).ToInt64());
            Assert.AreEqual(36L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.Fan2TargetRaw     )).ToInt64());
            Assert.AreEqual(37L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.Fan1MaximumRaw    )).ToInt64());
            Assert.AreEqual(38L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.Fan2MaximumRaw    )).ToInt64());
            Assert.AreEqual(39L, Marshal.OffsetOf<LenovoLegionEcPacket>(nameof(LenovoLegionEcPacket.ExpectedMaximumRaw)).ToInt64());
        }

        /// <summary>
        /// Verifies that the device sends the expected Lenovo Legion operation codes and fan arguments.
        /// </summary>
        [TestMethod]
        public void DeviceDispatchesQuerySetRestoreAndRelease()
        {
            // Arrange
            using var backend = new LenovoLegionTestBackend();
            using var device = new DriverDevice(backend);

            // Act and assert
            Assert.IsTrue(device.TryReadLenovoLegionEcState(out var state, out var failure));

            Assert.IsNull(failure);

            Assert.AreEqual(DriverAPI.IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL, backend.ControlCode);
            Assert.AreEqual(LenovoLegionEcOperation.Query, backend.LastRequest.Operation);
            Assert.AreEqual(2300U, state.Fan1Raw);
            Assert.AreEqual(2500U, state.Fan2Raw);
            Assert.AreEqual((byte)52, state.CpuTemperature);
            Assert.AreEqual(byte.MaxValue, state.SensorTemperature);
            Assert.AreEqual((byte)240, state.Fan1MaximumRaw);
            Assert.AreEqual(byte.MaxValue, state.Fan2MaximumRaw);

            Assert.IsTrue(device.TrySetLenovoLegionFanTarget(1, 175, byte.MaxValue, out failure));

            Assert.AreEqual(LenovoLegionEcOperation.SetTarget, backend.LastRequest.Operation);
            Assert.AreEqual(1U, backend.LastRequest.FanIndex);
            Assert.AreEqual(175U, backend.LastRequest.TargetRaw);
            Assert.AreEqual(byte.MaxValue, backend.LastRequest.ExpectedMaximumRaw);

            Assert.IsTrue(device.TryRestoreLenovoLegionFan(1, out failure));

            Assert.AreEqual(LenovoLegionEcOperation.Restore, backend.LastRequest.Operation);
            Assert.AreEqual(1U, backend.LastRequest.FanIndex);
            Assert.AreEqual(0U, backend.LastRequest.TargetRaw);
            Assert.AreEqual((byte)0, backend.LastRequest.ExpectedMaximumRaw);

            Assert.IsTrue(device.TryReleaseLenovoLegionFanControl(out failure));

            Assert.AreEqual(LenovoLegionEcOperation.Release, backend.LastRequest.Operation);
            Assert.AreEqual(4, backend.Calls);
        }

        /// <summary>
        /// Verifies that invalid fan indexes and missing expected table points never reach the transport.
        /// </summary>
        [TestMethod]
        public void RejectsInvalidChannelAndMissingExpectedMaximumBeforeTransport()
        {
            // Arrange
            using var backend = new LenovoLegionTestBackend();

            // Act and assert
            Assert.IsFalse(DriverAPI.TrySetLenovoLegionFanTarget(backend, 2, 50, 240, out _));
            Assert.IsFalse(DriverAPI.TrySetLenovoLegionFanTarget(backend, 0, 50, 0, out _));
            Assert.IsFalse(DriverAPI.TryRestoreLenovoLegionFan(backend, byte.MaxValue, out _));

            Assert.AreEqual(0, backend.Calls);
        }

        /// <summary>
        /// Verifies that raw byte targets are passed unchanged to the native controller.
        /// </summary>
        /// <param name="targetRaw">The raw target byte.</param>
        [TestMethod]
        [DataRow((byte)0)]
        [DataRow((byte)101)]
        [DataRow(byte.MaxValue)]
        public void RawTargetsUseTheirFullByteRange(byte targetRaw)
        {
            // Arrange
            using var backend = new LenovoLegionTestBackend();

            // Act
            var succeeded = DriverAPI.TrySetLenovoLegionFanTarget(backend, 0, targetRaw, byte.MaxValue, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            Assert.AreEqual((uint)targetRaw, backend.LastRequest.TargetRaw);
            Assert.AreEqual(byte.MaxValue, backend.LastRequest.ExpectedMaximumRaw);
            Assert.AreEqual(1, backend.Calls);
        }

        /// <summary>
        /// Verifies that transport errors and incorrectly sized packets produce structured failures.
        /// </summary>
        /// <param name="returnedLength">The incorrectly reported response length in bytes.</param>
        [TestMethod]
        [DataRow(39U)]
        [DataRow(41U)]
        public void ReportsTransportFailureAndInvalidReplyLength(uint returnedLength)
        {
            // Arrange
            using var backend = new LenovoLegionTestBackend { Error = 5 };

            // Act
            var transportSucceeded = DriverAPI.TryReadLenovoLegionEcState(backend, out _, out var transportFailure);

            backend.Error = 0;
            backend.ReturnedLength = returnedLength;

            var truncatedSucceeded = DriverAPI.TryReadLenovoLegionEcState(backend, out _, out var truncatedFailure);

            // Assert
            Assert.IsFalse(transportSucceeded);
            Assert.IsTrue(transportFailure.HasValue);

            Assert.AreEqual(5, transportFailure.Value.NativeErrorCode);

            Assert.IsFalse(truncatedSucceeded);
            Assert.IsTrue(truncatedFailure.HasValue);
        }

        /// <summary>
        /// Verifies that a set response must preserve the expected table point supplied in its request.
        /// </summary>
        [TestMethod]
        public void RejectsChangedExpectedMaximumInSetResponse()
        {
            // Arrange
            var response = LenovoLegionEcPacket.Create(LenovoLegionEcOperation.SetTarget, 0, 20, 239);
            using var backend = new LenovoLegionTestBackend { Response = response };

            // Act
            var succeeded = DriverAPI.TrySetLenovoLegionFanTarget(backend, 0, 20, 240, out var failure);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsTrue(failure.HasValue);

            Assert.AreEqual((byte)240, backend.LastRequest.ExpectedMaximumRaw);
        }

        /// <summary>
        /// Verifies rejection of invalid metadata, request echoes and oversized fan register values.
        /// </summary>
        /// <param name="fieldName">The response field to corrupt.</param>
        /// <param name="value">The invalid field value.</param>
        [TestMethod]
        [DataRow(nameof(LenovoLegionEcPacket.Size              ), 39U)]
        [DataRow(nameof(LenovoLegionEcPacket.Version           ), 0U)]
        [DataRow(nameof(LenovoLegionEcPacket.Version           ), 2U)]
        [DataRow(nameof(LenovoLegionEcPacket.Version           ), 3U)]
        [DataRow(nameof(LenovoLegionEcPacket.Operation         ), 1U)]
        [DataRow(nameof(LenovoLegionEcPacket.FanIndex          ), 1U)]
        [DataRow(nameof(LenovoLegionEcPacket.TargetRaw         ), 1U)]
        [DataRow(nameof(LenovoLegionEcPacket.ManualMask        ), 4U)]
        [DataRow(nameof(LenovoLegionEcPacket.Fan1Raw           ), 65536U)]
        [DataRow(nameof(LenovoLegionEcPacket.Fan2Raw           ), 65536U)]
        [DataRow(nameof(LenovoLegionEcPacket.ExpectedMaximumRaw), 1U)]
        public void RejectsMalformedResponse(string fieldName, uint value)
        {
            // Arrange
            using var backend = new LenovoLegionTestBackend();

            var packet = LenovoLegionEcPacket.Create(LenovoLegionEcOperation.Query);

            switch (fieldName)
            {
                case nameof(LenovoLegionEcPacket.Size):
                    packet.Size = value;
                    break;
                case nameof(LenovoLegionEcPacket.Version):
                    packet.Version = value;
                    break;
                case nameof(LenovoLegionEcPacket.Operation):
                    packet.Operation = (LenovoLegionEcOperation)value;
                    break;
                case nameof(LenovoLegionEcPacket.FanIndex):
                    packet.FanIndex = value;
                    break;
                case nameof(LenovoLegionEcPacket.TargetRaw):
                    packet.TargetRaw = value;
                    break;
                case nameof(LenovoLegionEcPacket.ManualMask):
                    packet.ManualMask = value;
                    break;
                case nameof(LenovoLegionEcPacket.Fan1Raw):
                    packet.Fan1Raw = value;
                    break;
                case nameof(LenovoLegionEcPacket.Fan2Raw):
                    packet.Fan2Raw = value;
                    break;
                case nameof(LenovoLegionEcPacket.ExpectedMaximumRaw):
                    packet.ExpectedMaximumRaw = (byte)value;
                    break;
                default:
                    throw new ArgumentException("Unknown response field.", nameof(fieldName));
            }

            backend.Response = packet;

            // Act
            var succeeded = DriverAPI.TryReadLenovoLegionEcState(backend, out _, out var failure);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.IsTrue(failure.HasValue);
            Assert.AreEqual(1, backend.Calls);
        }

        /// <summary>
        /// Verifies that raw register payloads retain their full native ranges.
        /// </summary>
        /// <param name="fanRaw">The unconverted sixteen-bit fan register value.</param>
        /// <param name="registerByte">The unconverted temperature and target register byte.</param>
        [TestMethod]
        [DataRow(0U, (byte)0)]
        [DataRow(10001U, (byte)126)]
        [DataRow(40000U, (byte)200)]
        [DataRow(65535U, (byte)254)]
        [DataRow(65535U, byte.MaxValue)]
        public void PreservesRawRegisterPayloads(uint fanRaw, byte registerByte)
        {
            // Arrange
            var packet = LenovoLegionEcPacket.Create(LenovoLegionEcOperation.Query);
            packet.Fan1Raw           = fanRaw;
            packet.Fan2Raw           = fanRaw;
            packet.CpuTemperature    = registerByte;
            packet.GpuTemperature    = registerByte;
            packet.SensorTemperature = registerByte;
            packet.Fan1TargetRaw     = registerByte;
            packet.Fan2TargetRaw     = registerByte;
            packet.Fan1MaximumRaw    = registerByte;
            packet.Fan2MaximumRaw    = registerByte;
            packet.ManualMask        = 3;

            using var backend = new LenovoLegionTestBackend { Response = packet };

            // Act
            var succeeded = DriverAPI.TryReadLenovoLegionEcState(backend, out var state, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            Assert.AreEqual(fanRaw, state.Fan1Raw);
            Assert.AreEqual(fanRaw, state.Fan2Raw);
            Assert.AreEqual(registerByte, state.CpuTemperature);
            Assert.AreEqual(registerByte, state.GpuTemperature);
            Assert.AreEqual(registerByte, state.SensorTemperature);
            Assert.AreEqual(registerByte, state.Fan1TargetRaw);
            Assert.AreEqual(registerByte, state.Fan2TargetRaw);
            Assert.AreEqual(registerByte, state.Fan1MaximumRaw);
            Assert.AreEqual(registerByte, state.Fan2MaximumRaw);
            Assert.AreEqual(3U, state.ManualMask);
        }

        /// <summary>
        /// Verifies that no controller operation can use an already disposed device.
        /// </summary>
        [TestMethod]
        public void DisposedDeviceRejectsEveryOperation()
        {
            // Arrange
            using var backend = new LenovoLegionTestBackend();

            var device = new DriverDevice(backend);
            device.Dispose();

            // Act and assert
            Assert.Throws<ObjectDisposedException>(() => device.TryReadLenovoLegionEcState(out _, out _));
            Assert.Throws<ObjectDisposedException>(() => device.TrySetLenovoLegionFanTarget(0, 50, 240, out _));
            Assert.Throws<ObjectDisposedException>(() => device.TryRestoreLenovoLegionFan(0, out _));
            Assert.Throws<ObjectDisposedException>(() => device.TryReleaseLenovoLegionFanControl(out _));

            Assert.AreEqual(0, backend.Calls);
        }

        #endregion
    }
}
