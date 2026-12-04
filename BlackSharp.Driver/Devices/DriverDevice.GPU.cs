// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Implements GPU hardware-access operations for an open driver device.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Public
        /// <summary>
        /// Attempts to read the NVIDIA GPU thermal registers through the native driver backend.
        /// </summary>
        /// <param name="segment">The PCI segment containing the target GPU.</param>
        /// <param name="bus">The PCI bus containing the target GPU.</param>
        /// <param name="device">The PCI device number of the target GPU.</param>
        /// <param name="function">The PCI function number of the target GPU.</param>
        /// <param name="packet">When this method returns, contains the thermal-register values.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns>
        /// <see langword="true"/> when the driver returns the values; otherwise, <see langword="false"/>.
        /// </returns>
        public bool TryReadNvidiaGpuThermalRegisters(ushort segment, byte bus, byte device, byte function, out NvidiaGpuThermalRegisterPacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadNvidiaGpuThermalRegisters(Handle, segment, bus, device, function, out packet, out failure);
        }

        /// <summary>
        /// Attempts to read NVIDIA GPU I2C byte.
        /// </summary>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="route">The GPU I²C route.</param>
        /// <param name="deviceAddress">The device address involved in the operation.</param>
        /// <param name="registerAddress">The register address used by the operation.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadNvidiaGpuI2CByte(ushort segment, byte bus, byte device, byte function, byte route, byte deviceAddress, byte registerAddress, out NvidiaGpuI2CReadPacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadNvidiaGpuI2CByte(Handle, segment, bus, device, function, route, deviceAddress, registerAddress, out packet, out failure);
        }

        /// <summary>
        /// Attempts to read NVIDIA GPU memory temperatures.
        /// </summary>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadNvidiaGpuMemoryTemperatures(ushort segment, byte bus, byte device, byte function, out NvidiaGpuMemoryTemperaturePacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadNvidiaGpuMemoryTemperatures(Handle, segment, bus, device, function, out packet, out failure);
        }

        /// <summary>
        /// Attempts to read AMD GPU memory temperatures.
        /// </summary>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadAmdGpuMemoryTemperatures(ushort segment, byte bus, byte device, byte function, out AmdGpuMemoryTemperaturePacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdGpuMemoryTemperatures(Handle, segment, bus, device, function, out packet, out failure);
        }

        /// <summary>
        /// Reads thermal, clock, and fan PWM telemetry from a supported AMD Cedar adapter.
        /// </summary>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The PCI device number.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="packet">Receives the telemetry packet for each reading.</param>
        /// <param name="failure">Receives the I/O control failure, if any.</param>
        /// <returns>Whether the driver returned a complete telemetry response.</returns>
        /// <exception cref="ObjectDisposedException">The driver device has been disposed.</exception>
        public bool TryReadAmdCedarGpuTelemetry(ushort segment, byte bus, byte device, byte function, out AmdCedarGpuTelemetryPacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdCedarGpuTelemetry(Handle, segment, bus, device, function, out packet, out failure);
        }

        #endregion
    }
}
