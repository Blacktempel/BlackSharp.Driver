// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip flags values.
    /// </summary>
    [Flags]
    public enum MainboardChipFlags : uint
    {
        /// <summary>
        /// Indicates that no mainboard chip flags are enabled.
        /// </summary>
        None                     = 0x00000000,

        /// <summary>
        /// Enables the has config port behavior.
        /// </summary>
        HasConfigPort            = 0x00000001,

        /// <summary>
        /// Enables the has runtime I/O behavior.
        /// </summary>
        HasRuntimeIo             = 0x00000002,

        /// <summary>
        /// Enables the has banked runtime I/O behavior.
        /// </summary>
        HasBankedRuntimeIo       = 0x00000004,

        /// <summary>
        /// Enables the runtime base invalid behavior.
        /// </summary>
        RuntimeBaseInvalid       = 0x00000008,

        /// <summary>
        /// Enables the runtime initialized behavior.
        /// </summary>
        RuntimeInitialized       = 0x00000010,

        /// <summary>
        /// Enables the runtime uses esio page mutex behavior.
        /// </summary>
        RuntimeUsesEsioPageMutex = 0x00000020,

        /// <summary>
        /// Enables the runtime uses direct I/O behavior.
        /// </summary>
        RuntimeUsesDirectIo      = 0x00000040,
    }
}
