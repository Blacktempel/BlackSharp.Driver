// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported driver hardware access space values.
    /// </summary>
    public enum DriverHardwareAccessSpace : ushort
    {
        /// <summary>
        /// Indicates that the driver hardware access space value could not be determined.
        /// </summary>
        Unknown = 0,

        /// <summary>
        /// Identifies the I/O port driver hardware access space option.
        /// </summary>
        IoPort           = 1,

        /// <summary>
        /// Identifies the PCI configuration driver hardware access space option.
        /// </summary>
        PciConfiguration = 2,

        /// <summary>
        /// Identifies the physical memory driver hardware access space option.
        /// </summary>
        PhysicalMemory   = 3,

        /// <summary>
        /// Identifies the indexed I/O port driver hardware access space option.
        /// </summary>
        IndexedIoPort    = 4,

        /// <summary>
        /// Identifies the SMI call driver hardware access space option.
        /// </summary>
        SmiCall          = 5,
    }
}
