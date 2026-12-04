// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents an SMBus transfer request exchanged with the native driver.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct SMBusTransferPacket
    {
        #region Constructor

        /// <summary>
        /// Initializes a new <see cref="SMBusTransferPacket"/> with a transfer buffer of the native ABI size.
        /// </summary>
        public SMBusTransferPacket()
        {
            Data = new byte[InteropConstants.SMBUS_TRANSFER_MAX_LENGTH];
        }

        #endregion

        #region Fields

        /// <summary>
        /// Contains the controller index returned in <see cref="SMBusIdentificationResult.DriverIndex"/>.
        /// </summary>
        public uint                    Index;

        /// <summary>
        /// Contains the slave address of the target SMBus device.
        /// </summary>
        public ushort                  Address;

        /// <summary>
        /// Contains the command or register address to access on the target device.
        /// </summary>
        public ushort                  Command;

        /// <summary>
        /// Selects the controller-specific transfer variant.
        /// </summary>
        public SMBusTransferAccessKind AccessKind;

        /// <summary>
        /// Specifies optional transformations applied to the transfer data.
        /// </summary>
        public SMBusTransferFlags      Flags;

        /// <summary>
        /// Contains the number of bytes to transfer.
        /// </summary>
        public ushort                  Length;

        /// <summary>
        /// Contains data supplied to a write request or populated by the driver for a read request.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = InteropConstants.SMBUS_TRANSFER_MAX_LENGTH)]
        public byte[]                  Data;

        #endregion

        #region Public

        /// <summary>
        /// Creates an initialized SMBus transfer packet.
        /// </summary>
        /// <returns>The value produced by create.</returns>
        public static SMBusTransferPacket Create()
        {
            return new SMBusTransferPacket();
        }

        #endregion
    }
}
