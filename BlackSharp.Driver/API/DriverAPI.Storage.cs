// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;
using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32 = BlackSharp.Core.Interop.Windows.Native.Kernel32;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides ATA SMART read operations through the native driver.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Defines the maximum accepted physical disk number.
        /// </summary>
        private const uint MaximumStorageDiskNumber = 4095;

        /// <summary>
        /// Identifies the read-only storage SMART request.
        /// </summary>
        private static readonly uint IOCTL_STORAGE_SMART_READ = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_STORAGE_BASE,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        #endregion

        #region Public

        /// <summary>
        /// Attempts to read one ATA SMART sector through an internal storage request.
        /// </summary>
        /// <param name="backend">The open native hardware backend.</param>
        /// <param name="diskNumber">The Windows physical disk number.</param>
        /// <param name="feature">The supported ATA SMART read feature.</param>
        /// <param name="data">Receives one complete SMART sector.</param>
        /// <param name="failure">Receives details of an I/O control or response-validation failure.</param>
        /// <returns><see langword="true"/> when a complete sector was returned.</returns>
        public static bool TryReadStorageSmartPage(NativeHardwareBackend backend, uint diskNumber, byte feature,
            out byte[] data, out DriverIoctlFailure? failure)
        {
            data    = null;
            failure = null;

            if (backend == null
             || diskNumber > MaximumStorageDiskNumber
             || (feature != StorageSmartPacket.ReadDataFeature
                 && feature != StorageSmartPacket.ReadThresholdsFeature))
            {
                return false;
            }

            var packet = StorageSmartPacket.Create(diskNumber, feature);
            var size   = (uint)Marshal.SizeOf<StorageSmartPacket>();

            if (!backend.TryControlObserved(IOCTL_STORAGE_SMART_READ, ref packet, size, ref packet, size,
                out var bytesReturned, out _, out failure))
            {
                return false;
            }

            if (bytesReturned != size
             || packet.Data == null
             || packet.Data.Length != StorageSmartPacket.SectorSize
             || packet.DiskNumber != diskNumber
             || packet.Feature != feature
             || packet.Size != size
             || packet.Version != StorageSmartPacket.PacketVersion)
            {
                failure = backend.ReportInvalidIoctlResponse(IOCTL_STORAGE_SMART_READ, size, size, bytesReturned);
                return false;
            }

            data = packet.Data;
            return true;
        }

        #endregion
    }
}
