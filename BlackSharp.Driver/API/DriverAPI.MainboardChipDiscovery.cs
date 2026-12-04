// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Synchronization;
using System.Runtime.InteropServices;
using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32        = BlackSharp.Core.Interop.Windows.Native.Kernel32;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides mainboard chip discovery operations exposed by the BlackSharp driver.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Identifies the MAINBOARD CHIP configuration read device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_MAINBOARD_CHIP_CONFIGURATION_READ = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x03,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the MAINBOARD CHIP configuration CTRL device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_MAINBOARD_CHIP_CONFIGURATION_CTRL = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x04,
            IoControlMethod.Buffered,
            IoControlAccess.Write);

        /// <summary>
        /// Identifies the MAINBOARD CHIP REGISTER TRANSPORT device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_MAINBOARD_CHIP_REGISTER_TRANSPORT = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x05,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        #endregion

        #region Public

        /// <summary>
        /// Reads the configuration of a mainboard monitoring chip.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="configIndexPort">The Super I/O configuration index port.</param>
        /// <param name="mode">The configuration-read mode.</param>
        /// <param name="registerIndex">The register address within the selected chip space.</param>
        /// <param name="logicalDeviceNumber">The Super I/O logical device number.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadMainboardChipConfiguration(
            NativeHardwareBackend backend,
            ushort configIndexPort,
            MainboardChipConfigurationMode mode,
            byte registerIndex,
            byte? logicalDeviceNumber,
            out byte value,
            out DriverIoctlFailure? failure)
        {
            value = default;

            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_MAINBOARD_CHIP_CONFIGURATION_READ,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                var packet = MainboardChipConfigurationReadPacket.Create(configIndexPort, mode, registerIndex, logicalDeviceNumber);

                var size = (uint)Marshal.SizeOf<MainboardChipConfigurationReadPacket>();

                if (!backend.TryControlObserved(
                    IOCTL_MAINBOARD_CHIP_CONFIGURATION_READ,
                    ref packet,
                    size,
                    ref packet,
                    size,
                    out var bytesReturned,
                    out _,
                    out failure))
                {
                    return false;
                }

                if (bytesReturned < size)
                {
                    failure = backend.ReportInvalidIoctlResponse(IOCTL_MAINBOARD_CHIP_CONFIGURATION_READ, size, size, bytesReturned);

                    return false;
                }

                value = packet.Value;

                return true;
            }
        }

        /// <summary>
        /// Disables the Nuvoton hardware-monitor I/O-space lock.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="configIndexPort">The Super I/O configuration index port.</param>
        /// <param name="expectedChipID">The expected chip identifier.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryDisableNuvotonHardwareMonitorIoSpaceLock(
            NativeHardwareBackend backend,
            ushort configIndexPort,
            ushort expectedChipID,
            out DriverIoctlFailure? failure)
        {
            return TryControlMainboardChipConfiguration(
                backend,
                configIndexPort,
                expectedChipID,
                MainboardChipConfigurationControlOperation.DisableNuvotonHardwareMonitorIoSpaceLock,
                out failure);
        }

        /// <summary>
        /// Enables the NCT6701D hardware-monitor logical device through the native backend.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="configIndexPort">The Super I/O configuration index port.</param>
        /// <param name="expectedChipID">The expected NCT6701D chip identifier.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the native backend confirmed that the monitor is enabled.</returns>
        public static bool TryEnableNct6701DHardwareMonitor(
            NativeHardwareBackend backend,
            ushort configIndexPort,
            ushort expectedChipID,
            out DriverIoctlFailure? failure)
        {
            return TryControlMainboardChipConfiguration(
                backend,
                configIndexPort,
                expectedChipID,
                MainboardChipConfigurationControlOperation.EnableNct6701DHardwareMonitor,
                out failure);
        }

        /// <summary>
        /// Registers a mainboard-chip transport.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="chip">The mainboard monitoring chip.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryRegisterMainboardChipTransport(
            NativeHardwareBackend backend,
            MainboardChipInfo chip,
            out MainboardChipTransportRegistrationPacket value,
            out DriverIoctlFailure? failure)
        {
            value = default;

            // Registration validates the detected identity inside the driver and returns the normalized transport
            // description that later register operations must use.
            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_MAINBOARD_CHIP_REGISTER_TRANSPORT,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                var packet = MainboardChipTransportRegistrationPacket.Create(chip);
                var size = (uint)Marshal.SizeOf<MainboardChipTransportRegistrationPacket>();

                if (!backend.TryControlObserved(
                    IOCTL_MAINBOARD_CHIP_REGISTER_TRANSPORT,
                    ref packet,
                    size,
                    ref packet,
                    size,
                    out var bytesReturned,
                    out _,
                    out failure))
                {
                    return false;
                }

                if (bytesReturned < size)
                {
                    failure = backend.ReportInvalidIoctlResponse(IOCTL_MAINBOARD_CHIP_REGISTER_TRANSPORT, size, size, bytesReturned);

                    return false;
                }

                value = packet;

                return true;
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Sends a fixed configuration control request under the ISA bus guard.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="configIndexPort">The Super I/O configuration index port.</param>
        /// <param name="expectedChipID">The expected chip identifier.</param>
        /// <param name="operation">The configuration control operation to request.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the backend accepted the request and returned a complete packet.</returns>
        private static bool TryControlMainboardChipConfiguration(
            NativeHardwareBackend backend,
            ushort configIndexPort,
            ushort expectedChipID,
            MainboardChipConfigurationControlOperation operation,
            out DriverIoctlFailure? failure)
        {
            // Configuration-mode entry uses index/data ports shared with all other Super I/O operations.
            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_MAINBOARD_CHIP_CONFIGURATION_CTRL,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                var packet = MainboardChipConfigurationControlPacket.Create(
                    configIndexPort,
                    MainboardChipConfigurationMode.WinbondNuvotonFintek,
                    operation,
                    expectedChipID);

                var size = (uint)Marshal.SizeOf<MainboardChipConfigurationControlPacket>();

                if (!backend.TryControlObserved(
                    IOCTL_MAINBOARD_CHIP_CONFIGURATION_CTRL,
                    ref packet,
                    size,
                    ref packet,
                    size,
                    out var bytesReturned,
                    out _,
                    out failure))
                {
                    return false;
                }

                if (bytesReturned < size)
                {
                    failure = backend.ReportInvalidIoctlResponse(IOCTL_MAINBOARD_CHIP_CONFIGURATION_CTRL, size, size, bytesReturned);

                    return false;
                }

                return true;
            }
        }

        #endregion
    }
}
