// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop.Structures;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies the managed packet exchanged with the Atlantic-2 thermal driver request.
    /// </summary>
    [TestClass]
    public sealed class AquantiaThermalDriverAPITests
    {
        #region Fields

        /// <summary>
        /// Identifies the read-only HAWK network thermal control request.
        /// </summary>
        private const uint ThermalControlCode = 0x80006400;

        #endregion

        #region Public

        /// <summary>
        /// Verifies the request layout, returned PCI identity and temperature.
        /// </summary>
        [TestMethod]
        public void ReadsTemperatureAndIdentityThroughHawk()
        {
            // Arrange
            using var backend = new ThermalBackend();
            using var device = new DriverDevice(backend);

            // Act
            var succeeded = device.TryReadAquantiaTemperature(2, out var reading, out _);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.AreEqual(ThermalControlCode, backend.LastControlCode);
            Assert.AreEqual(2U, backend.LastIndex);
            Assert.AreEqual(0x00000600U, reading.PciAddress);
            Assert.AreEqual((ushort)0x14C0, reading.DeviceID);
            Assert.AreEqual(48, reading.TemperatureCelsius);
        }

        /// <summary>
        /// Verifies that a known adapter is selected by its stable PCI address.
        /// </summary>
        [TestMethod]
        public void ReadsPreviouslyDiscoveredAdapterByPciAddress()
        {
            // Arrange
            using var backend = new ThermalBackend();
            using var device = new DriverDevice(backend);

            // Act
            var succeeded = device.TryReadAquantiaTemperatureByPciAddress(0x00000600U, out var reading, out _);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.AreEqual(AquantiaThermalPacket.PciAddressLookupIndex, backend.LastIndex);
            Assert.AreEqual(0x00000600U, backend.LastPciAddress);
            Assert.AreEqual(0x00000600U, reading.PciAddress);
        }

        /// <summary>
        /// Verifies that the managed packet matches the six native 32-bit fields.
        /// </summary>
        [TestMethod]
        public void PacketMatchesNativeLayout()
        {
            // Arrange
            var packet = AquantiaThermalPacket.CreateForIndex(2);

            // Act
            var size = Marshal.SizeOf<AquantiaThermalPacket>();

            // Assert
            Assert.AreEqual(24, size);
            Assert.AreEqual(24U, packet.Size);
            Assert.AreEqual(0L, Marshal.OffsetOf<AquantiaThermalPacket>(nameof(AquantiaThermalPacket.Size)).ToInt64());
            Assert.AreEqual(8L, Marshal.OffsetOf<AquantiaThermalPacket>(nameof(AquantiaThermalPacket.Index)).ToInt64());
            Assert.AreEqual(20L, Marshal.OffsetOf<AquantiaThermalPacket>(nameof(AquantiaThermalPacket.TemperatureCelsius)).ToInt64());
        }

        /// <summary>
        /// Verifies that invalid indexes and incomplete native replies are rejected.
        /// </summary>
        [TestMethod]
        public void RejectsInvalidIndexAndIncompleteReply()
        {
            // Arrange
            using var backend = new ThermalBackend { ReturnedLength = 0 };

            // Act and assert
            Assert.IsFalse(DriverAPI.TryReadAquantiaTemperature(backend, 32, out _, out _));
            Assert.AreEqual(0, backend.CallCount);

            Assert.IsFalse(DriverAPI.TryReadAquantiaTemperature(backend, 0, out _, out _));
            Assert.AreEqual(1, backend.CallCount);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Supplies a deterministic thermal response.
        /// </summary>
        private sealed class ThermalBackend : NativeHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => string.Empty;

            /// <summary>
            /// Gets the number of control requests received.
            /// </summary>
            public int CallCount { get; private set; }

            /// <summary>
            /// Gets the last control request code.
            /// </summary>
            public uint LastControlCode { get; private set; }

            /// <summary>
            /// Gets the last adapter index.
            /// </summary>
            public uint LastIndex { get; private set; }

            /// <summary>
            /// Gets the last selected packed PCI address.
            /// </summary>
            public uint LastPciAddress { get; private set; }

            /// <summary>
            /// Gets or sets the reported native response length.
            /// </summary>
            public uint ReturnedLength { get; set; } = 24;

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

                LastControlCode = controlCode;

                var packet = Marshal.PtrToStructure<AquantiaThermalPacket>(inputBuffer);

                LastIndex      = packet.Index;
                LastPciAddress = packet.PciAddress;

                bytesReturned = ReturnedLength;
                errorCode     = 0;

                Assert.AreEqual(24U, inputBufferSize);
                Assert.AreEqual(24U, outputBufferSize);
                Assert.AreEqual(24U, packet.Size);
                Assert.AreEqual(AquantiaThermalPacket.PacketVersion, packet.Version);

                packet.PciAddress         = 0x00000600;
                packet.DeviceID           = 0x14C0;
                packet.TemperatureCelsius = 48;

                Marshal.StructureToPtr(packet, outputBuffer, false);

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
