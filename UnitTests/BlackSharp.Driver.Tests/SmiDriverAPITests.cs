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
    /// Verifies SMI packet decoding and transport failures with a simulated backend.
    /// </summary>
    [TestClass]
    public sealed class SmiDriverAPITests
    {
        #region Fields

        /// <summary>
        /// Selects the Dell fan-speed query.
        /// </summary>
        private const ushort FanSpeedCommand = 0x02A3;

        #endregion

        #region Public

        /// <summary>
        /// Verifies accepted zero readings and readings equal to the submitted command.
        /// </summary>
        /// <param name="reading">The numeric firmware result.</param>
        [TestMethod]
        [DataRow(0)]
        [DataRow(0x02A3)]
        public void ReadAcceptsCoherentFirmwareResults(int reading)
        {
            // Arrange
            using var backend = new SmiBackend { Reading = (uint)reading };
            using var device = new DriverDevice(backend);

            // Act
            var succeeded = device.TryExecuteSmiCall(FanSpeedCommand, 1, out var result, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            Assert.AreEqual((ushort)reading, result);
            Assert.AreEqual(DriverHardwareAccessSpace.SmiCall, backend.Request.Space);
            Assert.AreEqual(DriverHardwareAccessOperation.Read, backend.Request.Operation);
            Assert.AreEqual((ulong)FanSpeedCommand, backend.Request.Address);
            Assert.AreEqual(1u, backend.Request.Offset);
        }

        /// <summary>
        /// Verifies rejected responses with mismatched EAX or EBX representations.
        /// </summary>
        /// <param name="invalidAddress">Whether the individual EAX field differs from the packed value.</param>
        [TestMethod]
        [DataRow(true)]
        [DataRow(false)]
        public void ReadRejectsInconsistentRegisterFields(bool invalidAddress)
        {
            // Arrange
            using var backend = new SmiBackend { Reading = 900 };

            if (invalidAddress)
            {
                backend.ResponseAddress = 901;
            }
            else
            {
                backend.ResponseOffset = 2;
            }

            // Act
            var succeeded = DriverAPI.TryExecuteSmiCall(backend, FanSpeedCommand, 1, out var result, out var failure);

            // Assert
            Assert.IsFalse(succeeded);

            Assert.AreEqual((ushort)0, result);

            Assert.IsNotNull(failure);
        }

        /// <summary>
        /// Verifies rejection of an EAX field exceeding thirty-two bits.
        /// </summary>
        [TestMethod]
        public void ReadRejectsOversizedRegisterField()
        {
            // Arrange
            using var backend = new SmiBackend { Reading = 900, ResponseAddress = (1UL << 32) | 900 };

            // Act
            var succeeded = DriverAPI.TryExecuteSmiCall(backend, FanSpeedCommand, 1, out var result, out var failure);

            // Assert
            Assert.IsFalse(succeeded);

            Assert.AreEqual((ushort)0, result);

            Assert.IsNotNull(failure);
        }

        /// <summary>
        /// Verifies rejection of a truncated SMI response.
        /// </summary>
        [TestMethod]
        public void ReadRejectsTruncatedResponse()
        {
            // Arrange
            using var backend = new SmiBackend { Reading = 900, TruncateResponse = true };

            // Act
            var succeeded = DriverAPI.TryExecuteSmiCall(backend, FanSpeedCommand, 1, out var result, out var failure);

            // Assert
            Assert.IsFalse(succeeded);

            Assert.AreEqual((ushort)0, result);

            Assert.IsNotNull(failure);
        }

        /// <summary>
        /// Verifies that read and write calls expose the backend's native error.
        /// </summary>
        [TestMethod]
        public void CallsRetainNativeFailure()
        {
            // Arrange
            using var backend = new SmiBackend { FailRequest = true };

            // Act
            var read = DriverAPI.TryExecuteSmiCall(backend, FanSpeedCommand, 1, out var result, out var readFailure);
            var write = DriverAPI.TryWriteSmiCall(backend, (ushort)0x01A3, 0x0201, out var writeFailure);

            // Assert
            Assert.IsFalse(read);
            Assert.IsFalse(write);

            Assert.AreEqual((ushort)0, result);
            Assert.AreEqual(5, readFailure?.NativeErrorCode);
            Assert.AreEqual(5, writeFailure?.NativeErrorCode);
        }

        /// <summary>
        /// Verifies an accepted write with unchanged EAX and a returned ECX result.
        /// </summary>
        [TestMethod]
        public void WriteAcceptsNativeValidatedSecondaryRegisterResult()
        {
            // Arrange
            using var backend = new SmiBackend();
            using var device = new DriverDevice(backend);

            // Act
            var succeeded = device.TryWriteSmiCall((ushort)0x01A3, 0x0201, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.IsNull(failure);

            Assert.AreEqual(DriverHardwareAccessOperation.Write, backend.Request.Operation);
            Assert.AreEqual(0x01A3UL, backend.Request.Address);
            Assert.AreEqual(0x0201u, backend.Request.Offset);
            Assert.AreEqual(0xB2u, backend.Request.Reserved2);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Supplies deterministic SMI register responses through an in-memory backend.
        /// </summary>
        private sealed class SmiBackend : SimulatedHardwareBackend
        {
            #region Properties

            /// <inheritdoc/>
            public override bool IsAvailable => true;

            /// <inheritdoc/>
            public override string ExtractedFilePath => string.Empty;

            /// <summary>
            /// Gets or sets the packed EAX result returned for reads.
            /// </summary>
            public uint Reading { get; set; }

            /// <summary>
            /// Gets or sets an override for the individual EAX field.
            /// </summary>
            public ulong? ResponseAddress { get; set; }

            /// <summary>
            /// Gets or sets an override for the individual EBX field.
            /// </summary>
            public uint? ResponseOffset { get; set; }

            /// <summary>
            /// Gets or sets whether the backend returns a native failure.
            /// </summary>
            public bool FailRequest { get; set; }

            /// <summary>
            /// Gets or sets whether the returned packet size is shorter than the structure.
            /// </summary>
            public bool TruncateResponse { get; set; }

            /// <summary>
            /// Gets the last submitted request.
            /// </summary>
            public DriverHardwareAccessPacket Request { get; private set; }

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
                Request = Marshal.PtrToStructure<DriverHardwareAccessPacket>(inputBuffer);

                bytesReturned = TruncateResponse ? outputBufferSize - 1 : outputBufferSize;
                errorCode = FailRequest ? 5 : 0;

                if (FailRequest)
                {
                    return false;
                }

                var response = Request;
                var eax = Request.Operation == DriverHardwareAccessOperation.Read ? Reading : (uint)Request.Address;

                response.Address = ResponseAddress ?? eax;
                response.Offset = ResponseOffset ?? Request.Offset;
                response.Reserved2 = 1;
                response.Value = ((ulong)Request.Offset << 32) | eax;

                Marshal.StructureToPtr(response, outputBuffer, false);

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
