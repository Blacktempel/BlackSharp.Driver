// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Devices;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies the managed HAWK protocol for Windows ACPI thermal-zone reads.
    /// </summary>
    [TestClass]
    public sealed class AcpiThermalDriverAPITests
    {
        #region Fields

        /// <summary>
        /// Provides a representative Windows ACPI thermal-zone device-interface path.
        /// </summary>
        private const string ThermalZonePath = @"\\?\ACPI#ThermalZone#TZ00#{4afa3d51-74a7-11d0-be5e-00a0c9062857}";

        /// <summary>
        /// Identifies the read-only HAWK ACPI thermal-zone control request.
        /// </summary>
        private const uint ThermalZoneReadControlCode = 0x80006380;

        #endregion

        #region Public

        /// <summary>
        /// Checks that the device sends the requested ACPI interface path and returns its temperature.
        /// </summary>
        [TestMethod]
        public void ReadsTemperatureThroughHawk()
        {
            // Arrange
            using var backend = new ThermalZoneBackend();
            using var device  = new DriverDevice(backend);

            // Act
            var succeeded = device.TryReadAcpiThermalZoneTemperature(ThermalZonePath, out var decikelvin, out _);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.AreEqual(3156U, decikelvin);
            Assert.AreEqual(1, backend.CallCount);
            Assert.AreEqual(ThermalZonePath, backend.LastPath);
            Assert.AreEqual(ThermalZoneReadControlCode, backend.LastControlCode);
            Assert.AreEqual((uint)((ThermalZonePath.Length + 1) * sizeof(char)), backend.LastInputLength);
        }

        /// <summary>
        /// Verifies that invalid paths are rejected.
        /// </summary>
        [TestMethod]
        public void RejectsPathsOutsideTheThermalZoneInterface()
        {
            // Arrange
            using var backend = new ThermalZoneBackend();

            // Act and assert
            Assert.IsFalse(DriverAPI.TryReadAcpiThermalZoneTemperature(backend, null, out _, out _));
            Assert.IsFalse(DriverAPI.TryReadAcpiThermalZoneTemperature(backend, @"\\?\ACPI#Other", out _, out _));
            Assert.IsFalse(DriverAPI.TryReadAcpiThermalZoneTemperature(backend, ThermalZonePath + "\0", out _, out _));
            Assert.IsFalse(DriverAPI.TryReadAcpiThermalZoneTemperature(backend, new string('X', 512), out _, out _));

            Assert.AreEqual(0, backend.CallCount);
        }

        /// <summary>
        /// Verifies temperature decoding only for complete, successful driver replies.
        /// </summary>
        [TestMethod]
        public void RejectsFailedAndShortDriverReplies()
        {
            // Arrange
            using var backend = new ThermalZoneBackend { FailRequest = true };

            // Act and assert
            Assert.IsFalse(DriverAPI.TryReadAcpiThermalZoneTemperature(backend, ThermalZonePath, out _, out _));

            backend.FailRequest    = false;
            backend.ReturnedLength = 0;

            Assert.IsFalse(DriverAPI.TryReadAcpiThermalZoneTemperature(backend, ThermalZonePath, out _, out _));
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Supplies a deterministic response for the ACPI thermal-zone control request.
        /// </summary>
        private sealed class ThermalZoneBackend : NativeHardwareBackend
        {
            #region Fields

            /// <summary>
            /// Stores the returned temperature in tenths of a kelvin.
            /// </summary>
            private const uint ReturnedTemperature = 3156;

            #endregion

            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => string.Empty;

            /// <summary>
            /// Gets the number of driver requests made by the test.
            /// </summary>
            public int CallCount { get; private set; }

            /// <summary>
            /// Gets or sets whether the request should fail.
            /// </summary>
            public bool FailRequest { get; set; }

            /// <summary>
            /// Gets the last control code received by the backend.
            /// </summary>
            public uint LastControlCode { get; private set; }

            /// <summary>
            /// Gets the last input length received by the backend.
            /// </summary>
            public uint LastInputLength { get; private set; }

            /// <summary>
            /// Gets the last interface path received by the backend.
            /// </summary>
            public string LastPath { get; private set; }

            /// <summary>
            /// Gets or sets the response length reported by the backend.
            /// </summary>
            public uint ReturnedLength { get; set; } = sizeof(uint);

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
                LastInputLength = inputBufferSize;
                LastPath        = Marshal.PtrToStringUni(inputBuffer);
                bytesReturned   = ReturnedLength;
                errorCode       = 0;

                if (FailRequest || outputBufferSize < sizeof(uint))
                {
                    return false;
                }

                Marshal.WriteInt32(outputBuffer, unchecked((int)ReturnedTemperature));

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
