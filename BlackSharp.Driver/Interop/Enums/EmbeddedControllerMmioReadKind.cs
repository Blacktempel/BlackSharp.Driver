// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported embedded controller MMIO read kind values.
    /// </summary>
    public enum EmbeddedControllerMmioReadKind : ushort
    {
        /// <summary>
        /// Indicates that the embedded controller MMIO read kind value could not be determined.
        /// </summary>
        Unknown = 0,

        /// <summary>
        /// Identifies the Intel PCI BAR embedded controller MMIO read kind option.
        /// </summary>
        IntelPciBar           = 1,

        /// <summary>
        /// Identifies the AMD PCI config range embedded controller MMIO read kind option.
        /// </summary>
        AmdPciConfigRange     = 2,

        /// <summary>
        /// Identifies the Intel firmware BAR embedded controller MMIO read kind option.
        /// </summary>
        IntelFirmwareBar      = 3,

        /// <summary>
        /// Identifies the ITE H2RAM embedded controller MMIO read kind option.
        /// </summary>
        IteH2Ram              = 4,

        /// <summary>
        /// Identifies the Intel CS1GIR1 indexed I/O embedded controller MMIO read kind option.
        /// </summary>
        IntelCs1Gir1IndexedIo = 5,
    }
}
