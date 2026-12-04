// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;

namespace BlackSharp.Driver.Mainboard
{
    /// <summary>
    /// Represents mainboard chip identity data.
    /// </summary>
    public readonly struct MainboardChipIdentity
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="MainboardChipIdentity"/> class.
        /// </summary>
        /// <param name="vendor">The detected hardware vendor.</param>
        /// <param name="chip">The detected hardware chip model.</param>
        /// <param name="vendorName">The display name of the hardware vendor.</param>
        /// <param name="chipName">The display name of the hardware chip.</param>
        public MainboardChipIdentity(MainboardChipVendor vendor, MainboardChipModel chip, string vendorName, string chipName)
        {
            Vendor     = vendor;
            Chip       = chip;
            VendorName = vendorName;
            ChipName   = chipName;
        }

        #endregion

        #region Properties

        /// <summary>
        /// Gets the vendor.
        /// </summary>
        public MainboardChipVendor Vendor { get; }

        /// <summary>
        /// Gets the chip.
        /// </summary>
        public MainboardChipModel Chip { get; }

        /// <summary>
        /// Gets the vendor name.
        /// </summary>
        public string VendorName { get; }

        /// <summary>
        /// Gets the chip name.
        /// </summary>
        public string ChipName { get; }

        #endregion
    }
}
