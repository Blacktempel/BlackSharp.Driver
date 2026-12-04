// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents AMD GPU memory temperature packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct AmdGpuMemoryTemperaturePacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of temperature count.
        /// </summary>
        public const int TemperatureCount = 24;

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
        /// Carries the reserved 0 value exchanged with the native API.
        /// </summary>
        public byte   Reserved0;

        /// <summary>
        /// Carries the reserved 1 value exchanged with the native API.
        /// </summary>
        public ushort Reserved1;

        /// <summary>
        /// Carries the table version value exchanged with the native API.
        /// </summary>
        public uint   TableVersion;

        /// <summary>
        /// Carries the family value exchanged with the native API.
        /// </summary>
        public uint   Family;

        /// <summary>
        /// Defines the expected size of sensor count.
        /// </summary>
        public uint   SensorCount;

        /// <summary>
        /// Stores the known temperature raw values entries used by this component.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = TemperatureCount, ArraySubType = UnmanagedType.U4)]
        public uint[] TemperatureRawValues;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the AMD GPU memory temperature packet component.
        /// </summary>
        /// <param name="segment">The segment used by the operation.</param>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static AmdGpuMemoryTemperaturePacket Create(ushort segment, byte bus, byte device, byte function)
        {
            return new AmdGpuMemoryTemperaturePacket
            {
                Size                 = (uint)Marshal.SizeOf<AmdGpuMemoryTemperaturePacket>(),
                Version              = InteropConstants.GPU_ACCESS_VERSION,
                Segment              = segment,
                Bus                  = bus,
                Device               = device,
                Function             = function,
                TemperatureRawValues = new uint[TemperatureCount],
            };
        }

        #endregion
    }
}
