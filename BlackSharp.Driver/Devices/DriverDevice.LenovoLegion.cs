// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Provides owned Legion EC access through this device's native session.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Public

        /// <summary>
        /// Reads raw fan, temperature and target register values from the native controller.
        /// </summary>
        /// <param name="state">Receives the raw controller packet.</param>
        /// <param name="failure">Receives the native or packet validation failure.</param>
        /// <returns>Whether supported firmware returned a valid response packet.</returns>
        /// <exception cref="ObjectDisposedException">
        /// This device has been disposed.
        /// </exception>
        public bool TryReadLenovoLegionEcState(
            out LenovoLegionEcPacket state,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadLenovoLegionEcState(Handle, out state, out failure);
        }

        /// <summary>
        /// Passes one raw fan target to the native table update operation.
        /// </summary>
        /// <param name="fanIndex">CPU fan zero or GPU fan one.</param>
        /// <param name="targetRaw">The raw byte target; the native controller validates its captured table limit.</param>
        /// <param name="expectedMaximumRaw">The nonzero final table point from the preceding controller read.</param>
        /// <param name="failure">Receives the native or packet validation failure.</param>
        /// <returns>Whether the native table update completed.</returns>
        /// <exception cref="ObjectDisposedException">
        /// This device has been disposed.
        /// </exception>
        public bool TrySetLenovoLegionFanTarget(
            byte fanIndex,
            byte targetRaw,
            byte expectedMaximumRaw,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TrySetLenovoLegionFanTarget(Handle, fanIndex, targetRaw, expectedMaximumRaw, out failure);
        }

        /// <summary>
        /// Requests restoration of one captured fan table when its firmware mode still matches.
        /// </summary>
        /// <param name="fanIndex">CPU fan zero or GPU fan one.</param>
        /// <param name="failure">Receives the native or packet validation failure.</param>
        /// <returns>Whether restoration completed or the channel was already unmodified.</returns>
        /// <exception cref="ObjectDisposedException">
        /// This device has been disposed.
        /// </exception>
        public bool TryRestoreLenovoLegionFan(
            byte fanIndex,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryRestoreLenovoLegionFan(Handle, fanIndex, out failure);
        }

        /// <summary>
        /// Requests restoration of all captured fan tables and release of this device's native snapshot.
        /// </summary>
        /// <param name="failure">Receives the native or packet validation failure.</param>
        /// <returns>Whether all modified tables were restored or no snapshot remained.</returns>
        /// <exception cref="ObjectDisposedException">
        /// This device has been disposed.
        /// </exception>
        public bool TryReleaseLenovoLegionFanControl(out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReleaseLenovoLegionFanControl(Handle, out failure);
        }

        #endregion
    }
}
