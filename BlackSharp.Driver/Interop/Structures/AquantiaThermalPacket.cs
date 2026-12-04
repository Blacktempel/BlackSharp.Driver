// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Exchanges an Atlantic-2 adapter selection, PCI identity and firmware temperature.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct AquantiaThermalPacket
    {
        #region Fields

        /// <summary>
        /// Identifies the native packet layout version.
        /// </summary>
        public const uint PacketVersion = 1;

        /// <summary>
        /// Selects lookup by the packed PCI address.
        /// </summary>
        public const uint PciAddressLookupIndex = uint.MaxValue;

        /// <summary>
        /// Contains the native packet size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Contains the native packet version.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Selects a supported adapter by index or by PCI address when set to <see cref="uint.MaxValue"/>.
        /// </summary>
        public uint Index;

        /// <summary>
        /// Selects an adapter by PCI address or receives the address of an indexed adapter.
        /// </summary>
        public uint PciAddress;

        /// <summary>
        /// Receives the Aquantia PCI device identifier.
        /// </summary>
        public uint DeviceID;

        /// <summary>
        /// Receives the signed firmware temperature in degrees Celsius.
        /// </summary>
        public int TemperatureCelsius;

        #endregion

        #region Public

        /// <summary>
        /// Creates a request that discovers an adapter by its supported-adapter index.
        /// </summary>
        /// <param name="index">The zero-based supported-adapter index.</param>
        /// <returns>The initialized request packet.</returns>
        public static AquantiaThermalPacket CreateForIndex(uint index)
        {
            return new AquantiaThermalPacket
            {
                Size    = (uint)Marshal.SizeOf<AquantiaThermalPacket>(),
                Version = PacketVersion,
                Index   = index,
            };
        }

        /// <summary>
        /// Creates a request that reopens a previously discovered PCI adapter.
        /// </summary>
        /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
        /// <returns>The initialized request packet.</returns>
        public static AquantiaThermalPacket CreateForPciAddress(uint pciAddress)
        {
            return new AquantiaThermalPacket
            {
                Size       = (uint)Marshal.SizeOf<AquantiaThermalPacket>(),
                Version    = PacketVersion,
                Index      = PciAddressLookupIndex,
                PciAddress = pciAddress,
            };
        }

        #endregion
    }
}
