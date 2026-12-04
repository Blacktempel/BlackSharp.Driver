// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Structures;
using System.Runtime.InteropServices;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Checks the native IPMI packet layout and how the driver reports exchange failures.
    /// </summary>
    [TestClass]
    public sealed class IPMIDriverAPITests
    {
        #region Public

        /// <summary>
        /// Verifies packet layout and the device facade's read-only monitoring exchange.
        /// </summary>
        [TestMethod]
        public void DeviceReadsACompleteMonitoringResponse()
        {
            // Arrange
            using var backend = new IPMITestBackend();
            using var device = new DriverDevice(backend);

            // Act
            var succeeded = device.TryReadIPMI(0, IPMIConstants.ApplicationNetFn, 0, IPMIConstants.GetDeviceID,
                Array.Empty<byte>(), out var completion, out var data, out var failure);

            // Assert
            Assert.AreEqual(312, Marshal.SizeOf<IPMIMonitoringPacket>());
            Assert.AreEqual(new IntPtr(56), Marshal.OffsetOf<IPMIMonitoringPacket>(nameof(IPMIMonitoringPacket.Response)));

            Assert.IsTrue(succeeded);

            Assert.AreEqual((byte)0, completion);
            CollectionAssert.AreEqual(new byte[] { 0x42 }, data);

            Assert.IsNull(failure);

            Assert.AreEqual(1, backend.Calls);
            Assert.AreEqual(0x80006190u, backend.ControlCode);
        }

        /// <summary>
        /// Verifies a native transport failure preserves its native error metadata.
        /// </summary>
        [TestMethod]
        public void TransportFailuresKeepTheirNativeError()
        {
            // Arrange
            using var backend = new IPMITestBackend { Error = 121 };

            // Act
            var succeeded = DriverAPI.TryReadIPMI(backend, 0, 6, 0, 1, Array.Empty<byte>(),
                out var completion, out var data, out var failure);

            // Assert
            Assert.IsFalse(succeeded);

            Assert.AreEqual(byte.MaxValue, completion);

            Assert.IsEmpty(data);

            Assert.IsNotNull(failure);

            Assert.AreEqual(121, failure.Value.NativeErrorCode);
        }

        /// <summary>
        /// Verifies BMC command rejection remains distinct from an I/O control failure.
        /// </summary>
        [TestMethod]
        public void CompletionErrorsAreValidTransportResponses()
        {
            // Arrange
            using var backend = new IPMITestBackend { CompletionCode = 0xC5, ResponseLength = 0 };

            // Act
            var succeeded = DriverAPI.TryReadIPMI(backend, 0, 6, 0, 1, Array.Empty<byte>(),
                out var completion, out var data, out var failure);

            // Assert
            Assert.IsTrue(succeeded);

            Assert.AreEqual((byte)0xC5, completion);

            Assert.IsEmpty(data);

            Assert.IsNull(failure);
        }

        /// <summary>
        /// Verifies successful IOCTLs with invalid response contracts are rejected.
        /// </summary>
        [TestMethod]
        [DataRow(true, 1u)]
        [DataRow(false, 257u)]
        public void InvalidResponsePacketsAreRejected(bool truncated, uint responseLength)
        {
            // Arrange
            using var backend = new IPMITestBackend { Truncated = truncated, ResponseLength = responseLength };

            // Act
            var succeeded = DriverAPI.TryReadIPMI(backend, 0, 6, 0, 1, Array.Empty<byte>(),
                out _, out var data, out var failure);

            // Assert
            Assert.IsFalse(succeeded);

            Assert.IsEmpty(data);

            Assert.IsTrue(failure.Value.IsInvalidResponse);
        }

        /// <summary>
        /// Verifies invalid interface indices, LUN values and oversized requests are rejected.
        /// </summary>
        [TestMethod]
        public void InvalidRequestBoundsDoNotReachTheBackend()
        {
            // Arrange
            using var backend = new IPMITestBackend();

            // Act
            var badIndex  = DriverAPI.TryReadIPMI(backend, 16, 6, 0, 1, Array.Empty<byte>(), out _, out _, out _);
            var badLun    = DriverAPI.TryReadIPMI(backend,  0, 6, 4, 1, Array.Empty<byte>(), out _, out _, out _);
            var oversized = DriverAPI.TryReadIPMI(backend,  0, 6, 0, 1, new byte[33]       , out _, out _, out _);

            // Assert
            Assert.IsFalse(badIndex);
            Assert.IsFalse(badLun);
            Assert.IsFalse(oversized);

            Assert.AreEqual(0, backend.Calls);
        }

        /// <summary>
        /// Verifies the thermal IOCTL and returned widths for the supported SPD hub registers.
        /// </summary>
        [TestMethod]
        [DataRow((byte)0x05, 1u)]
        [DataRow((byte)0x1A, 1u)]
        [DataRow((byte)0x33, 1u)]
        [DataRow((byte)0x1C, 2u)]
        [DataRow((byte)0x1E, 2u)]
        [DataRow((byte)0x20, 2u)]
        [DataRow((byte)0x22, 2u)]
        [DataRow((byte)0x31, 2u)]
        public void ThermalRegistersUseDedicatedIoctlAndExactWidths(byte address, uint width)
        {
            // Arrange
            using var backend = new IPMITestBackend { ResponseLength = width };
            using var device = new DriverDevice(backend);

            // Act
            var succeeded = device.TryReadH13SRASpdThermalRegister(0, 3, address,
                out var completion, out var response, out var failure);

            // Assert
            if (PlatformOperatingSystem.IsWindows() || PlatformOperatingSystem.IsLinux())
            {
                Assert.IsTrue(succeeded);

                Assert.AreEqual((byte)0, completion);
                Assert.AreEqual(width, (uint)response.Length);
                Assert.AreEqual((byte)0x42, response[0]);
                Assert.AreEqual(0x8000619Cu, backend.ControlCode);
                Assert.AreEqual(1, backend.Calls);
            }
            else
            {
                Assert.IsFalse(succeeded);
                Assert.AreEqual(byte.MaxValue, completion);

                Assert.IsEmpty(response);
                Assert.AreEqual(0, backend.Calls);
            }

            Assert.IsNull(failure);
        }

        /// <summary>
        /// Verifies unsupported H13SRA-TF thermal requests never reach the native backend.
        /// </summary>
        [TestMethod]
        [DataRow(1u, (byte)0, (byte)0x05)]
        [DataRow(0u, (byte)4, (byte)0x05)]
        [DataRow(0u, (byte)0, (byte)0x0B)]
        [DataRow(0u, (byte)3, (byte)0x32)]
        public void InvalidThermalRegisterRequestsAreRejected(uint index, byte slot, byte address)
        {
            // Arrange
            using var backend = new IPMITestBackend();

            // Act
            var succeeded = DriverAPI.TryReadH13SRASpdThermalRegister(backend, index, slot, address,
                out var completion, out var response, out var failure);

            // Assert
            Assert.IsFalse(succeeded);
            Assert.AreEqual(byte.MaxValue, completion);

            Assert.IsEmpty(response);
            Assert.IsNull(failure);

            Assert.AreEqual(0, backend.Calls);
        }

        /// <summary>
        /// Verifies that a thermal word requires two bytes and a rejected request returns an empty payload.
        /// </summary>
        [TestMethod]
        [DataRow((byte)0, 1u, false)]
        [DataRow((byte)0x83, 0u, true)]
        [DataRow((byte)0x83, 1u, false)]
        public void ThermalRegisterResponseEnforcesCompletionAndLength(byte completion, uint width, bool expected)
        {
            if (!PlatformOperatingSystem.IsWindows() && !PlatformOperatingSystem.IsLinux())
            {
                Assert.Inconclusive("The thermal register IOCTL is available on Windows and Linux.");
            }

            // Arrange
            using var backend = new IPMITestBackend { CompletionCode = completion, ResponseLength = width };

            // Act
            var succeeded = DriverAPI.TryReadH13SRASpdThermalRegister(backend, 0, 1, 0x31,
                out var returnedCompletion, out var response, out var failure);

            // Assert
            Assert.AreEqual(expected, succeeded);

            Assert.IsEmpty(response);

            if (expected)
            {
                Assert.AreEqual(completion, returnedCompletion);

                Assert.IsNull(failure);
            }
            else
            {
                Assert.IsTrue(failure.Value.IsInvalidResponse);
            }
        }

        #endregion
    }
}
