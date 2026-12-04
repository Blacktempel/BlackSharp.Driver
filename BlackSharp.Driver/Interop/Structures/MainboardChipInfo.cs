// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents mainboard chip info data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct MainboardChipInfo
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Carries the vendor value exchanged with the native API.
        /// </summary>
        public MainboardChipVendor     Vendor;

        /// <summary>
        /// Carries the access kind value exchanged with the native API.
        /// </summary>
        public MainboardChipAccessKind AccessKind;

        /// <summary>
        /// Carries the raw chip ID value exchanged with the native API.
        /// </summary>
        public uint               RawChipID;

        /// <summary>
        /// Carries the raw revision value exchanged with the native API.
        /// </summary>
        public uint               RawRevision;

        /// <summary>
        /// Carries the flags value exchanged with the native API.
        /// </summary>
        public MainboardChipFlags Flags;

        /// <summary>
        /// Carries the config index port value exchanged with the native API.
        /// </summary>
        public ushort ConfigIndexPort;

        /// <summary>
        /// Carries the config data port value exchanged with the native API.
        /// </summary>
        public ushort ConfigDataPort;

        /// <summary>
        /// Carries the runtime index port value exchanged with the native API.
        /// </summary>
        public ushort RuntimeIndexPort;

        /// <summary>
        /// Carries the runtime data port value exchanged with the native API.
        /// </summary>
        public ushort RuntimeDataPort;

        /// <summary>
        /// Carries the runtime bank port value exchanged with the native API.
        /// </summary>
        public ushort RuntimeBankPort;

        /// <summary>
        /// Carries the base address value exchanged with the native API.
        /// </summary>
        public ushort BaseAddress;

        /// <summary>
        /// Carries the logical device number value exchanged with the native API.
        /// </summary>
        public byte LogicalDeviceNumber;

        /// <summary>
        /// Carries the current logical device number value exchanged with the native API.
        /// </summary>
        public byte CurrentLogicalDeviceNumber;

        /// <summary>
        /// Identifies the hardware register used for bank select register.
        /// </summary>
        public byte BankSelectRegister;

        /// <summary>
        /// Identifies the hardware register used for runtime address register.
        /// </summary>
        public byte RuntimeAddressRegister;

        /// <summary>
        /// Carries the generation-bound chip handle assigned by the native driver.
        /// </summary>
        public uint ChipHandle;

        #endregion

        //public override string ToString()
        //{
        //    var sb = new StringBuilder();
        //
        //    sb.AppendLine($"{nameof(Size)}                      : {Size}");
        //    sb.AppendLine($"{nameof(Version)}                   : {Version}");
        //    sb.AppendLine($"{nameof(Vendor)}                    : {Vendor}");
        //    sb.AppendLine($"{nameof(AccessKind)}                : {AccessKind}");
        //    sb.AppendLine($"{nameof(RawChipID)}                 : {RawChipID:X8}");
        //    sb.AppendLine($"{nameof(RawRevision)}               : {RawRevision:X8}");
        //    sb.AppendLine($"{nameof(Flags)}                     : {Flags}");
        //    sb.AppendLine($"{nameof(ConfigIndexPort)}           : {ConfigIndexPort:X4}");
        //    sb.AppendLine($"{nameof(ConfigDataPort)}            : {ConfigDataPort:X4}");
        //    sb.AppendLine($"{nameof(RuntimeIndexPort)}          : {RuntimeIndexPort:X4}");
        //    sb.AppendLine($"{nameof(RuntimeDataPort)}           : {RuntimeDataPort:X4}");
        //    sb.AppendLine($"{nameof(RuntimeBankPort)}           : {RuntimeBankPort:X4}");
        //    sb.AppendLine($"{nameof(BaseAddress)}               : {BaseAddress:X4}");
        //    sb.AppendLine($"{nameof(LogicalDeviceNumber)}       : {LogicalDeviceNumber}");
        //    sb.AppendLine($"{nameof(CurrentLogicalDeviceNumber)}: {CurrentLogicalDeviceNumber}");
        //    sb.AppendLine($"{nameof(BankSelectRegister)}        : {BankSelectRegister:X2}");
        //    sb.AppendLine($"{nameof(RuntimeAddressRegister)}    : {RuntimeAddressRegister:X2}");
        //    sb.AppendLine($"{nameof(ChipHandle)}                : {ChipHandle:X8}");
        //
        //    return sb.ToString();
        //}
    }
}
