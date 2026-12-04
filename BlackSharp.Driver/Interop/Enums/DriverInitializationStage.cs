// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines driver initialization stages exchanged with HAWK.
    /// </summary>
    public enum DriverInitializationStage : uint
    {
        /// <summary>
        /// Indicates that no initialization stage has executed.
        /// </summary>
        None = 0,

        /// <summary>
        /// Selects the control device creation stage.
        /// </summary>
        CreateDevice = 1,

        /// <summary>
        /// Selects the symbolic link creation stage.
        /// </summary>
        CreateSymbolicLink = 2,

        /// <summary>
        /// Selects the NVIDIA GPU initialization stage.
        /// </summary>
        NvidiaInitialize = 3,

        /// <summary>
        /// Selects the SMBus manager allocation stage.
        /// </summary>
        AllocateSMBusManager = 4,

        /// <summary>
        /// Selects the Super I/O manager allocation stage.
        /// </summary>
        AllocateSuperIOManager = 5,

        /// <summary>
        /// Selects the NVIDIA monitoring session stage.
        /// </summary>
        NvidiaOpenSession = 6,

        /// <summary>
        /// Indicates that every initialization stage completed successfully.
        /// </summary>
        Complete = 7,
    }
}
