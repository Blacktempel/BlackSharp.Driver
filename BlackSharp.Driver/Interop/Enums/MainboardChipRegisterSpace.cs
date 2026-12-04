// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip register space values.
    /// </summary>
    public enum MainboardChipRegisterSpace : byte
    {
        /// <summary>
        /// Identifies the runtime mainboard chip register space option.
        /// </summary>
        Runtime       = 0,

        /// <summary>
        /// Identifies the configuration mainboard chip register space option.
        /// </summary>
        Configuration = 1,
    }
}
