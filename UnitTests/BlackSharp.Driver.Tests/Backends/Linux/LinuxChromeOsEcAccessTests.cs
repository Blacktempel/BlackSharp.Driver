// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends.Linux;
using BlackSharp.Driver.Interop;

namespace BlackSharp.Driver.Tests.Backends.Linux
{
    /// <summary>
    /// Verifies ChromeOS EC Linux ioctl packets using a simulated controller.
    /// </summary>
    [TestClass]
    public sealed class LinuxChromeOsEcAccessTests
    {
        #region Public

        /// <summary>
        /// Verifies the direct memory-map ioctl layout and complete response.
        /// </summary>
        [TestMethod]
        public void DirectMemoryMapReadUsesKernelIoctl()
        {
            // Arrange
            var systemCalls = new TestSystemCalls();
            var access      = new LinuxChromeOsEcAccess(systemCalls);

            // Act
            var success = access.TryReadSensorMemoryMap(out var data, out _);

            // Assert
            Assert.IsTrue(success);
            Assert.AreEqual(0xC108EC01u, systemCalls.LastRequest.ToUInt32());
            Assert.AreEqual(264, systemCalls.LastPacket.Length);

            Assert.AreEqual((uint)ChromeOsEcConstants.SensorMemoryMapLength, BitConverter.ToUInt32(systemCalls.LastPacket, 4));
            Assert.AreEqual(ChromeOsEcConstants.SensorMemoryMapLength, data.Length);

            Assert.AreEqual((byte)100, data[0]);
            Assert.AreEqual(1, systemCalls.CloseCount);

            Assert.IsFalse(access.LastIoctlFailure.HasValue);
        }

        /// <summary>
        /// Verifies the read-only host-command fallback when direct mapping is unavailable.
        /// </summary>
        [TestMethod]
        public void HostCommandFallbackReadsMemoryMap()
        {
            // Arrange
            var systemCalls = new TestSystemCalls { FailDirectMemoryRead = true };
            var access      = new LinuxChromeOsEcAccess(systemCalls);

            // Act
            var success = access.TryReadSensorMemoryMap(out var data, out _);

            // Assert
            Assert.IsTrue(success);

            Assert.AreEqual(0xC014EC00u, systemCalls.LastRequest.ToUInt32());
            Assert.AreEqual(7u, BitConverter.ToUInt32(systemCalls.LastPacket, 4));
            Assert.AreEqual(2u, BitConverter.ToUInt32(systemCalls.LastPacket, 8));
            Assert.AreEqual((uint)ChromeOsEcConstants.SensorMemoryMapLength, BitConverter.ToUInt32(systemCalls.LastPacket, 12));
            Assert.AreEqual((byte)0, systemCalls.LastPacket[20]);
            Assert.AreEqual((byte)ChromeOsEcConstants.SensorMemoryMapLength, systemCalls.LastPacket[21]);
            Assert.AreEqual((byte)100, data[0]);
            Assert.AreEqual(1, systemCalls.CloseCount);

            Assert.IsFalse(access.LastIoctlFailure.HasValue);
        }

        /// <summary>
        /// Verifies rejection of short direct reads as incomplete sensor maps.
        /// </summary>
        [TestMethod]
        public void ShortDirectReadFallsBackToHostCommand()
        {
            // Arrange
            var systemCalls = new TestSystemCalls { DirectReadLength = 10 };
            var access      = new LinuxChromeOsEcAccess(systemCalls);

            // Act
            var success = access.TryReadSensorMemoryMap(out var data, out _);

            // Assert
            Assert.IsTrue(success);

            Assert.AreEqual(0xC014EC00u, systemCalls.LastRequest.ToUInt32());
            Assert.AreEqual(ChromeOsEcConstants.SensorMemoryMapLength, data.Length);
            Assert.AreEqual((byte)100, data[0]);

            Assert.IsFalse(access.LastIoctlFailure.HasValue);
        }

        /// <summary>
        /// Verifies rejection of invalid sensor indices, sensor-name requests and descriptor cleanup.
        /// </summary>
        [TestMethod]
        public void TemperatureNameCommandUsesBoundedIndex()
        {
            // Arrange
            var systemCalls = new TestSystemCalls();
            var access      = new LinuxChromeOsEcAccess(systemCalls);

            // Act
            var invalidIndexSucceeded = access.TryReadTemperatureSensorName(ChromeOsEcConstants.TemperatureSensorCount, out _, out _);
            var opensAfterInvalidIndex = systemCalls.OpenCount;
            var validIndexSucceeded   = access.TryReadTemperatureSensorName(23, out var data, out _);

            // Assert
            Assert.IsFalse(invalidIndexSucceeded);

            Assert.AreEqual(0, opensAfterInvalidIndex);

            Assert.IsTrue(validIndexSucceeded);

            Assert.AreEqual(0xC014EC00u, systemCalls.LastRequest.ToUInt32());
            Assert.AreEqual(0x70u, BitConverter.ToUInt32(systemCalls.LastPacket, 4));
            Assert.AreEqual(1u, BitConverter.ToUInt32(systemCalls.LastPacket, 8));
            Assert.AreEqual(33u, BitConverter.ToUInt32(systemCalls.LastPacket, 12));
            Assert.AreEqual((byte)23, systemCalls.LastPacket[20]);
            Assert.AreEqual(ChromeOsEcConstants.TemperatureSensorNameLength, data.Length);
            Assert.AreEqual((byte)'C', data[0]);
            Assert.AreEqual(1, systemCalls.CloseCount);
        }

        /// <summary>
        /// Verifies empty failure results and descriptor cleanup after EC command errors.
        /// </summary>
        [TestMethod]
        public void FailedTemperatureNameCommandClosesDescriptor()
        {
            // Arrange
            var systemCalls = new TestSystemCalls { CommandResult = 1 };
            var access      = new LinuxChromeOsEcAccess(systemCalls);

            // Act
            var success = access.TryReadTemperatureSensorName(0, out var data, out _);

            // Assert
            Assert.IsFalse(success);

            Assert.IsEmpty(data);

            Assert.AreEqual(1, systemCalls.CloseCount);

            Assert.IsTrue(access.LastIoctlFailure.HasValue);
            Assert.IsTrue(access.LastIoctlFailure.Value.IsInvalidResponse);

            Assert.AreEqual(1, access.LastIoctlFailure.Value.DeviceStatusCode);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Supplies deterministic cros_ec ioctl responses.
        /// </summary>
        private sealed class TestSystemCalls : ILinuxChromeOsEcSystemCalls
        {
            #region Properties

            /// <summary>
            /// Gets or sets whether the direct memory-map ioctl fails.
            /// </summary>
            public bool FailDirectMemoryRead { get; set; }

            /// <summary>
            /// Gets or sets the byte count returned by a direct memory-map read.
            /// </summary>
            public int DirectReadLength { get; set; } = ChromeOsEcConstants.SensorMemoryMapLength;

            /// <summary>
            /// Gets or sets the firmware result for a host command.
            /// </summary>
            public uint CommandResult { get; set; }

            /// <summary>
            /// Gets the number of open calls.
            /// </summary>
            public int OpenCount { get; private set; }

            /// <summary>
            /// Gets the number of close calls.
            /// </summary>
            public int CloseCount { get; private set; }

            /// <summary>
            /// Gets the last ioctl number.
            /// </summary>
            public UIntPtr LastRequest { get; private set; }

            /// <summary>
            /// Gets the last ioctl request packet before the response was written.
            /// </summary>
            public byte[] LastPacket { get; private set; }

            #endregion

            #region Public

            /// <inheritdoc/>
            public int Open()
            {
                ++OpenCount;

                return 5;
            }

            /// <inheritdoc/>
            public int Ioctl(int descriptor, UIntPtr request, byte[] packet)
            {
                Assert.AreEqual(5, descriptor);

                LastRequest = request;
                LastPacket  = (byte[])packet.Clone();

                if (request.ToUInt32() == 0xC108EC01u)
                {
                    if (FailDirectMemoryRead)
                    {
                        return -1;
                    }

                    packet[8] = 100;

                    return DirectReadLength;
                }

                if (request.ToUInt32() != 0xC014EC00u)
                {
                    return -1;
                }

                var command = BitConverter.ToUInt32(packet, 4);
                Buffer.BlockCopy(BitConverter.GetBytes(CommandResult), 0, packet, 16, sizeof(uint));

                if (command == 7)
                {
                    packet[20] = 100;

                    return ChromeOsEcConstants.SensorMemoryMapLength;
                }

                packet[20] = (byte)'C';

                return ChromeOsEcConstants.TemperatureSensorNameLength + 1;
            }

            /// <inheritdoc/>
            public void Close(int descriptor)
            {
                Assert.AreEqual(5, descriptor);

                ++CloseCount;
            }

            #endregion
        }

        #endregion
    }
}
