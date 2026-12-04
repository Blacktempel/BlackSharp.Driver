// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Backends.Linux;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;

using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32        = BlackSharp.Core.Interop.Windows.Native.Kernel32;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides embedded-controller device I/O control operations exposed by the BlackSharp driver.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Identifies the EMBEDDED CONTROLLER MMIO read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_EMBEDDED_CONTROLLER_MMIO_READ = CreateEmbeddedControllerIoctl(0x00, IoControlAccess.Read);

        /// <summary>
        /// Identifies the EMBEDDED CONTROLLER command device I/O control code.
        /// </summary>
        static readonly uint IOCTL_EMBEDDED_CONTROLLER_COMMAND   = CreateEmbeddedControllerIoctl(0x01, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the dedicated GIGABYTE ITE controller device I/O control code.
        /// </summary>
        static readonly uint IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL = CreateEmbeddedControllerIoctl(0x02, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the read-only ChromeOS EC sensor operation.
        /// </summary>
        static readonly uint IOCTL_EMBEDDED_CONTROLLER_CHROMEOS_READ = CreateEmbeddedControllerIoctl(0x03, IoControlAccess.Read);

        #endregion

        #region Public
        /// <summary>
        /// Reads an embedded-controller MMIO register.
        /// </summary>
        /// <param name="deviceHandle">The device handle involved in the operation.</param>
        /// <param name="kind">The embedded-controller MMIO read kind.</param>
        /// <param name="registerOffset">The register offset within the embedded-controller MMIO region.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadEmbeddedControllerMmioValue(NativeHardwareBackend deviceHandle, EmbeddedControllerMmioReadKind kind, uint registerOffset, byte width, out ulong value, out DriverIoctlFailure? failure)
        {
            value = 0;
            var packet = EmbeddedControllerMmioReadPacket.Create(kind, registerOffset, width);

            if (!TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_MMIO_READ, ref packet, out _, out failure))
            {
                return false;
            }

            value = packet.Value;

            return true;
        }

        /// <summary>
        /// Reads a byte through the embedded-controller command interface.
        /// </summary>
        /// <param name="deviceHandle">The device handle involved in the operation.</param>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="index">The zero-based index of the target entry.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadEmbeddedControllerCommandByte(NativeHardwareBackend deviceHandle, uint chipIndex, byte command, byte index, out byte value, out DriverIoctlFailure? failure)
        {
            value = 0;
            var packet = EmbeddedControllerCommandPacket.CreateRead(chipIndex, command, index);

            if (!TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_COMMAND, ref packet, out _, out failure))
            {
                return false;
            }

            value = packet.Value;

            return true;
        }

        /// <summary>
        /// Writes a byte through the embedded-controller command interface.
        /// </summary>
        /// <param name="deviceHandle">The device handle involved in the operation.</param>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteEmbeddedControllerCommandByte(NativeHardwareBackend deviceHandle, uint chipIndex, byte command, byte value, out DriverIoctlFailure? failure)
        {
            var packet = EmbeddedControllerCommandPacket.CreateWrite(chipIndex, command, value);

            return TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_COMMAND, ref packet, out _, out failure);
        }

        /// <summary>
        /// Attempts to acquire exclusive access to the GIGABYTE ITE controller state.
        /// </summary>
        /// <param name="deviceHandle">The device handle involved in the operation.</param>
        /// <param name="enabled">When this method returns, contains the current controller enable state.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryAcquireGigabyteIteController(NativeHardwareBackend deviceHandle, out bool enabled, out DriverIoctlFailure? failure)
        {
            enabled = false;
            var packet = GigabyteIteControllerPacket.Create(GigabyteIteControllerOperation.Acquire);

            if (!TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL, ref packet, out _, out failure))
            {
                return false;
            }

            enabled = packet.Enabled != 0;

            if (packet.SessionActive == 0)
            {
                var size = (uint)Marshal.SizeOf<GigabyteIteControllerPacket>();
                failure = deviceHandle.ReportInvalidIoctlResponse(IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL, size, size, size);

                return false;
            }

            return true;
        }

        /// <summary>
        /// Attempts to change the GIGABYTE ITE controller enable state for the owning device handle.
        /// </summary>
        /// <param name="deviceHandle">The device handle involved in the operation.</param>
        /// <param name="enabled">The desired controller enable state.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TrySetGigabyteIteControllerEnabled(NativeHardwareBackend deviceHandle, bool enabled, out DriverIoctlFailure? failure)
        {
            var packet = GigabyteIteControllerPacket.Create(GigabyteIteControllerOperation.SetEnabled, enabled);

            if (!TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL, ref packet, out _, out failure))
            {
                return false;
            }

            if (packet.SessionActive == 0 || packet.Enabled != (enabled ? (byte)1 : (byte)0))
            {
                var size = (uint)Marshal.SizeOf<GigabyteIteControllerPacket>();

                failure = deviceHandle.ReportInvalidIoctlResponse(IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL, size, size, size);

                return false;
            }

            return true;
        }

        /// <summary>
        /// Attempts to restore and release the GIGABYTE ITE controller state owned by the device handle.
        /// </summary>
        /// <param name="deviceHandle">The device handle involved in the operation.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReleaseGigabyteIteController(NativeHardwareBackend deviceHandle, out DriverIoctlFailure? failure)
        {
            var packet = GigabyteIteControllerPacket.Create(GigabyteIteControllerOperation.Release);

            if (!TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL, ref packet, out _, out failure))
            {
                return false;
            }

            if (packet.SessionActive != 0)
            {
                var size = (uint)Marshal.SizeOf<GigabyteIteControllerPacket>();
                failure = deviceHandle.ReportInvalidIoctlResponse(IOCTL_EMBEDDED_CONTROLLER_GIGABYTE_ITE_CONTROL, size, size, size);

                return false;
            }

            return true;
        }

        /// <summary>
        /// Reads the ChromeOS EC sensor memory map.
        /// </summary>
        /// <param name="deviceHandle">The active hardware backend.</param>
        /// <param name="data">Receives the sensor map.</param>
        /// <param name="failure">Receives the failed I/O control request.</param>
        /// <returns>Whether a compatible EC returned the complete map.</returns>
        public static bool TryReadChromeOsEcSensorMemoryMap(NativeHardwareBackend deviceHandle, out byte[] data, out DriverIoctlFailure? failure)
        {
            data = Array.Empty<byte>();
            failure = null;

            if (PlatformOperatingSystem.IsLinux())
            {
                var succeeded = LinuxChromeOsEcAccess.Shared.TryReadSensorMemoryMap(out data, out failure);

                deviceHandle?.AdoptIoctlFailure(failure);

                return succeeded;
            }

            var packet = ChromeOsEcReadPacket.CreateSensorMemoryMap();

            if (!TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_CHROMEOS_READ, ref packet, out _, out failure))
            {
                return false;
            }

            data = packet.Data;

            if (data == null || data.Length != ChromeOsEcConstants.SensorMemoryMapLength)
            {
                var size = (uint)Marshal.SizeOf<ChromeOsEcReadPacket>();

                failure = deviceHandle.ReportInvalidIoctlResponse(IOCTL_EMBEDDED_CONTROLLER_CHROMEOS_READ, size, size, size);

                return false;
            }

            return true;
        }

        /// <summary>
        /// Reads the ChromeOS EC sensor memory map through Linux.
        /// </summary>
        /// <param name="data">Receives the sensor map.</param>
        /// <param name="failure">Receives the failed Linux I/O control request.</param>
        /// <returns>Whether a complete map was returned.</returns>
        public static bool TryReadChromeOsEcSensorMemoryMap(out byte[] data, out DriverIoctlFailure? failure)
        {
            data = Array.Empty<byte>();
            failure = null;

            return PlatformOperatingSystem.IsLinux()
                && LinuxChromeOsEcAccess.Shared.TryReadSensorMemoryMap(out data, out failure);
        }

        /// <summary>
        /// Reads the name of a ChromeOS EC temperature sensor.
        /// </summary>
        /// <param name="deviceHandle">The active hardware backend.</param>
        /// <param name="sensorIndex">The sensor index.</param>
        /// <param name="name">Receives the firmware-provided name.</param>
        /// <param name="failure">Receives the failed I/O control request.</param>
        /// <returns>Whether a valid name was returned.</returns>
        public static bool TryReadChromeOsEcTemperatureSensorName(NativeHardwareBackend deviceHandle, uint sensorIndex, out string name, out DriverIoctlFailure? failure)
        {
            name = string.Empty;
            failure = null;

            if (PlatformOperatingSystem.IsLinux())
            {
                LinuxChromeOsEcAccess.Shared.ResetIoctlFailure();
            }

            if (sensorIndex >= ChromeOsEcConstants.TemperatureSensorCount)
            {
                return false;
            }

            byte[] sensorName;

            if (PlatformOperatingSystem.IsLinux())
            {
                var succeeded = LinuxChromeOsEcAccess.Shared.TryReadTemperatureSensorName(sensorIndex, out sensorName, out failure);

                deviceHandle?.AdoptIoctlFailure(failure);

                if (!succeeded)
                {
                    return false;
                }
            }
            else
            {
                var packet = ChromeOsEcReadPacket.CreateTemperatureSensorName(sensorIndex);

                if (!TryExecuteEmbeddedControllerIoctlCore(deviceHandle, IOCTL_EMBEDDED_CONTROLLER_CHROMEOS_READ, ref packet, out _, out failure))
                {
                    return false;
                }

                sensorName = packet.Data;
            }

            if (sensorName == null
             || sensorName.Length != ChromeOsEcConstants.TemperatureSensorNameLength)
            {
                return false;
            }

            var length = Array.IndexOf(sensorName, (byte)0);

            if (length < 0)
            {
                length = sensorName.Length;
            }

            for (int index = 0; index < length; ++index)
            {
                if (sensorName[index] < 0x20 || sensorName[index] > 0x7E)
                {
                    return false;
                }
            }

            name = System.Text.Encoding.ASCII.GetString(sensorName, 0, length).Trim();

            return !string.IsNullOrWhiteSpace(name);
        }

        /// <summary>
        /// Reads the name of a ChromeOS EC temperature sensor through Linux.
        /// </summary>
        /// <param name="sensorIndex">The sensor index.</param>
        /// <param name="name">Receives the firmware-provided name.</param>
        /// <param name="failure">Receives the failed Linux I/O control request.</param>
        /// <returns>Whether a valid name was returned.</returns>
        public static bool TryReadChromeOsEcTemperatureSensorName(uint sensorIndex, out string name, out DriverIoctlFailure? failure)
        {
            name = string.Empty;
            failure = null;

            return PlatformOperatingSystem.IsLinux()
                && TryReadChromeOsEcTemperatureSensorName(null, sensorIndex, out name, out failure);
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates an I/O control code for an embedded-controller operation.
        /// </summary>
        /// <param name="functionOffset">The function offset used by the operation.</param>
        /// <param name="access">The I/O control access mode.</param>
        /// <returns>A new embedded controller IOCTL instance.</returns>
        private static uint CreateEmbeddedControllerIoctl(uint functionOffset, IoControlAccess access)
        {
            return Kernel32.CtlCode(
                InteropConstants.HAWK_DEVICE_TYPE,
                InteropConstants.HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + functionOffset,
                IoControlMethod.Buffered,
                access);
        }

        /// <summary>
        /// Executes a fixed-size controller request.
        /// </summary>
        /// <typeparam name="TPacket">The native packet type.</typeparam>
        /// <param name="deviceHandle">The active hardware backend.</param>
        /// <param name="ioctl">The device I/O control code.</param>
        /// <param name="packet">The request and response packet.</param>
        /// <param name="errorCode">Receives the native transport error.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether a complete response was returned.</returns>
        private static bool TryExecuteEmbeddedControllerIoctlCore<TPacket>(
            NativeHardwareBackend deviceHandle,
            uint ioctl,
            ref TPacket packet,
            out int errorCode,
            out DriverIoctlFailure? failure)
            where TPacket : struct
        {
            var size = (uint)Marshal.SizeOf<TPacket>();

            var succeeded = deviceHandle.TryControlObserved(
                ioctl,
                ref packet,
                size,
                ref packet,
                size,
                out var bytesReturned,
                out errorCode,
                out failure);

            if (succeeded && bytesReturned < size)
            {
                failure = deviceHandle.ReportInvalidIoctlResponse(ioctl, size, size, bytesReturned);

                return false;
            }

            return succeeded;
        }

        #endregion
    }
}
