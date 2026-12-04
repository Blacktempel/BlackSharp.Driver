// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported embedded controller command operation values.
    /// </summary>
    public enum EmbeddedControllerCommandOperation : byte
    {
        /// <summary>
        /// Selects the read operation.
        /// </summary>
        Read = 0,

        /// <summary>
        /// Selects the write operation.
        /// </summary>
        Write = 1,
    }
}
