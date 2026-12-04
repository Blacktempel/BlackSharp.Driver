// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents mainboard chip configuration control packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct MainboardChipConfigurationControlPacket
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
        /// Carries the operation value exchanged with the native API.
        /// </summary>
        public MainboardChipConfigurationControlOperation Operation;

        /// <summary>
        /// Carries the expected chip ID value exchanged with the native API.
        /// </summary>
        public ushort ExpectedChipID;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public uint Reserved;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the mainboard chip configuration control packet component.
        /// </summary>
        /// <param name="configIndexPort">The config index port used by the operation.</param>
        /// <param name="mode">The mode used by the operation.</param>
        /// <param name="operation">The operation used by the operation.</param>
        /// <param name="expectedChipID">The expected chip ID used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static MainboardChipConfigurationControlPacket Create(
            ushort configIndexPort,
            MainboardChipConfigurationMode mode,
            MainboardChipConfigurationControlOperation operation,
            ushort expectedChipID)
        {
            return new MainboardChipConfigurationControlPacket
            {
                Size            = (uint)Marshal.SizeOf<MainboardChipConfigurationControlPacket>(),
                Version         = InteropConstants.MAINBOARD_CHIP_CONFIGURATION_VERSION,
                ConfigIndexPort = configIndexPort,
                Mode            = mode,
                Operation       = operation,
                ExpectedChipID  = expectedChipID,
            };
        }

        #endregion
    }
}
