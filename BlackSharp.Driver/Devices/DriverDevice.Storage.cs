// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Provides ATA SMART read operations for a driver device.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Public

        /// <summary>
        /// Attempts to read one ATA SMART sector through the Windows storage miniport.
        /// </summary>
        /// <param name="diskNumber">The Windows physical disk number.</param>
        /// <param name="feature">SMART READ DATA or READ THRESHOLDS.</param>
        /// <param name="data">Receives the SMART sector.</param>
        /// <param name="failure">Receives details of an I/O control or response-validation failure.</param>
        /// <returns><see langword="true"/> when a complete sector was returned.</returns>
        public bool TryReadStorageSmartPage(uint diskNumber, byte feature, out byte[] data, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadStorageSmartPage(_backend, diskNumber, feature, out data, out failure);
        }

        #endregion
    }
}
