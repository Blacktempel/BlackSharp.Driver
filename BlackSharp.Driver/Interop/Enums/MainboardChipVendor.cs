// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip vendor values.
    /// </summary>
    public enum MainboardChipVendor : ushort
    {
        /// <summary>
        /// Indicates that the mainboard chip vendor value could not be determined.
        /// </summary>
        Unknown = 0,

        /// <summary>
        /// Identifies the national mainboard chip vendor option.
        /// </summary>
        National                   = 1,

        /// <summary>
        /// Identifies the SMSC mainboard chip vendor option.
        /// </summary>
        Smsc                       = 2,

        /// <summary>
        /// Identifies the Nuvoton Winbond mainboard chip vendor option.
        /// </summary>
        NuvotonWinbond             = 3,

        /// <summary>
        /// Identifies the ITE mainboard chip vendor option.
        /// </summary>
        Ite                        = 4,

        /// <summary>
        /// Identifies the Fintek mainboard chip vendor option.
        /// </summary>
        Fintek                     = 5,

        /// <summary>
        /// Identifies the VIA mainboard chip vendor option.
        /// </summary>
        Via                        = 6,

        /// <summary>
        /// Identifies the ASUS embedded controller mainboard chip vendor option.
        /// </summary>
        AsusEmbeddedController     = 7,

        /// <summary>
        /// Identifies the Dell BIOS embedded controller mainboard chip vendor option.
        /// </summary>
        DellBiosEmbeddedController = 8,

        /// <summary>
        /// Identifies the aspeed mainboard chip vendor option.
        /// </summary>
        Aspeed                     = 9,

        /// <summary>
        /// Identifies the ACPI embedded controller mainboard chip vendor option.
        /// </summary>
        AcpiEmbeddedController     = 10,
    }
}
