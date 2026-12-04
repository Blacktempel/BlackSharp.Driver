// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Models
{
    /// <summary>
    /// Describes one Atlantic-2 network controller's firmware temperature.
    /// </summary>
    public readonly struct AquantiaThermalReading
    {
        #region Constructor

        /// <summary>
        /// Creates a network-controller thermal reading.
        /// </summary>
        /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
        /// <param name="deviceID">The PCI device identifier.</param>
        /// <param name="temperatureCelsius">The signed firmware temperature in Celsius.</param>
        public AquantiaThermalReading(uint pciAddress, ushort deviceID, int temperatureCelsius)
        {
            PciAddress = pciAddress;
            DeviceID = deviceID;
            TemperatureCelsius = temperatureCelsius;
        }

        #endregion

        #region Properties

        /// <summary>
        /// Gets the packed PCI bus, device and function address.
        /// </summary>
        public uint PciAddress { get; }

        /// <summary>
        /// Gets the PCI device identifier.
        /// </summary>
        public ushort DeviceID { get; }

        /// <summary>
        /// Gets the temperature in degrees Celsius.
        /// </summary>
        public int TemperatureCelsius { get; }

        #endregion
    }
}
