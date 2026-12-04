// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip register access flags values.
    /// </summary>
    [Flags]
    public enum MainboardChipRegisterAccessFlags : ushort
    {
        /// <summary>
        /// Indicates that no mainboard chip register access flags are enabled.
        /// </summary>
        None             = 0x0000,

        /// <summary>
        /// Enables the use bank behavior.
        /// </summary>
        UseBank          = 0x0001,

        /// <summary>
        /// Enables the use esio page mutex behavior.
        /// </summary>
        UseEsioPageMutex = 0x0002,

        /// <summary>
        /// Enables the use index byte behavior.
        /// </summary>
        UseIndexByte     = 0x0004,
    }
}
