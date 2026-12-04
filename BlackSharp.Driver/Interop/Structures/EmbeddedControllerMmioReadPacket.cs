// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents embedded controller MMIO read packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct EmbeddedControllerMmioReadPacket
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
        /// Carries the kind value exchanged with the native API.
        /// </summary>
        public EmbeddedControllerMmioReadKind Kind;

        /// <summary>
        /// Carries the segment value exchanged with the native API.
        /// </summary>
        public ushort                         Segment;

        /// <summary>
        /// Carries the bus value exchanged with the native API.
        /// </summary>
        public byte                           Bus;

        /// <summary>
        /// Carries the device value exchanged with the native API.
        /// </summary>
        public byte                           Device;

        /// <summary>
        /// Carries the function value exchanged with the native API.
        /// </summary>
        public byte                           Function;

        /// <summary>
        /// Carries the width value exchanged with the native API.
        /// </summary>
        public byte                           Width;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public uint                           Reserved;

        /// <summary>
        /// Defines the byte offset used to locate register offset in the native payload.
        /// </summary>
        public uint  RegisterOffset;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public ulong Value;

        /// <summary>
        /// Carries the resolved base address value exchanged with the native API.
        /// </summary>
        public ulong ResolvedBaseAddress;

        /// <summary>
        /// Defines the expected size of resolved length.
        /// </summary>
        public uint  ResolvedLength;

        /// <summary>
        /// Carries the reserved 2 value exchanged with the native API.
        /// </summary>
        public uint  Reserved2;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the embedded controller MMIO read packet component.
        /// </summary>
        /// <param name="kind">The kind used by the operation.</param>
        /// <param name="registerOffset">The register offset used by the operation.</param>
        /// <param name="width">The width used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static EmbeddedControllerMmioReadPacket Create(
            EmbeddedControllerMmioReadKind kind,
            uint registerOffset,
            byte width)
        {
            var packet = new EmbeddedControllerMmioReadPacket
            {
                Size           = (uint)Marshal.SizeOf<EmbeddedControllerMmioReadPacket>(),
                Version        = InteropConstants.EMBEDDED_CONTROLLER_ACCESS_VERSION,
                Kind           = kind,
                RegisterOffset = registerOffset,
                Width          = width,
            };

            switch (kind)
            {
                case EmbeddedControllerMmioReadKind.IntelPciBar:
                case EmbeddedControllerMmioReadKind.IntelFirmwareBar:
                case EmbeddedControllerMmioReadKind.IntelCs1Gir1IndexedIo:
                {
                    packet.Device = 31;
                } break;
                case EmbeddedControllerMmioReadKind.AmdPciConfigRange:
                {
                    packet.Device   = 20;
                    packet.Function = 3;
                } break;
            }

            return packet;
        }

        #endregion
    }
}
