// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Backends.Linux
{
    /// <summary>
    /// Reads ChromeOS EC sensors through the Linux cros_ec character device.
    /// </summary>
    internal sealed class LinuxChromeOsEcAccess
    {
        #region Constructor

        /// <summary>
        /// Initializes the ChromeOS EC protocol client with its system-call implementation.
        /// </summary>
        /// <param name="systemCalls">The operating-system calls used for EC access.</param>
        internal LinuxChromeOsEcAccess(ILinuxChromeOsEcSystemCalls systemCalls)
        {
            _systemCalls = systemCalls ?? throw new ArgumentNullException(nameof(systemCalls));
        }

        #endregion

        #region Fields

        /// <summary>
        /// Stores the operating-system calls used for EC access.
        /// </summary>
        private readonly ILinuxChromeOsEcSystemCalls _systemCalls;

        /// <summary>
        /// Stores the most recent Linux EC ioctl failure for the current asynchronous flow.
        /// </summary>
        private readonly AsyncLocal<DriverIoctlFailure?> _lastIoctlFailure = new();

        /// <summary>
        /// Defines the Linux cros_ec ioctl type.
        /// </summary>
        private const uint IoctlType = 0xEC;

        /// <summary>
        /// Defines the read/write ioctl direction bits.
        /// </summary>
        private const uint IoctlReadWrite = 3;

        /// <summary>
        /// Defines the fixed cros_ec_command header length.
        /// </summary>
        private const int CommandHeaderLength = 20;

        /// <summary>
        /// Defines the fixed cros_ec_readmem header length.
        /// </summary>
        private const int MemoryMapHeaderLength = 8;

        /// <summary>
        /// Defines the maximum EC memory-map length in the Linux ioctl packet.
        /// </summary>
        private const int MaximumMemoryMapLength = 255;

        /// <summary>
        /// Defines the naturally aligned size of the cros_ec_readmem structure.
        /// </summary>
        private const int MemoryMapPacketLength = (MemoryMapHeaderLength + MaximumMemoryMapLength + sizeof(uint) - 1)
                                                & ~(sizeof(uint) - 1);

        /// <summary>
        /// Defines the EC host command for memory-map reads on transports.
        /// </summary>
        private const uint ReadMemoryMapCommand = 0x0007;

        /// <summary>
        /// Defines the EC host command for one temperature-sensor name.
        /// </summary>
        private const uint TemperatureInfoCommand = 0x0070;

        /// <summary>
        /// Defines the name command response length, including its sensor-type byte.
        /// </summary>
        private const int TemperatureInfoResponseLength = ChromeOsEcConstants.TemperatureSensorNameLength + 1;

        /// <summary>
        /// Identifies the Linux ioctl for one EC host command.
        /// </summary>
        private static readonly UIntPtr s_commandIoctl = CreateIoctl(0, CommandHeaderLength);

        /// <summary>
        /// Identifies the Linux ioctl for a direct EC memory-map read.
        /// </summary>
        private static readonly UIntPtr s_readMemoryMapIoctl = CreateIoctl(1, MemoryMapPacketLength);

        #endregion

        #region Properties

        /// <summary>
        /// Gets the production ChromeOS EC client.
        /// </summary>
        public static LinuxChromeOsEcAccess Shared { get; } = new(new LibCLinuxChromeOsEcSystemCalls());

        /// <summary>
        /// Gets the most recent Linux EC ioctl failure in the current asynchronous flow.
        /// </summary>
        internal DriverIoctlFailure? LastIoctlFailure => _lastIoctlFailure.Value;

        #endregion

        #region Public

        /// <summary>
        /// Reads the ChromeOS EC sensor memory map.
        /// </summary>
        /// <param name="data">Receives the fixed sensor memory map.</param>
        /// <param name="failure">Receives the failed Linux I/O control request.</param>
        /// <returns>Whether the EC returned a complete memory map.</returns>
        public bool TryReadSensorMemoryMap(out byte[] data, out DriverIoctlFailure? failure)
        {
            data    = Array.Empty<byte>();
            failure = null;

            _lastIoctlFailure.Value = null;

            var descriptor = _systemCalls.Open();

            if (descriptor < 0)
            {
                return false;
            }

            try
            {
                var request = new byte[MemoryMapPacketLength];

                // The Linux cros_ec driver expects the read length in the ioctl header.
                WriteUInt32(request, sizeof(uint), ChromeOsEcConstants.SensorMemoryMapLength);

                var result = _systemCalls.Ioctl(descriptor, s_readMemoryMapIoctl, request);

                if (result == ChromeOsEcConstants.SensorMemoryMapLength)
                {
                    data = new byte[ChromeOsEcConstants.SensorMemoryMapLength];
                    Buffer.BlockCopy(request, MemoryMapHeaderLength, data, 0, data.Length);

                    return true;
                }

                failure = LogFailedIoctl(s_readMemoryMapIoctl, request.Length, ChromeOsEcConstants.SensorMemoryMapLength, result);

                // Some cros_ec transports expose the host command but no directly mapped memory window.
                var parameters = new byte[] { 0, ChromeOsEcConstants.SensorMemoryMapLength };

                return TryExecuteCommand(
                    descriptor,
                    ReadMemoryMapCommand,
                    parameters,
                    ChromeOsEcConstants.SensorMemoryMapLength,
                    out data,
                    out failure);
            }
            finally
            {
                _systemCalls.Close(descriptor);
            }
        }

        /// <summary>
        /// Reads the name of a ChromeOS EC temperature sensor.
        /// </summary>
        /// <param name="index">The temperature-sensor index.</param>
        /// <param name="data">Receives the ASCII name field.</param>
        /// <param name="failure">Receives the failed Linux I/O control request.</param>
        /// <returns>Whether the EC returned the sensor information.</returns>
        public bool TryReadTemperatureSensorName(uint index, out byte[] data, out DriverIoctlFailure? failure)
        {
            data    = Array.Empty<byte>();
            failure = null;

            _lastIoctlFailure.Value = null;

            if (index >= ChromeOsEcConstants.TemperatureSensorCount)
            {
                return false;
            }

            var descriptor = _systemCalls.Open();

            if (descriptor < 0)
            {
                return false;
            }

            try
            {
                // Read one temperature sensor name.
                if (!TryExecuteCommand(
                        descriptor,
                        TemperatureInfoCommand,
                        new[] { (byte)index },
                        TemperatureInfoResponseLength,
                        out var response,
                        out failure))
                {
                    return false;
                }

                data = new byte[ChromeOsEcConstants.TemperatureSensorNameLength];
                Buffer.BlockCopy(response, 0, data, 0, data.Length);

                return true;
            }
            finally
            {
                _systemCalls.Close(descriptor);
            }
        }

        #endregion

        #region Internal

        /// <summary>
        /// Clears failure information before a new public ChromeOS EC operation begins.
        /// </summary>
        internal void ResetIoctlFailure()
        {
            _lastIoctlFailure.Value = null;
        }

        #endregion

        #region Private

        /// <summary>
        /// Builds a Linux read/write ioctl number from the kernel's request layout.
        /// </summary>
        /// <param name="number">The command number within the cros_ec device.</param>
        /// <param name="size">The corresponding native structure size.</param>
        /// <returns>The encoded ioctl number.</returns>
        private static UIntPtr CreateIoctl(uint number, int size)
        {
            return new UIntPtr((IoctlReadWrite << 30) | ((uint)size << 16) | (IoctlType << 8) | number);
        }

        /// <summary>
        /// Executes a ChromeOS EC host command and copies the requested response bytes.
        /// </summary>
        /// <param name="descriptor">The open EC descriptor.</param>
        /// <param name="command">The allowlisted read command.</param>
        /// <param name="parameters">The command request bytes.</param>
        /// <param name="responseLength">The required response size.</param>
        /// <param name="data">Receives the response bytes.</param>
        /// <param name="failure">Receives the failed I/O control request.</param>
        /// <returns>Whether the EC completed the request.</returns>
        private bool TryExecuteCommand(
            int descriptor,
            uint command,
            byte[] parameters,
            int responseLength,
            out byte[] data,
            out DriverIoctlFailure? failure)
        {
            data = Array.Empty<byte>();
            failure = null;

            // Create a single ioctl packet with the command header and the maximum of request and response bytes.
            var request = new byte[CommandHeaderLength + Math.Max(parameters.Length, responseLength)];

            WriteUInt32(request, sizeof(uint), command);
            WriteUInt32(request, sizeof(uint) * 2, (uint)parameters.Length);
            WriteUInt32(request, sizeof(uint) * 3, (uint)responseLength);

            Buffer.BlockCopy(parameters, 0, request, CommandHeaderLength, parameters.Length);

            var result = _systemCalls.Ioctl(descriptor, s_commandIoctl, request);

            if (result < responseLength)
            {
                failure = LogFailedIoctl(s_commandIoctl, request.Length, responseLength, result);

                return false;
            }

            var deviceStatus = ReadUInt32(request, sizeof(uint) * 4);

            if (deviceStatus != 0)
            {
                failure = new DriverIoctlFailure(
                    unchecked((uint)s_commandIoctl.ToUInt64()),
                    0,
                    (uint)request.Length,
                    (uint)responseLength,
                    (uint)result,
                    true,
                    unchecked((int)deviceStatus));

                _lastIoctlFailure.Value = failure;

                DriverLog.LogIoctlFailure(failure.Value);

                return false;
            }

            data = new byte[responseLength];
            Buffer.BlockCopy(request, CommandHeaderLength, data, 0, responseLength);

            _lastIoctlFailure.Value = null;

            return true;
        }

        /// <summary>
        /// Reads one little-endian integer from a cros_ec ioctl header.
        /// </summary>
        /// <param name="buffer">The ioctl packet.</param>
        /// <param name="offset">The byte offset of the integer.</param>
        /// <returns>The decoded integer.</returns>
        private static uint ReadUInt32(byte[] buffer, int offset)
        {
            return (uint)buffer[offset]
                 | ((uint)buffer[offset + 1] << 8)
                 | ((uint)buffer[offset + 2] << 16)
                 | ((uint)buffer[offset + 3] << 24);
        }

        /// <summary>
        /// Logs diagnostic metadata for a failed Linux ChromeOS EC ioctl.
        /// </summary>
        /// <param name="request">The encoded Linux ioctl number.</param>
        /// <param name="packetLength">The allocated command-packet length.</param>
        /// <param name="expectedLength">The required response length.</param>
        /// <param name="result">The native ioctl return value.</param>
        private DriverIoctlFailure LogFailedIoctl(UIntPtr request, int packetLength, int expectedLength, int result)
        {
            var failure = new DriverIoctlFailure(
                unchecked((uint)request.ToUInt64()),
                result < 0 ? Marshal.GetLastWin32Error() : 0,
                (uint)packetLength,
                (uint)expectedLength,
                result < 0 ? 0u : (uint)result,
                result >= 0);

            _lastIoctlFailure.Value = failure;

            DriverLog.LogIoctlFailure(failure);

            return failure;
        }

        /// <summary>
        /// Writes one little-endian integer to a cros_ec ioctl header.
        /// </summary>
        /// <param name="buffer">The ioctl packet.</param>
        /// <param name="offset">The byte offset of the integer.</param>
        /// <param name="value">The value to encode.</param>
        private static void WriteUInt32(byte[] buffer, int offset, uint value)
        {
            buffer[offset]     = (byte)value;
            buffer[offset + 1] = (byte)(value >> 8);
            buffer[offset + 2] = (byte)(value >> 16);
            buffer[offset + 3] = (byte)(value >> 24);
        }

        #endregion
    }
}
