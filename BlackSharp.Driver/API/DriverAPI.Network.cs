// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Models;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;
using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32 = BlackSharp.Core.Interop.Windows.Native.Kernel32;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides read-only Atlantic-2 network thermal operations.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Limits the index to the native driver's allowed range.
        /// </summary>
        private const uint MaximumAquantiaThermalIndex = 31;

        /// <summary>
        /// Identifies the read-only network thermal driver request.
        /// </summary>
        private static readonly uint IOCTL_NETWORK_AQUANTIA_TEMPERATURE_READ = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_NETWORK_THERMAL_BASE,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        #endregion

        #region Public
        /// <summary>
        /// Reads an indexed Aquantia Atlantic-2 temperature through the native hardware driver.
        /// </summary>
        /// <param name="backend">The open native hardware backend.</param>
        /// <param name="index">The zero-based supported-adapter index.</param>
        /// <param name="reading">Receives the PCI identity and Celsius temperature.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the adapter returned a complete reading.</returns>
        public static bool TryReadAquantiaTemperature(NativeHardwareBackend backend, uint index, out AquantiaThermalReading reading, out DriverIoctlFailure? failure)
        {
            reading = default;
            failure = null;

            return backend != null && index <= MaximumAquantiaThermalIndex
                && TryReadAquantiaTemperatureCore(backend, AquantiaThermalPacket.CreateForIndex(index), out reading, out failure);
        }

        /// <summary>
        /// Reads a previously discovered Atlantic-2 adapter by its packed PCI address.
        /// </summary>
        /// <param name="backend">The open native hardware backend.</param>
        /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
        /// <param name="reading">Receives the PCI identity and Celsius temperature.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the adapter returned a complete reading.</returns>
        public static bool TryReadAquantiaTemperatureByPciAddress(NativeHardwareBackend backend, uint pciAddress, out AquantiaThermalReading reading, out DriverIoctlFailure? failure)
        {
            reading = default;
            failure = null;

            return backend != null
                && TryReadAquantiaTemperatureCore(backend, AquantiaThermalPacket.CreateForPciAddress(pciAddress), out reading, out failure);
        }

        #endregion

        #region Private

        /// <summary>
        /// Reads and validates an Aquantia thermal packet.
        /// </summary>
        /// <param name="backend">The open native backend.</param>
        /// <param name="packet">The request packet.</param>
        /// <param name="reading">Receives the validated reading.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether the reply contains a complete reading.</returns>
        private static bool TryReadAquantiaTemperatureCore(
            NativeHardwareBackend backend,
            AquantiaThermalPacket packet,
            out AquantiaThermalReading reading,
            out DriverIoctlFailure? failure)
        {
            reading = default;

            var requestedPciAddress = packet.PciAddress;
            var lookupByPciAddress  = packet.Index == AquantiaThermalPacket.PciAddressLookupIndex;

            var size = (uint)Marshal.SizeOf<AquantiaThermalPacket>();

            var succeeded = backend.TryControlObserved(
                IOCTL_NETWORK_AQUANTIA_TEMPERATURE_READ,
                ref packet,
                size,
                ref packet,
                size,
                out var bytesReturned,
                out _,
                out failure);

            var invalidResponse = bytesReturned != size
                               || packet.DeviceID > ushort.MaxValue
                               || (lookupByPciAddress && packet.PciAddress != requestedPciAddress);

            if (succeeded && invalidResponse)
            {
                failure = backend.ReportInvalidIoctlResponse(IOCTL_NETWORK_AQUANTIA_TEMPERATURE_READ, size, size, bytesReturned);
            }

            if (!succeeded || invalidResponse)
            {
                return false;
            }

            reading = new AquantiaThermalReading(
                packet.PciAddress,
                (ushort)packet.DeviceID,
                packet.TemperatureCelsius);

            return true;
        }

        #endregion
    }
}
