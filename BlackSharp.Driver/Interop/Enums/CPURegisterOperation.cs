// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported CPU register operation values.
    /// </summary>
    public enum CPURegisterOperation : byte
    {
        /// <summary>
        /// Selects the read operation.
        /// </summary>
        Read  = 0,

        /// <summary>
        /// Selects the write operation.
        /// </summary>
        Write = 1,

        /// <summary>
        /// Selects the clear operation.
        /// </summary>
        Clear = 2,
    }
}
