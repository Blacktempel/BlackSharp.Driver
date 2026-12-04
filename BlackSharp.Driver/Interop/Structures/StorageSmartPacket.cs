// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Contains the request fields and sector data for an ATA SMART read.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct StorageSmartPacket
    {
        #region Fields

        /// <summary>
        /// Identifies the packet layout version.
        /// </summary>
        public const uint PacketVersion = 1;

        /// <summary>
        /// Identifies the ATA SMART READ DATA feature.
        /// </summary>
        public const byte ReadDataFeature = 0xD0;

        /// <summary>
        /// Identifies the ATA SMART READ THRESHOLDS feature.
        /// </summary>
        public const byte ReadThresholdsFeature = 0xD1;

        /// <summary>
        /// Defines the size of an ATA SMART sector.
        /// </summary>
        public const int SectorSize = 512;

        /// <summary>
        /// Contains the native packet size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Contains the native packet version.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Identifies the Windows physical disk number.
        /// </summary>
        public uint DiskNumber;

        /// <summary>
        /// Selects the supported ATA SMART feature.
        /// </summary>
        public uint Feature;

        /// <summary>
        /// Receives one complete ATA SMART sector.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = SectorSize)]
        public byte[] Data;

        #endregion

        #region Public

        /// <summary>
        /// Initializes a SMART request packet with the supplied disk number and feature.
        /// </summary>
        /// <param name="diskNumber">The Windows physical disk number.</param>
        /// <param name="feature">The ATA SMART feature.</param>
        /// <returns>The initialized request packet.</returns>
        public static StorageSmartPacket Create(uint diskNumber, byte feature)
        {
            return new StorageSmartPacket
            {
                Size       = (uint)Marshal.SizeOf<StorageSmartPacket>(),
                Version    = PacketVersion,
                DiskNumber = diskNumber,
                Feature    = feature,
                Data       = new byte[SectorSize],
            };
        }

        #endregion
    }
}
