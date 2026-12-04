// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Interop.Models;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Implements network hardware-access operations for an open driver device.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Public

        /// <summary>
        /// Attempts to read one indexed Aquantia Atlantic-2 firmware temperature.
        /// </summary>
        /// <param name="index">The zero-based supported-adapter index.</param>
        /// <param name="reading">Receives the temperature and PCI identity.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the read completed.</returns>
        public bool TryReadAquantiaTemperature(uint index, out AquantiaThermalReading reading, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAquantiaTemperature(Handle, index, out reading, out failure);
        }

        /// <summary>
        /// Attempts to read a previously discovered Aquantia Atlantic-2 adapter by PCI address.
        /// </summary>
        /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
        /// <param name="reading">Receives the temperature and PCI identity.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the read completed.</returns>
        public bool TryReadAquantiaTemperatureByPciAddress(uint pciAddress, out AquantiaThermalReading reading, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAquantiaTemperatureByPciAddress(Handle, pciAddress, out reading, out failure);
        }

        #endregion
    }
}
