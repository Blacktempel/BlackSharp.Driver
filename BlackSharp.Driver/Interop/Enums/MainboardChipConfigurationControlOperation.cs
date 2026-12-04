// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported mainboard chip configuration control operation values.
    /// </summary>
    public enum MainboardChipConfigurationControlOperation : ushort
    {
        /// <summary>
        /// Selects the disable Nuvoton hardware monitor I/O space lock operation.
        /// </summary>
        DisableNuvotonHardwareMonitorIoSpaceLock = 1,

        /// <summary>
        /// Enables the hardware-monitor logical device on a Nuvoton NCT6701D.
        /// </summary>
        EnableNct6701DHardwareMonitor = 2,
    }
}
