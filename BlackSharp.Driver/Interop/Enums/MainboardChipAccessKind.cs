// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip access kind values.
    /// </summary>
    public enum MainboardChipAccessKind : ushort
    {
        /// <summary>
        /// Indicates that the mainboard chip access kind value could not be determined.
        /// </summary>
        Unknown = 0,

        /// <summary>
        /// Identifies the super I/O config only mainboard chip access kind option.
        /// </summary>
        SuperIoConfigOnly      = 1,

        /// <summary>
        /// Identifies the super I/O indexed I/O mainboard chip access kind option.
        /// </summary>
        SuperIoIndexedIo       = 2,

        /// <summary>
        /// Identifies the super I/O banked indexed I/O mainboard chip access kind option.
        /// </summary>
        SuperIoBankedIndexedIo = 3,

        /// <summary>
        /// Identifies the ACPI EC mainboard chip access kind option.
        /// </summary>
        AcpiEc                 = 4,

        /// <summary>
        /// Identifies the BIOS interface mainboard chip access kind option.
        /// </summary>
        BiosInterface          = 5,

        /// <summary>
        /// Identifies the SMBus mainboard chip access kind option.
        /// </summary>
        SMBus                  = 6,
    }
}
