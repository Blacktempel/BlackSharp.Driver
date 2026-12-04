// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines driver initialization states exchanged with HAWK.
    /// </summary>
    public enum DriverInitializationState : uint
    {
        /// <summary>
        /// Indicates that initialization has not been attempted.
        /// </summary>
        Uninitialized = 0,

        /// <summary>
        /// Indicates that initialization is currently executing.
        /// </summary>
        Initializing = 1,

        /// <summary>
        /// Indicates that initialization completed successfully.
        /// </summary>
        Initialized = 2,

        /// <summary>
        /// Indicates that the last initialization attempt failed.
        /// </summary>
        Failed = 3,

        /// <summary>
        /// Indicates that the driver is unloading.
        /// </summary>
        Unloading = 4,
    }
}
