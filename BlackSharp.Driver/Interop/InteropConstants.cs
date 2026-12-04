// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop
{
    /// <summary>
    /// Provides the interop constants implementation used by the hardware monitoring system.
    /// </summary>
    public static class InteropConstants
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of SMBus TRANSFER MAX LENGTH.
        /// </summary>
        public const int SMBUS_TRANSFER_MAX_LENGTH = 32;

        /// <summary>
        /// Carries the HAWK DEVICE TYPE value exchanged with the native API.
        /// </summary>
        public const uint HAWK_DEVICE_TYPE                    = 0x8000;

        /// <summary>
        /// Carries the HAWK IOCTL CORE BASE value exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_CORE_BASE                = 0x800;

        /// <summary>
        /// Carries the HAWK IOCTL CPU BASE value exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_CPU_BASE                 = 0x840;

        /// <summary>
        /// Carries the HAWK IOCTL EMBEDDED CONTROLLER BASE value exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE = 0x860;

        /// <summary>
        /// Carries the HAWK IOCTL MAINBOARD CHIP BASE value exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_MAINBOARD_CHIP_BASE      = 0x880;

        /// <summary>
        /// Carries the HAWK IOCTL SMBus BASE value exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_SMBUS_BASE               = 0x8A0;

        /// <summary>
        /// Carries the HAWK IOCTL GPU BASE value exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_GPU_BASE                 = 0x8C0;

        /// <summary>
        /// Carries the HAWK ACPI thermal-zone I/O control base exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_ACPI_THERMAL_BASE        = 0x8E0;

        /// <summary>
        /// Carries the HAWK network thermal I/O control base exchanged with the native API.
        /// </summary>
        public const uint HAWK_IOCTL_NETWORK_THERMAL_BASE     = 0x900;

        /// <summary>
        /// Defines the base function number for HAWK storage I/O controls.
        /// </summary>
        public const uint HAWK_IOCTL_STORAGE_BASE             = 0x920;

        /// <summary>
        /// Carries the HAWK INITIALIZATION RESULT VERSION value exchanged with the native API.
        /// </summary>
        public const uint HAWK_INITIALIZATION_RESULT_VERSION            = 1;

        /// <summary>
        /// Carries the MAINBOARD CHIP INFO VERSION value exchanged with the native API.
        /// </summary>
        public const uint MAINBOARD_CHIP_INFO_VERSION                   = 1;

        /// <summary>
        /// Carries the MAINBOARD CHIP REGISTER ACCESS VERSION value exchanged with the native API.
        /// </summary>
        public const uint MAINBOARD_CHIP_REGISTER_ACCESS_VERSION        = 1;

        /// <summary>
        /// Carries the MAINBOARD CHIP configuration VERSION value exchanged with the native API.
        /// </summary>
        public const uint MAINBOARD_CHIP_CONFIGURATION_VERSION          = 1;

        /// <summary>
        /// Carries the MAINBOARD CHIP TRANSPORT VERSION value exchanged with the native API.
        /// </summary>
        public const uint MAINBOARD_CHIP_TRANSPORT_VERSION              = 1;

        /// <summary>
        /// Carries the CPU ACCESS VERSION value exchanged with the native API.
        /// </summary>
        public const uint CPU_ACCESS_VERSION                            = 1;

        /// <summary>
        /// Carries the EMBEDDED CONTROLLER ACCESS VERSION value exchanged with the native API.
        /// </summary>
        public const uint EMBEDDED_CONTROLLER_ACCESS_VERSION            = 1;

        /// <summary>
        /// Identifies the raw-register Lenovo Legion controller packet contract.
        /// </summary>
        public const uint LENOVO_LEGION_EC_ACCESS_VERSION               = 1;

        /// <summary>
        /// Carries the GPU ACCESS VERSION value exchanged with the native API.
        /// </summary>
        public const uint GPU_ACCESS_VERSION                            = 1;

        #endregion
    }
}
