// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines optional SMBus transfer transformations.
    /// </summary>
    public enum SMBusTransferFlags : byte
    {
        /// <summary>
        /// Applies no transfer transformation.
        /// </summary>
        None = 0x00,

        /// <summary>
        /// Swaps the two bytes of a 16-bit value after it is read.
        /// </summary>
        WordSwap = 0x01,
    }
}
