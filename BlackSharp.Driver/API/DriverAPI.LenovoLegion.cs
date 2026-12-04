// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Windows.Enums;
using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Synchronization;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides raw register values and owned fan-table operations for supported Legion EC firmware.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Identifies the dedicated native Legion EC control request.
        /// </summary>
        internal static readonly uint IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL =
            CreateEmbeddedControllerIoctl(0x05, IoControlAccess.Read | IoControlAccess.Write);

        #endregion

        #region Public

        /// <summary>
        /// Reads raw fan, temperature and target register values from the native controller.
        /// </summary>
        /// <param name="backend">The initialized native backend.</param>
        /// <param name="state">Receives the raw controller packet on success.</param>
        /// <param name="failure">Receives the transport or response validation failure.</param>
        /// <returns>Whether an allowlisted EC returned a valid response packet.</returns>
        public static bool TryReadLenovoLegionEcState(
            NativeHardwareBackend backend,
            out LenovoLegionEcPacket state,
            out DriverIoctlFailure? failure)
        {
            state = LenovoLegionEcPacket.Create(LenovoLegionEcOperation.Query);

            return TryExecuteLenovoLegionEc(backend, ref state, out failure);
        }

        /// <summary>
        /// Passes one raw fan target to the native table update operation.
        /// </summary>
        /// <param name="backend">The initialized native backend that owns any captured snapshot.</param>
        /// <param name="fanIndex">CPU fan zero or GPU fan one.</param>
        /// <param name="targetRaw">The raw byte target; the native controller validates its captured table limit.</param>
        /// <param name="expectedMaximumRaw">The nonzero final table point from the preceding controller read.</param>
        /// <param name="failure">Receives the transport or response validation failure.</param>
        /// <returns>Whether the target table update completed.</returns>
        public static bool TrySetLenovoLegionFanTarget(
            NativeHardwareBackend backend,
            byte fanIndex,
            byte targetRaw,
            byte expectedMaximumRaw,
            out DriverIoctlFailure? failure)
        {
            failure = null;

            if (fanIndex > 1 || expectedMaximumRaw == 0)
            {
                return false;
            }

            var packet = LenovoLegionEcPacket.Create(
                LenovoLegionEcOperation.SetTarget,
                fanIndex,
                targetRaw,
                expectedMaximumRaw);

            return TryExecuteLenovoLegionEc(backend, ref packet, out failure);
        }

        /// <summary>
        /// Restores one fan's captured table when the firmware mode still matches the snapshot.
        /// </summary>
        /// <param name="backend">The initialized native backend that owns the snapshot.</param>
        /// <param name="fanIndex">CPU fan zero or GPU fan one.</param>
        /// <param name="failure">Receives the transport or response validation failure.</param>
        /// <returns>Whether restoration completed or the channel was already unmodified.</returns>
        public static bool TryRestoreLenovoLegionFan(
            NativeHardwareBackend backend,
            byte fanIndex,
            out DriverIoctlFailure? failure)
        {
            failure = null;

            if (fanIndex > 1)
            {
                return false;
            }

            var packet = LenovoLegionEcPacket.Create(LenovoLegionEcOperation.Restore, fanIndex);

            return TryExecuteLenovoLegionEc(backend, ref packet, out failure);
        }

        /// <summary>
        /// Requests restoration of all captured fan tables and release of the native session.
        /// </summary>
        /// <param name="backend">The initialized native backend that owns the snapshot.</param>
        /// <param name="failure">Receives the transport or response validation failure.</param>
        /// <returns>Whether all tables were restored or no snapshot remained.</returns>
        public static bool TryReleaseLenovoLegionFanControl(
            NativeHardwareBackend backend,
            out DriverIoctlFailure? failure)
        {
            var packet = LenovoLegionEcPacket.Create(LenovoLegionEcOperation.Release);

            return TryExecuteLenovoLegionEc(backend, ref packet, out failure);
        }

        #endregion

        #region Private

        /// <summary>
        /// Executes one serialized Legion request and validates the returned packet.
        /// </summary>
        /// <param name="backend">The initialized native backend.</param>
        /// <param name="packet">The request and response packet.</param>
        /// <param name="failure">Receives the transport or response validation failure.</param>
        /// <returns>Whether the native operation returned a complete valid response.</returns>
        private static bool TryExecuteLenovoLegionEc(
            NativeHardwareBackend backend,
            ref LenovoLegionEcPacket packet,
            out DriverIoctlFailure? failure)
        {
            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                var operation          = packet.Operation;
                var fanIndex           = packet.FanIndex;
                var targetRaw          = packet.TargetRaw;
                var expectedMaximumRaw = packet.ExpectedMaximumRaw;
                var size               = (uint)Marshal.SizeOf<LenovoLegionEcPacket>();

                if (!backend.TryControlObserved(
                    IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                    ref packet,
                    size,
                    ref packet,
                    size,
                    out var bytesReturned,
                    out _,
                    out failure))
                {
                    return false;
                }

                // Check the wire contract and register widths.
                if (bytesReturned != size
                 || packet.Size != size
                 || packet.Version != InteropConstants.LENOVO_LEGION_EC_ACCESS_VERSION
                 || packet.Operation != operation
                 || packet.FanIndex != fanIndex
                 || packet.TargetRaw != targetRaw
                 || packet.ExpectedMaximumRaw != expectedMaximumRaw
                 || packet.ManualMask > 3
                 || packet.Fan1Raw > ushort.MaxValue
                 || packet.Fan2Raw > ushort.MaxValue)
                {
                    failure = backend.ReportInvalidIoctlResponse(
                        IOCTL_EMBEDDED_CONTROLLER_LENOVO_LEGION_CONTROL,
                        size,
                        size,
                        bytesReturned);

                    return false;
                }

                return true;
            }
        }

        #endregion
    }
}
