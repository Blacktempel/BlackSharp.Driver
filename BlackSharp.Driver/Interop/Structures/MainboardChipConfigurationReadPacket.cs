// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents mainboard chip configuration read packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct MainboardChipConfigurationReadPacket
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
        /// Carries the config index port value exchanged with the native API.
        /// </summary>
        public ushort ConfigIndexPort;

        /// <summary>
        /// Carries the mode value exchanged with the native API.
        /// </summary>
        public MainboardChipConfigurationMode Mode;

        /// <summary>
        /// Carries the flags value exchanged with the native API.
        /// </summary>
        public MainboardChipConfigurationReadFlags Flags;

        /// <summary>
        /// Carries the logical device number value exchanged with the native API.
        /// </summary>
        public byte LogicalDeviceNumber;

        /// <summary>
        /// Carries the register index value exchanged with the native API.
        /// </summary>
        public byte RegisterIndex;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public byte Value;

        /// <summary>
        /// Carries the reserved 0 value exchanged with the native API.
        /// </summary>
        public byte Reserved0;

        /// <summary>
        /// Carries the reserved 1 value exchanged with the native API.
        /// </summary>
        public ushort Reserved1;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the mainboard chip configuration read packet component.
        /// </summary>
        /// <param name="configIndexPort">The config index port used by the operation.</param>
        /// <param name="mode">The mode used by the operation.</param>
        /// <param name="registerIndex">The register index used by the operation.</param>
        /// <param name="logicalDeviceNumber">The logical device number involved in the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static MainboardChipConfigurationReadPacket Create(
            ushort configIndexPort,
            MainboardChipConfigurationMode mode,
            byte registerIndex,
            byte? logicalDeviceNumber = null)
        {
            return new MainboardChipConfigurationReadPacket
            {
                Size                = (uint)Marshal.SizeOf<MainboardChipConfigurationReadPacket>(),
                Version             = InteropConstants.MAINBOARD_CHIP_CONFIGURATION_VERSION,
                ConfigIndexPort     = configIndexPort,
                Mode                = mode,
                Flags               = logicalDeviceNumber.HasValue
                                    ? MainboardChipConfigurationReadFlags.UseLogicalDevice
                                    : MainboardChipConfigurationReadFlags.None,
                LogicalDeviceNumber = logicalDeviceNumber.GetValueOrDefault(),
                RegisterIndex       = registerIndex,
            };
        }

        #endregion
    }
}
