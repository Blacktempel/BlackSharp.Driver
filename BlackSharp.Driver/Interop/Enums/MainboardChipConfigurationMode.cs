// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip configuration mode values.
    /// </summary>
    public enum MainboardChipConfigurationMode : ushort
    {
        /// <summary>
        /// Identifies the Winbond Nuvoton Fintek mainboard chip configuration mode option.
        /// </summary>
        WinbondNuvotonFintek = 0,

        /// <summary>
        /// Identifies the ITE legacy mainboard chip configuration mode option.
        /// </summary>
        IteLegacy            = 1,

        /// <summary>
        /// Identifies the SMSC mainboard chip configuration mode option.
        /// </summary>
        Smsc                 = 2,
    }
}
