// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;
using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32 = BlackSharp.Core.Interop.Windows.Native.Kernel32;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides read-only IPMI monitoring through native KCS and Linux IPMI transports.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Identifies the native read-only IPMI operation.
        /// </summary>
        private static readonly uint IOCTL_IPMI_READ = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x04,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the H13SRA-TF SPD page read.
        /// </summary>
        private static readonly uint IOCTL_IPMI_H13SRA_SPD_READ = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x06,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the H13SRA-TF SPD hub thermal register read.
        /// </summary>
        private static readonly uint IOCTL_IPMI_H13SRA_SPD_THERMAL_READ = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE + 0x07,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Defines the number of bytes in one DDR5 SPD page.
        /// </summary>
        private const int H13SRASpdPageLength = 128;

        #endregion

        #region Public

        /// <summary>
        /// Executes an allowlisted IPMI monitoring command through KCS on Windows or the IPMI device on Linux.
        /// </summary>
        /// <param name="backend">The open native backend.</param>
        /// <param name="index">The IPMI interface index from zero through fifteen.</param>
        /// <param name="netFn">The standard request network function.</param>
        /// <param name="lun">The BMC logical unit from zero through three.</param>
        /// <param name="command">The identity, SDR or sensor-reading command.</param>
        /// <param name="request">The command parameters, or an empty array.</param>
        /// <param name="completionCode">Receives the BMC completion code; zero indicates command success.</param>
        /// <param name="response">Receives the BMC response payload.</param>
        /// <param name="failure">Receives an I/O control failure independently of BMC completion errors.</param>
        /// <returns>Whether the transport returned a complete response, including a possible BMC error response.</returns>
        /// <remarks>
        /// Windows discovers KCS registers from SMBIOS Type 38 and respects IPMIDRV ownership.
        /// The command allowlist covers device identity, SDR inventory and sensor readings.
        /// </remarks>
        public static bool TryReadIPMI(
            NativeHardwareBackend backend, uint index, byte netFn, byte lun, byte command, byte[] request,
            out byte completionCode, out byte[] response, out DriverIoctlFailure? failure)
        {
            return TryReadIPMIPacket(backend, IOCTL_IPMI_READ, index, netFn, lun, command, request, null,
                out completionCode, out response, out failure);
        }

        /// <summary>
        /// Reads one DDR5 SPD page through the Supermicro H13SRA-TF BMC.
        /// Supports Windows and Linux.
        /// </summary>
        /// <param name="backend">The open native backend.</param>
        /// <param name="index">The index of the primary, zero-indexed IPMI interface.</param>
        /// <param name="slot">The slot index for DIMMA1, DIMMC1, DIMME1 or DIMMG1 - in that order.</param>
        /// <param name="page">The DDR5 SPD page from zero through seven.</param>
        /// <param name="completionCode">Receives the BMC completion code.</param>
        /// <param name="data">Receives the 128 bytes of a complete page or an empty array.</param>
        /// <param name="failure">Receives an I/O control failure independently of BMC completion errors.</param>
        /// <returns>Whether the driver returned a complete page or a BMC rejection.</returns>
        public static bool TryReadH13SRASpdPage(
            NativeHardwareBackend backend, uint index, byte slot, byte page,
            out byte completionCode, out byte[] data, out DriverIoctlFailure? failure)
        {
            if ((!PlatformOperatingSystem.IsWindows() && !PlatformOperatingSystem.IsLinux())
             || index != 0 || slot >= 4 || page >= 8)
            {
                completionCode = byte.MaxValue;
                data           = Array.Empty<byte>();
                failure        = null;
                return false;
            }

            return TryReadIPMIPacket(backend, IOCTL_IPMI_H13SRA_SPD_READ, index, 0, 0, 0,
                new byte[] { slot, page }, H13SRASpdPageLength, out completionCode, out data, out failure);
        }

        /// <summary>
        /// Reads one allowlisted SPD hub thermal register through the Supermicro H13SRA-TF BMC.
        /// Supports Windows and Linux.
        /// </summary>
        /// <param name="backend">The open native backend.</param>
        /// <param name="index">The index of the primary, zero-indexed IPMI interface.</param>
        /// <param name="slot">The slot index for DIMMA1, DIMMC1, DIMME1 or DIMMG1 - in that order.</param>
        /// <param name="register">The SPD hub register address.</param>
        /// <param name="completionCode">Receives the BMC completion code.</param>
        /// <param name="response">Receives a one-byte register value, a little-endian two-byte value or an empty array.</param>
        /// <param name="failure">Receives an I/O control failure independently of BMC completion errors.</param>
        /// <returns>Whether the driver returned a complete response or a BMC rejection.</returns>
        public static bool TryReadH13SRASpdThermalRegister(
            NativeHardwareBackend backend, uint index, byte slot, byte register,
            out byte completionCode, out byte[] response, out DriverIoctlFailure? failure)
        {
            var responseLength = register switch
            {
                0x05 or 0x1A or 0x33                 => 1,
                0x1C or 0x1E or 0x20 or 0x22 or 0x31 => 2,
                _                                    => 0,
            };

            if ((!PlatformOperatingSystem.IsWindows() && !PlatformOperatingSystem.IsLinux())
             || index != 0 || slot >= 4 || responseLength == 0)
            {
                completionCode = byte.MaxValue;
                response       = Array.Empty<byte>();
                failure        = null;
                return false;
            }

            return TryReadIPMIPacket(backend, IOCTL_IPMI_H13SRA_SPD_THERMAL_READ, index, 0, 0, 0,
                new byte[] { slot, register }, responseLength, out completionCode, out response, out failure);
        }

        #endregion

        #region Private

        /// <summary>
        /// Executes a buffered IPMI operation and validates its returned packet.
        /// </summary>
        /// <param name="backend">The open native backend.</param>
        /// <param name="ioctl">The operation to dispatch.</param>
        /// <param name="index">The IPMI interface index.</param>
        /// <param name="netFn">The network function used by a monitoring command.</param>
        /// <param name="lun">The BMC logical unit.</param>
        /// <param name="command">The monitoring command.</param>
        /// <param name="request">The parameters for the operation.</param>
        /// <param name="expectedLength">The required success payload length for a fixed-size operation, or null.</param>
        /// <param name="completionCode">Receives the BMC completion code.</param>
        /// <param name="response">Receives the response payload.</param>
        /// <param name="failure">Receives the native failure.</param>
        /// <returns>Whether the native operation returned a valid packet.</returns>
        private static bool TryReadIPMIPacket(
            NativeHardwareBackend backend, uint ioctl, uint index, byte netFn, byte lun, byte command,
            byte[] request, int? expectedLength, out byte completionCode, out byte[] response,
            out DriverIoctlFailure? failure)
        {
            completionCode = byte.MaxValue;
            response       = Array.Empty<byte>();
            failure        = null;

            if (backend == null || index >= 16 || lun > 3 || request == null
             || request.Length > IPMIConstants.MaximumRequestLength)
            {
                return false;
            }

            // Fixed-size arrays preserve the shared native packet layout, even for an empty command payload.
            var packet = new IPMIMonitoringPacket
            {
                Size          = (uint)Marshal.SizeOf<IPMIMonitoringPacket>(),
                Version       = IPMIConstants.PacketVersion,
                Index         = index,
                NetFn         = netFn,
                Lun           = lun,
                Command       = command,
                RequestLength = (uint)request.Length,
                Request       = new byte[IPMIConstants.MaximumRequestLength],
                Response      = new byte[IPMIConstants.MaximumResponseLength],
            };

            Buffer.BlockCopy(request, 0, packet.Request, 0, request.Length);
            var size = packet.Size;

            if (!backend.TryControlObserved(ioctl, ref packet, size, ref packet, size,
                out var returned, out _, out failure))
            {
                return false;
            }

            // Validate both the returned ABI and request identity before trusting the native payload length.
            if (returned != size
             || packet.Size != size
             || packet.Version != IPMIConstants.PacketVersion
             || packet.Index != index
             || packet.NetFn != netFn
             || packet.Lun != lun
             || packet.Command != command
             || packet.Response == null
             || packet.Response.Length != IPMIConstants.MaximumResponseLength
             || packet.ResponseLength > IPMIConstants.MaximumResponseLength
             || (expectedLength.HasValue
              && (packet.RequestLength != request.Length
               || packet.Request == null
               || packet.Request.Length < 2
               || packet.Request[0] != request[0]
               || packet.Request[1] != request[1]
               || packet.ResponseLength != (packet.CompletionCode == 0 ? expectedLength.Value : 0))))
            {
                failure = backend.ReportInvalidIoctlResponse(ioctl, size, size, returned);
                return false;
            }

            // A BMC rejection is a received response, not a failed IOCTL; callers inspect the completion code.
            completionCode = packet.CompletionCode;

            response = new byte[packet.ResponseLength];
            Buffer.BlockCopy(packet.Response, 0, response, 0, response.Length);

            DriverLog.Trace($"IPMI response: Interface={index}, NetFn=0x{netFn:X2}, LUN={lun}, Command=0x{command:X2}, Completion=0x{completionCode:X2}, Length={response.Length}.");
            return true;
        }

        #endregion
    }
}
