// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents NVIDIA GPU thermal register packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct NvidiaGpuThermalRegisterPacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint   Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint   Version;

        /// <summary>
        /// Carries the segment value exchanged with the native API.
        /// </summary>
        public ushort Segment;

        /// <summary>
        /// Carries the bus value exchanged with the native API.
        /// </summary>
        public byte   Bus;

        /// <summary>
        /// Carries the device value exchanged with the native API.
        /// </summary>
        public byte   Device;

        /// <summary>
        /// Carries the function value exchanged with the native API.
        /// </summary>
        public byte   Function;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public byte   Reserved;

        /// <summary>
        /// Carries the hot spot raw 0 value exchanged with the native API.
        /// </summary>
        public uint   HotSpotRaw0;

        /// <summary>
        /// Carries the hot spot raw 1 value exchanged with the native API.
        /// </summary>
        public uint   HotSpotRaw1;

        /// <summary>
        /// Carries the hot spot raw 2 value exchanged with the native API.
        /// </summary>
        public uint   HotSpotRaw2;

        /// <summary>
        /// Carries the hot spot raw 3 value exchanged with the native API.
        /// </summary>
        public uint   HotSpotRaw3;

        /// <summary>
        /// Carries the hot spot raw 4 value exchanged with the native API.
        /// </summary>
        public uint   HotSpotRaw4;

        /// <summary>
        /// Carries the hot spot raw 5 value exchanged with the native API.
        /// </summary>
        public uint   HotSpotRaw5;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the NVIDIA GPU thermal register packet component.
        /// </summary>
        /// <param name="segment">The segment used by the operation.</param>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static NvidiaGpuThermalRegisterPacket Create(ushort segment, byte bus, byte device, byte function)
        {
            return new NvidiaGpuThermalRegisterPacket
            {
                Size     = (uint)Marshal.SizeOf<NvidiaGpuThermalRegisterPacket>(),
                Version  = InteropConstants.GPU_ACCESS_VERSION,
                Segment  = segment,
                Bus      = bus,
                Device   = device,
                Function = function,
            };
        }

        #endregion
    }
}
