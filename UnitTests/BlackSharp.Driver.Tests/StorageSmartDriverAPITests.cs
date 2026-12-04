// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop.Structures;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies SMART request validation, packet layout, and response handling with a test backend.
    /// </summary>
    [TestClass]
    public sealed class StorageSmartDriverAPITests
    {
        #region Fields

        /// <summary>
        /// Identifies the read-only HAWK storage SMART control request.
        /// </summary>
        private const uint StorageSmartControlCode = 0x80006480;

        #endregion

        #region Public

        /// <summary>
        /// Verifies packet marshalling and the complete SMART sector returned by the driver API.
        /// </summary>
        [TestMethod]
        public void ReadsSmartSectorThroughDriverDevice()
        {
            // Arrange
            using var backend = new SmartBackend();
            using var driver  = new DriverDevice(backend);

            // Act
            var succeeded = driver.TryReadStorageSmartPage(3, StorageSmartPacket.ReadDataFeature,
                out var data, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            Assert.AreEqual(StorageSmartControlCode, backend.LastControlCode);
            Assert.AreEqual(3U, backend.LastDiskNumber);

            Assert.HasCount(StorageSmartPacket.SectorSize, data);

            Assert.AreEqual((byte)7, data[0]);
            Assert.AreEqual((byte)9, data[StorageSmartPacket.SectorSize - 1]);
        }

        /// <summary>
        /// Verifies that the managed packet matches the native request and response layout.
        /// </summary>
        [TestMethod]
        public void SmartPacketMatchesNativeLayout()
        {
            // Arrange
            var packet = StorageSmartPacket.Create(3, StorageSmartPacket.ReadDataFeature);

            // Act
            var size = Marshal.SizeOf<StorageSmartPacket>();

            // Assert
            Assert.AreEqual(528, size);
            Assert.AreEqual(528U, packet.Size);
            Assert.AreEqual(3U, packet.DiskNumber);
            Assert.AreEqual((uint)StorageSmartPacket.ReadDataFeature, packet.Feature);

            Assert.HasCount(StorageSmartPacket.SectorSize, packet.Data);

            Assert.AreEqual(16L, Marshal.OffsetOf<StorageSmartPacket>(nameof(StorageSmartPacket.Data)).ToInt64());
        }

        /// <summary>
        /// Verifies that unsupported requests cannot reach a native backend.
        /// </summary>
        [TestMethod]
        public void RejectsMissingBackendAndUnsupportedSmartFeature()
        {
            // Arrange
            const uint diskNumber = 1;

            // Act
            var missingBackend = DriverAPI.TryReadStorageSmartPage(null, diskNumber,
                StorageSmartPacket.ReadDataFeature, out var data, out var failure);

            var unsupportedFeature = DriverAPI.TryReadStorageSmartPage(null, diskNumber,
                0xD8, out _, out _);

            // Assert
            Assert.IsFalse(missingBackend);
            Assert.IsFalse(unsupportedFeature);

            Assert.IsNull(data);
            Assert.IsNull(failure);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Supplies a deterministic SMART sector through an in-memory backend.
        /// </summary>
        private sealed class SmartBackend : NativeHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => string.Empty;

            /// <summary>
            /// Gets the last request code received by the fake backend.
            /// </summary>
            public uint LastControlCode { get; private set; }

            /// <summary>
            /// Gets the last physical disk number received by the fake backend.
            /// </summary>
            public uint LastDiskNumber { get; private set; }

            #endregion

            #region Public

            /// <inheritdoc/>
            public override bool TryControl(uint controlCode, IntPtr inputBuffer, uint inputBufferSize,
                IntPtr outputBuffer, uint outputBufferSize, out uint bytesReturned, out int errorCode)
            {
                var packet = Marshal.PtrToStructure<StorageSmartPacket>(inputBuffer);

                LastControlCode = controlCode;
                LastDiskNumber  = packet.DiskNumber;

                Assert.AreEqual((uint)Marshal.SizeOf<StorageSmartPacket>(), inputBufferSize);
                Assert.AreEqual(inputBufferSize, outputBufferSize);
                Assert.AreEqual(StorageSmartPacket.PacketVersion, packet.Version);
                Assert.AreEqual((uint)StorageSmartPacket.ReadDataFeature, packet.Feature);

                packet.Data[0] = 7;
                packet.Data[StorageSmartPacket.SectorSize - 1] = 9;

                Marshal.StructureToPtr(packet, outputBuffer, false);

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

        #endregion
    }
}
