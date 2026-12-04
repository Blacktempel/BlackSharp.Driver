// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Implements low-level hardware-access operations for an open driver device.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Properties

        /// <summary>
        /// Gets a value indicating whether the handle invalid condition is present.
        /// </summary>
        public bool IsHandleInvalid => !Handle.IsAvailable;

        #endregion

        #region Public
        /// <summary>
        /// Reads a value from the selected hardware address space.
        /// </summary>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="address">The target hardware address.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadHardwareAccessValue(DriverHardwareAccessSpace space, ulong address, uint offset, byte length, out ulong value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadHardwareAccessValue(Handle, space, address, offset, length, out value, out failure);
        }

        /// <summary>
        /// Writes a value to the selected hardware address space.
        /// </summary>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="address">The target hardware address.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteHardwareAccessValue(DriverHardwareAccessSpace space, ulong address, uint offset, byte length, ulong value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteHardwareAccessValue(Handle, space, address, offset, length, value, out failure);
        }

        /// <summary>
        /// Attempts to execute SMI call.
        /// </summary>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="result">When this method returns, contains the result result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryExecuteSmiCall(byte command, ushort argument, out ushort result, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryExecuteSmiCall(Handle, command, argument, out result, out failure);
        }

        /// <summary>
        /// Attempts to execute SMI call.
        /// </summary>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="result">When this method returns, contains the result result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryExecuteSmiCall(ushort command, ushort argument, out ushort result, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryExecuteSmiCall(Handle, command, argument, out result, out failure);
        }

        /// <summary>
        /// Attempts to execute SMI call.
        /// </summary>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="smiPort">The SMI port used by the operation.</param>
        /// <param name="result">When this method returns, contains the result result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryExecuteSmiCall(ushort command, ushort argument, ushort smiPort, out ushort result, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryExecuteSmiCall(Handle, command, argument, smiPort, out result, out failure);
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteSmiCall(byte command, ushort argument, ushort value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteSmiCall(Handle, command, argument, value, out failure);
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteSmiCall(ushort command, ushort argument, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteSmiCall(Handle, command, argument, out failure);
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteSmiCall(ushort command, ushort argument, ushort value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteSmiCall(Handle, command, argument, value, out failure);
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="smiPort">The SMI port used by the operation.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteSmiCall(ushort command, ushort argument, ushort value, ushort smiPort, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteSmiCall(Handle, command, argument, value, smiPort, out failure);
        }

        /// <summary>
        /// Attempts to read the ChromeOS EC temperature and fan memory map.
        /// </summary>
        /// <param name="data">Receives the 32-byte sensor memory map.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when a compatible EC responds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadChromeOsEcSensorMemoryMap(out byte[] data, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadChromeOsEcSensorMemoryMap(Handle, out data, out failure);
        }

        /// <summary>
        /// Attempts to read one firmware-provided ChromeOS EC temperature-sensor name.
        /// </summary>
        /// <param name="sensorIndex">The temperature-sensor index from 0 through 23.</param>
        /// <param name="name">Receives the sensor name.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when a name was returned; otherwise, <see langword="false"/>.</returns>
        public bool TryReadChromeOsEcTemperatureSensorName(uint sensorIndex, out string name, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadChromeOsEcTemperatureSensorName(Handle, sensorIndex, out name, out failure);
        }

        /// <summary>
        /// Reads an embedded-controller MMIO register.
        /// </summary>
        /// <param name="kind">The embedded-controller MMIO read kind.</param>
        /// <param name="registerOffset">The register offset within the embedded-controller MMIO region.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadEmbeddedControllerMmioValue(EmbeddedControllerMmioReadKind kind, uint registerOffset, byte width, out ulong value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadEmbeddedControllerMmioValue(Handle, kind, registerOffset, width, out value, out failure);
        }

        /// <summary>
        /// Reads a byte through the embedded-controller command interface.
        /// </summary>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="index">The zero-based index of the target entry.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadEmbeddedControllerCommandByte(uint chipIndex, byte command, byte index, out byte value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadEmbeddedControllerCommandByte(Handle, chipIndex, command, index, out value, out failure);
        }

        /// <summary>
        /// Writes a byte through the embedded-controller command interface.
        /// </summary>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteEmbeddedControllerCommandByte(uint chipIndex, byte command, byte value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteEmbeddedControllerCommandByte(Handle, chipIndex, command, value, out failure);
        }

        /// <summary>
        /// Attempts to acquire exclusive access to the GIGABYTE ITE controller state.
        /// </summary>
        /// <param name="enabled">When this method returns, contains the current controller enable state.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryAcquireGigabyteIteController(out bool enabled, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryAcquireGigabyteIteController(Handle, out enabled, out failure);
        }

        /// <summary>
        /// Attempts to change the GIGABYTE ITE controller enable state.
        /// </summary>
        /// <param name="enabled">The desired controller enable state.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TrySetGigabyteIteControllerEnabled(bool enabled, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TrySetGigabyteIteControllerEnabled(Handle, enabled, out failure);
        }

        /// <summary>
        /// Attempts to restore and release the GIGABYTE ITE controller state.
        /// </summary>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReleaseGigabyteIteController(out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReleaseGigabyteIteController(Handle, out failure);
        }

        /// <summary>
        /// Reads data from an SMBus device.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="lastError">When this method returns, contains the last error result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadSMBus(ref SMBusTransferPacket packet, out int lastError, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadSMBus(Handle, ref packet, out lastError, out failure);
        }

        /// <summary>
        /// Writes data to an SMBus device.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="lastError">When this method returns, contains the last error result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteSMBus(SMBusTransferPacket packet, out int lastError, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteSMBus(Handle, packet, out lastError, out failure);
        }

        /// <summary>
        /// Reads a mainboard-chip register.
        /// </summary>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="registerIndex">The register address within the selected chip space.</param>
        /// <param name="bank">The register bank.</param>
        /// <param name="flags">The register-access flags.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadMainboardChipRegister(
            uint chipIndex,
            MainboardChipRegisterSpace space,
            byte registerIndex,
            byte bank,
            MainboardChipRegisterAccessFlags flags,
            out byte value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadMainboardChipRegister(Handle, chipIndex, space, registerIndex, bank, flags, out value, out failure);
        }

        /// <summary>
        /// Reads the configuration of a mainboard monitoring chip.
        /// </summary>
        /// <param name="configIndexPort">The Super I/O configuration index port.</param>
        /// <param name="mode">The configuration-read mode.</param>
        /// <param name="registerIndex">The register address within the selected chip space.</param>
        /// <param name="logicalDeviceNumber">The Super I/O logical device number.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadMainboardChipConfiguration(
            ushort configIndexPort,
            MainboardChipConfigurationMode mode,
            byte registerIndex,
            byte? logicalDeviceNumber,
            out byte value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadMainboardChipConfiguration(Handle, configIndexPort, mode, registerIndex, logicalDeviceNumber, out value, out failure);
        }

        /// <summary>
        /// Disables the Nuvoton hardware-monitor I/O-space lock.
        /// </summary>
        /// <param name="configIndexPort">The Super I/O configuration index port.</param>
        /// <param name="expectedChipID">The expected chip identifier.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryDisableNuvotonHardwareMonitorIoSpaceLock(
            ushort configIndexPort,
            ushort expectedChipID,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryDisableNuvotonHardwareMonitorIoSpaceLock(Handle, configIndexPort, expectedChipID, out failure);
        }

        /// <summary>
        /// Enables the NCT6701D hardware-monitor logical device through this device.
        /// </summary>
        /// <param name="configIndexPort">The Super I/O configuration index port.</param>
        /// <param name="expectedChipID">The expected NCT6701D chip identifier.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the native backend confirmed that the monitor is enabled.</returns>
        /// <exception cref="ObjectDisposedException">This device has been disposed.</exception>
        public bool TryEnableNct6701DHardwareMonitor(
            ushort configIndexPort,
            ushort expectedChipID,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryEnableNct6701DHardwareMonitor(Handle, configIndexPort, expectedChipID, out failure);
        }

        /// <summary>
        /// Writes a mainboard-chip register.
        /// </summary>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="registerIndex">The register address within the selected chip space.</param>
        /// <param name="value">The value to write.</param>
        /// <param name="bank">The register bank.</param>
        /// <param name="flags">The register-access flags.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteMainboardChipRegister(
            uint chipIndex,
            MainboardChipRegisterSpace space,
            byte registerIndex,
            byte value,
            byte bank,
            MainboardChipRegisterAccessFlags flags,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteMainboardChipRegister(Handle, chipIndex, space, registerIndex, value, bank, flags, out failure);
        }

        /// <summary>
        /// Retrieves identified SMBus controllers.
        /// </summary>

        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryGetSMBusIdentificationResults(

            out IReadOnlyList<SMBusIdentificationResult> value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryGetSMBusIdentificationResults(Handle, out value, out failure);
        }

        /// <summary>
        /// Retrieves candidate SMBus controllers.
        /// </summary>

        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryGetSMBusCandidateResults(

            out IReadOnlyList<SMBusIdentificationResult> value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryGetSMBusCandidateResults(Handle, out value, out failure);
        }

        /// <summary>
        /// Activates experimental SMBus controllers.
        /// </summary>

        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryActivateExperimentalSMBusControllers(

            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryActivateExperimentalSMBusControllers(Handle, out failure);
        }

        #endregion
    }
}
