// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides system management interrupt operations exposed by the BlackSharp driver.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Defines the default SMI port.
        /// </summary>
        private const ushort DefaultSmiPort = 0x00B2;

        #endregion

        #region Public
        /// <summary>
        /// Executes an SMI read through the default command port.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="result">Receives the low sixteen bits of the firmware result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryExecuteSmiCall(NativeHardwareBackend backend, byte command, ushort argument, out ushort result, out DriverIoctlFailure? failure)
        {
            return TryExecuteSmiCall(backend, (ushort)command, argument, DefaultSmiPort, out result, out failure);
        }

        /// <summary>
        /// Executes an SMI read through the default command port.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="result">Receives the low sixteen bits of the firmware result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryExecuteSmiCall(NativeHardwareBackend backend, ushort command, ushort argument, out ushort result, out DriverIoctlFailure? failure)
        {
            return TryExecuteSmiCall(backend, command, argument, DefaultSmiPort, out result, out failure);
        }

        /// <summary>
        /// Executes an SMI read and checks the returned EAX and EBX packet fields.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="smiPort">The SMI port used by the operation.</param>
        /// <param name="result">Receives the low sixteen bits of the firmware result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryExecuteSmiCall(NativeHardwareBackend backend, ushort command, ushort argument, ushort smiPort, out ushort result, out DriverIoctlFailure? failure)
        {
            result = 0;
            var packet = DriverHardwareAccessPacket.Create(DriverHardwareAccessSpace.SmiCall, DriverHardwareAccessOperation.Read, command, argument, sizeof(ushort), 0, smiPort);

            if (!TryHardwareAccess(backend, ref packet, out failure))
            {
                return false;
            }

            // EAX and EBX are returned individually and as the packed low and high DWORDs of Value.
            if (packet.Address > uint.MaxValue
             || (uint)packet.Address != (uint)(packet.Value & uint.MaxValue)
             || packet.Offset != (uint)(packet.Value >> 32))
            {
                var size = (uint)System.Runtime.InteropServices.Marshal.SizeOf<DriverHardwareAccessPacket>();
                failure = backend.ReportInvalidIoctlResponse(IOCTL_HAWK_HARDWARE_ACCESS, size, size, size);

                return false;
            }

            result = (ushort)(packet.Value & 0xFFFF);

            return true;
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteSmiCall(NativeHardwareBackend backend, byte command, ushort argument, ushort value, out DriverIoctlFailure? failure)
        {
            return TryWriteSmiCall(backend, (ushort)command, argument, value, DefaultSmiPort, out failure);
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteSmiCall(NativeHardwareBackend backend, ushort command, ushort argument, out DriverIoctlFailure? failure)
        {
            return TryWriteSmiCall(backend, command, argument, 0, DefaultSmiPort, out failure);
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteSmiCall(NativeHardwareBackend backend, ushort command, ushort argument, ushort value, out DriverIoctlFailure? failure)
        {
            return TryWriteSmiCall(backend, command, argument, value, DefaultSmiPort, out failure);
        }

        /// <summary>
        /// Attempts to write SMI call.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="command">The command sent to the target device.</param>
        /// <param name="argument">The argument passed to the command.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="smiPort">The SMI port used by the operation.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteSmiCall(NativeHardwareBackend backend, ushort command, ushort argument, ushort value, ushort smiPort, out DriverIoctlFailure? failure)
        {
            var packet = DriverHardwareAccessPacket.Create(DriverHardwareAccessSpace.SmiCall, DriverHardwareAccessOperation.Write, command, argument, sizeof(ushort), value, smiPort);

            return TryHardwareAccess(backend, ref packet, out failure);
        }

        #endregion
    }
}
