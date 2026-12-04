// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents mainboard chip transport registration packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct MainboardChipTransportRegistrationPacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Carries the generation-bound chip handle assigned by the native driver.
        /// </summary>
        public uint ChipIndex;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public uint Reserved;

        /// <summary>
        /// Carries the chip value exchanged with the native API.
        /// </summary>
        public MainboardChipInfo Chip;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the mainboard chip transport registration packet component.
        /// </summary>
        /// <param name="chip">The detected hardware chip model.</param>
        /// <returns>The value produced by create.</returns>
        public static MainboardChipTransportRegistrationPacket Create(MainboardChipInfo chip)
        {
            return new MainboardChipTransportRegistrationPacket
            {
                Size    = (uint)Marshal.SizeOf<MainboardChipTransportRegistrationPacket>(),
                Version = InteropConstants.MAINBOARD_CHIP_TRANSPORT_VERSION,
                Chip    = chip,
            };
        }

        #endregion
    }
}
