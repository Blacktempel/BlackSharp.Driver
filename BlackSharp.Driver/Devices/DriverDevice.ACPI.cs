// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Implements ACPI hardware-access operations for an open driver device.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Public

        /// <summary>
        /// Attempts to read an ACPI thermal-zone temperature.
        /// </summary>
        /// <param name="devicePath">The thermal-zone device-interface path.</param>
        /// <param name="decikelvin">Receives the temperature in tenths of a kelvin.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when a complete temperature was returned.</returns>
        public bool TryReadAcpiThermalZoneTemperature(string devicePath, out uint decikelvin, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAcpiThermalZoneTemperature(Handle, devicePath, out decikelvin, out failure);
        }

        #endregion
    }
}
