// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Selects a Lenovo Legion EC query, target write or restoration operation.
    /// </summary>
    public enum LenovoLegionEcOperation : uint
    {
        /// <summary>
        /// Reads raw fan and temperature registers and native session state.
        /// </summary>
        Query = 0,

        /// <summary>
        /// Replaces one fan's ordinary target points and retains the final protective point.
        /// </summary>
        SetTarget = 1,

        /// <summary>
        /// Restores one fan's captured target table.
        /// </summary>
        Restore = 2,

        /// <summary>
        /// Restores all modified tables and releases the native snapshot.
        /// </summary>
        Release = 3,
    }
}
