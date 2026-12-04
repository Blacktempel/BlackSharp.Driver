// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip configuration read flags values.
    /// </summary>
    [Flags]
    public enum MainboardChipConfigurationReadFlags : ushort
    {
        /// <summary>
        /// Indicates that no mainboard chip configuration read flags are enabled.
        /// </summary>
        None             = 0x0000,

        /// <summary>
        /// Enables the use logical device behavior.
        /// </summary>
        UseLogicalDevice = 0x0001,
    }
}
