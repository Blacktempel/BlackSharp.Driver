// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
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
    /// Provides GPU-specific device I/O control operations exposed by the BlackSharp driver.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Identifies the GPU NVIDIA THERMAL REGISTERS read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_GPU_NVIDIA_THERMAL_REGISTERS_READ  = CreateGPUIoctl(0x00, IoControlAccess.Read);

        /// <summary>
        /// Identifies the GPU NVIDIA I2C read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_GPU_NVIDIA_I2C_READ                = CreateGPUIoctl(0x01, IoControlAccess.Read);

        /// <summary>
        /// Identifies the GPU NVIDIA MEMORY TEMPERATURE read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_GPU_NVIDIA_MEMORY_TEMPERATURE_READ = CreateGPUIoctl(0x02, IoControlAccess.Read);

        /// <summary>
        /// Identifies the GPU AMD MEMORY TEMPERATURE read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_GPU_AMD_MEMORY_TEMPERATURE_READ    = CreateGPUIoctl(0x03, IoControlAccess.Read);

        /// <summary>
        /// Identifies the Cedar GPU telemetry read request.
        /// </summary>
        static readonly uint IOCTL_GPU_AMD_CEDAR_TELEMETRY_READ       = CreateGPUIoctl(0x04, IoControlAccess.Read);

        #endregion

        #region Public
        /// <summary>
        /// Attempts to read NVIDIA GPU thermal registers.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadNvidiaGpuThermalRegisters(NativeHardwareBackend backend, ushort segment, byte bus, byte device, byte function, out NvidiaGpuThermalRegisterPacket packet, out DriverIoctlFailure? failure)
        {
            packet = NvidiaGpuThermalRegisterPacket.Create(segment, bus, device, function);

            return TryExecuteGPUIoctl(backend, IOCTL_GPU_NVIDIA_THERMAL_REGISTERS_READ, ref packet, true, out _, out failure);
        }

        /// <summary>
        /// Attempts to read NVIDIA GPU I2C byte.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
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
        public static bool TryReadNvidiaGpuI2CByte(NativeHardwareBackend backend, ushort segment, byte bus, byte device, byte function, byte route, byte deviceAddress, byte registerAddress, out NvidiaGpuI2CReadPacket packet, out DriverIoctlFailure? failure)
        {
            packet = NvidiaGpuI2CReadPacket.Create(segment, bus, device, function, route, deviceAddress, registerAddress);

            return TryExecuteGPUIoctl(backend, IOCTL_GPU_NVIDIA_I2C_READ, ref packet, true, out _, out failure);
        }

        /// <summary>
        /// Attempts to read NVIDIA GPU memory temperatures.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadNvidiaGpuMemoryTemperatures(NativeHardwareBackend backend, ushort segment, byte bus, byte device, byte function, out NvidiaGpuMemoryTemperaturePacket packet, out DriverIoctlFailure? failure)
        {
            packet = NvidiaGpuMemoryTemperaturePacket.Create(segment, bus, device, function);

            return TryExecuteGPUIoctl(backend, IOCTL_GPU_NVIDIA_MEMORY_TEMPERATURE_READ, ref packet, true, out _, out failure);
        }

        /// <summary>
        /// Attempts to read AMD GPU memory temperatures.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadAmdGpuMemoryTemperatures(NativeHardwareBackend backend, ushort segment, byte bus, byte device, byte function, out AmdGpuMemoryTemperaturePacket packet, out DriverIoctlFailure? failure)
        {
            packet = AmdGpuMemoryTemperaturePacket.Create(segment, bus, device, function);

            return TryExecuteGPUIoctl(backend, IOCTL_GPU_AMD_MEMORY_TEMPERATURE_READ, ref packet, true, out _, out failure);
        }

        /// <summary>
        /// Reads thermal, clock, and fan PWM telemetry from a supported AMD Cedar adapter.
        /// </summary>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The PCI device number.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="packet">Receives the telemetry packet for each reading.</param>
        /// <param name="failure">Receives the I/O control failure, if any.</param>
        /// <returns>Whether the driver returned a complete telemetry response.</returns>
        public static bool TryReadAmdCedarGpuTelemetry(NativeHardwareBackend backend, ushort segment, byte bus, byte device, byte function, out AmdCedarGpuTelemetryPacket packet, out DriverIoctlFailure? failure)
        {
            packet = AmdCedarGpuTelemetryPacket.Create(segment, bus, device, function);

            if (TryExecuteGPUIoctl(backend, IOCTL_GPU_AMD_CEDAR_TELEMETRY_READ, ref packet, true, out _, out failure))
            {
                return true;
            }

            packet = default;

            return false;
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates GPU IOCTL.
        /// </summary>
        /// <param name="functionOffset">The function offset used by the operation.</param>
        /// <param name="access">The I/O control access mode.</param>
        /// <returns>A new GPU IOCTL instance.</returns>
        private static uint CreateGPUIoctl(uint functionOffset, IoControlAccess access)
        {
            return Kernel32.CtlCode(
                InteropConstants.HAWK_DEVICE_TYPE,
                InteropConstants.HAWK_IOCTL_GPU_BASE + functionOffset,
                IoControlMethod.Buffered,
                access);
        }

        /// <summary>
        /// Reads a GPU telemetry packet through the driver.
        /// </summary>
        /// <typeparam name="T">The packet type.</typeparam>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="ioctl">The IOCTL code.</param>
        /// <param name="packet">The request and response packet.</param>
        /// <param name="hasOutput">Whether the driver returns a packet.</param>
        /// <param name="errorCode">Receives the native error code.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether the request succeeded with a complete response.</returns>
        private static bool TryExecuteGPUIoctl<T>(NativeHardwareBackend backend, uint ioctl, ref T packet, bool hasOutput, out int errorCode, out DriverIoctlFailure? failure)
            where T : struct
        {
            if (!TryAcquireAccess(
                HardwareAccessLock.Pci,
                backend,
                ioctl,
                out var guard,
                out errorCode,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                // Send GPU requests through the shared driver ABI and reject short responses before copying native result data.
                var  size             = Marshal.SizeOf(typeof(T));
                var  buffer           = Marshal.AllocHGlobal(size);
                bool structureWritten = false;

                try
                {
                    Marshal.StructureToPtr(packet, buffer, false);

                    structureWritten = true;

                    var result = backend.TryControlObserved(
                        ioctl,
                        buffer,
                        (uint)size,
                        hasOutput ? buffer : IntPtr.Zero,
                        hasOutput ? (uint)size : 0,
                        out var bytesReturned,
                        out errorCode,
                        out failure);

                    if (hasOutput && (result || bytesReturned > 0))
                    {
                        packet = Marshal.PtrToStructure<T>(buffer);
                    }

                    if (result && hasOutput && bytesReturned < (uint)size)
                    {
                        failure = backend.ReportInvalidIoctlResponse(ioctl, (uint)size, (uint)size, bytesReturned);

                        return false;
                    }

                    return result;
                }
                finally
                {
                    if (structureWritten)
                    {
                        Marshal.DestroyStructure<T>(buffer);
                    }

                    Marshal.FreeHGlobal(buffer);
                }
            }
        }

        #endregion
    }
}
