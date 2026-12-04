// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents the identity and access state of an SMBus controller discovered by the native driver.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct SMBusIdentificationResult
    {
        #region Fields

        /// <summary>
        /// Describes the controller type and its PCI identity.
        /// </summary>
        public SMBusDescriptor Descriptor;

        /// <summary>
        /// Contains the encoded PCI address of the SMBus controller.
        /// </summary>
        public uint PCIAddress;

        /// <summary>
        /// Contains the raw PCI Command register value read from the SMBus controller.
        /// </summary>
        public ushort PCICommand;

        /// <summary>
        /// Indicates whether the SMBus host interface is enabled and accessible.
        /// </summary>
        /// <remarks>
        /// Classic PCI controllers use the PCI Command I/O Space flag, while AMD FCH controllers use their
        /// power-management decode-enable field.
        /// </remarks>
        [MarshalAs(UnmanagedType.I1)]
        public bool IsIOEnabled;

        /// <summary>
        /// Indicates whether the controller blocks regular writes to SPD device addresses.
        /// </summary>
        [MarshalAs(UnmanagedType.I1)]
        public bool HasSPDWriteProtection;

        /// <summary>
        /// Contains the unmasked base or decode value returned by the controller-specific discovery path.
        /// </summary>
        public ushort RawSMBusBaseAddress;

        /// <summary>
        /// Contains the SMBus controller base address after controller-specific flag bits have been removed.
        /// </summary>
        public ushort SMBusBaseAddress;

        /// <summary>
        /// Contains the driver-assigned controller index used by subsequent IOCTL requests.
        /// </summary>
        public uint DriverIndex;

        #endregion
    }
}
