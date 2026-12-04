// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip register operation values.
    /// </summary>
    public enum MainboardChipRegisterOperation : byte
    {
        /// <summary>
        /// Selects the read operation.
        /// </summary>
        Read  = 0,

        /// <summary>
        /// Selects the write operation.
        /// </summary>
        Write = 1,
    }
}
