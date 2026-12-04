// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported dedicated GIGABYTE ITE controller operations.
    /// </summary>
    public enum GigabyteIteControllerOperation : byte
    {
        /// <summary>
        /// Acquires exclusive ownership and captures the original controller state.
        /// </summary>
        Acquire = 0,

        /// <summary>
        /// Changes the controller enable state for the owning device handle.
        /// </summary>
        SetEnabled = 1,

        /// <summary>
        /// Restores the captured state and releases ownership.
        /// </summary>
        Release = 2,
    }
}
