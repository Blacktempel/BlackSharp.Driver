// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Exposes read-only IPMI monitoring on an open native hardware device.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Public

        /// <summary>
        /// Executes an allowlisted identity, SDR or sensor-reading command.
        /// </summary>
        /// <param name="index">The native IPMI interface index.</param>
        /// <param name="netFn">The standard request network function.</param>
        /// <param name="lun">The BMC logical unit.</param>
        /// <param name="command">The monitoring command.</param>
        /// <param name="request">The command parameters.</param>
        /// <param name="completionCode">Receives the BMC completion code.</param>
        /// <param name="response">Receives the response payload.</param>
        /// <param name="failure">Receives an I/O control failure.</param>
        /// <returns>Whether a complete response was received; also inspect the completion code.</returns>
        public bool TryReadIPMI(
            uint index, byte netFn, byte lun, byte command, byte[] request,
            out byte completionCode, out byte[] response, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIPMI(Handle, index, netFn, lun, command, request,
                out completionCode, out response, out failure);
        }

        /// <summary>
        /// Reads one DDR5 SPD page through the Supermicro H13SRA-TF BMC.
        /// Supports Windows and Linux.
        /// </summary>
        /// <param name="index">The index of the primary, zero-indexed IPMI interface.</param>
        /// <param name="slot">The slot index for DIMMA1, DIMMC1, DIMME1 or DIMMG1 - in that order.</param>
        /// <param name="page">The DDR5 SPD page from zero through seven.</param>
        /// <param name="completionCode">Receives the BMC completion code.</param>
        /// <param name="data">Receives the 128 bytes of a complete page or an empty array.</param>
        /// <param name="failure">Receives the native failure.</param>
        /// <returns>Whether the driver returned a complete page or a BMC rejection.</returns>
        public bool TryReadH13SRASpdPage(
            uint index, byte slot, byte page, out byte completionCode, out byte[] data,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadH13SRASpdPage(Handle, index, slot, page,
                out completionCode, out data, out failure);
        }

        /// <summary>
        /// Reads one allowlisted SPD hub thermal register through the Supermicro H13SRA-TF BMC.
        /// Supports Windows and Linux.
        /// </summary>
        /// <param name="index">The index of the primary, zero-indexed IPMI interface.</param>
        /// <param name="slot">The slot index for DIMMA1, DIMMC1, DIMME1 or DIMMG1 - in that order.</param>
        /// <param name="register">The SPD hub register address.</param>
        /// <param name="completionCode">Receives the BMC completion code.</param>
        /// <param name="response">Receives a one-byte register value, a little-endian two-byte value or an empty array.</param>
        /// <param name="failure">Receives the native failure.</param>
        /// <returns>Whether the driver returned a complete response or a BMC rejection.</returns>
        public bool TryReadH13SRASpdThermalRegister(
            uint index, byte slot, byte register, out byte completionCode, out byte[] response,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadH13SRASpdThermalRegister(Handle, index, slot, register,
                out completionCode, out response, out failure);
        }

        #endregion
    }
}
