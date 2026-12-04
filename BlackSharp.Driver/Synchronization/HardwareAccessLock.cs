// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Synchronization
{
    /// <summary>
    /// Identifies the shared mutex required by a driver request.
    /// </summary>
    internal enum HardwareAccessLock
    {
        /// <summary>
        /// Protects CPU requests.
        /// </summary>
        CPU,

        /// <summary>
        /// Protects ISA bus requests, including indexed port and SMI access.
        /// </summary>
        IsaBus,

        /// <summary>
        /// Protects PCI requests.
        /// </summary>
        Pci,

        /// <summary>
        /// Protects SMBus requests.
        /// </summary>
        SMBus,
    }
}
