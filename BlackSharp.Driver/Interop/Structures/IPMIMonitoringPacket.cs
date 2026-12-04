// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Exchanges a read-only IPMI request and response with the native backends.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    internal struct IPMIMonitoringPacket
    {
        #region Fields

        /// <summary>
        /// Carries the complete packet size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Carries the ABI version.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Selects the native IPMI interface.
        /// </summary>
        public uint Index;

        /// <summary>
        /// Carries the request parameter count.
        /// </summary>
        public uint RequestLength;

        /// <summary>
        /// Receives the response payload count.
        /// </summary>
        public uint ResponseLength;

        /// <summary>
        /// Selects the request network function.
        /// </summary>
        public byte NetFn;

        /// <summary>
        /// Selects the BMC logical unit.
        /// </summary>
        public byte Lun;

        /// <summary>
        /// Selects the read-only command.
        /// </summary>
        public byte Command;

        /// <summary>
        /// Receives the BMC completion code.
        /// </summary>
        public byte CompletionCode;

        /// <summary>
        /// Carries command parameters.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = IPMIConstants.MaximumRequestLength)]
        public byte[] Request;

        /// <summary>
        /// Receives response data.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = IPMIConstants.MaximumResponseLength)]
        public byte[] Response;

        #endregion
    }
}
