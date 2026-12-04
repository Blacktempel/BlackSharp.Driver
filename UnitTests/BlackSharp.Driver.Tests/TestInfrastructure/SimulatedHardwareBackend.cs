// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Synchronization;

namespace BlackSharp.Driver.Tests.TestInfrastructure
{
    /// <summary>
    /// Provides a backend for simulated requests that do not access shared hardware.
    /// </summary>
    internal abstract class SimulatedHardwareBackend : NativeHardwareBackend
    {
        #region Internal

        /// <summary>
        /// Returns an empty synchronization scope for the simulated request.
        /// </summary>
        /// <param name="accessLock">The lock domain requested by the simulated operation.</param>
        /// <returns><see langword="null"/> for the empty scope.</returns>
        internal override IDisposable AcquireHardwareAccess(HardwareAccessLock accessLock)
        {
            return null;
        }

        #endregion
    }
}
