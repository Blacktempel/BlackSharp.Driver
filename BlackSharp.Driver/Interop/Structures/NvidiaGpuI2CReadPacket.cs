// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents NVIDIA GPU I2C read packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct NvidiaGpuI2CReadPacket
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
        /// Carries the route value exchanged with the native API.
        /// </summary>
        public byte   Route;

        /// <summary>
        /// Carries the device address value exchanged with the native API.
        /// </summary>
        public byte   DeviceAddress;

        /// <summary>
        /// Identifies the hardware register used for register address.
        /// </summary>
        public byte   RegisterAddress;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public byte   Value;

        /// <summary>
        /// Carries the reserved 0 value exchanged with the native API.
        /// </summary>
        public byte   Reserved0;

        /// <summary>
        /// Carries the reserved 1 value exchanged with the native API.
        /// </summary>
        public byte   Reserved1;

        /// <summary>
        /// Carries the reserved 2 value exchanged with the native API.
        /// </summary>
        public byte   Reserved2;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the NVIDIA GPU I2C read packet component.
        /// </summary>
        /// <param name="segment">The segment used by the operation.</param>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <param name="route">The route used by the operation.</param>
        /// <param name="deviceAddress">The device address involved in the operation.</param>
        /// <param name="registerAddress">The register address used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static NvidiaGpuI2CReadPacket Create(
            ushort segment,
            byte bus,
            byte device,
            byte function,
            byte route,
            byte deviceAddress,
            byte registerAddress)
        {
            return new NvidiaGpuI2CReadPacket
            {
                Size            = (uint)Marshal.SizeOf<NvidiaGpuI2CReadPacket>(),
                Version         = InteropConstants.GPU_ACCESS_VERSION,
                Segment         = segment,
                Bus             = bus,
                Device          = device,
                Function        = function,
                Route           = route,
                DeviceAddress   = deviceAddress,
                RegisterAddress = registerAddress,
            };
        }

        #endregion
    }
}
