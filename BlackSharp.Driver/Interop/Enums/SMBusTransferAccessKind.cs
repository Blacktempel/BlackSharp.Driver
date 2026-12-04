// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines controller-specific SMBus transfer variants.
    /// </summary>
    public enum SMBusTransferAccessKind : byte
    {
        /// <summary>
        /// Uses the normal transfer behavior selected by the request shape.
        /// </summary>
        Default = 0x00,

        /// <summary>
        /// Executes an SMBus process call using the read address direction.
        /// </summary>
        ProcessCallRead = 0x01,

        /// <summary>
        /// Reads one byte directly from the target using the SMBus receive byte protocol.
        /// </summary>
        ReceiveByte = 0x02,
    }
}
