// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Describes a supported SMBus controller and the native discovery data required to locate it.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct SMBusDescriptor
    {
        #region Fields

        /// <summary>
        /// Identifies the controller implementation and therefore the access protocol used for it.
        /// </summary>
        public SMBusType Type;

        /// <summary>
        /// Contains the PCI vendor identifier of the controller.
        /// </summary>
        public ushort VendorID;

        /// <summary>
        /// Contains the PCI device identifier of the controller.
        /// </summary>
        public ushort DeviceID;

        /// <summary>
        /// Contains the offset or selector used by the native backend to obtain the SMBus base address.
        /// </summary>
        /// <remarks>
        /// PCI configuration-space controllers use a register offset, typically <c>0x20</c> for Intel I801 and
        /// <c>0x90</c> for classic PIIX4 controllers. Other backends can interpret the value as a controller-specific
        /// selector, such as an AMD PMIO register.
        /// </remarks>
        public byte PCIBaseOffset;

        /// <summary>
        /// Contains the fixed-size, null-terminated display name of the SMBus controller.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 32)]
        public byte[] Name;

        #endregion
    }
}
