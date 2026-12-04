// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU Intel sideband packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUIntelSidebandPacket
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of size.
        /// </summary>
        public uint                      Size;

        /// <summary>
        /// Carries the version value exchanged with the native API.
        /// </summary>
        public uint                      Version;

        /// <summary>
        /// Carries the target value exchanged with the native API.
        /// </summary>
        public CPULogicalProcessorTarget Target;

        /// <summary>
        /// Carries the segment value exchanged with the native API.
        /// </summary>
        public ushort                    Segment;

        /// <summary>
        /// Carries the bus value exchanged with the native API.
        /// </summary>
        public byte                      Bus;

        /// <summary>
        /// Carries the device value exchanged with the native API.
        /// </summary>
        public byte                      Device;

        /// <summary>
        /// Carries the function value exchanged with the native API.
        /// </summary>
        public byte                      Function;

        /// <summary>
        /// Carries the port value exchanged with the native API.
        /// </summary>
        public byte                      Port;

        /// <summary>
        /// Identifies the hardware register used for register.
        /// </summary>
        public ushort                    Register;

        /// <summary>
        /// Defines the expected size of length.
        /// </summary>
        public byte                      Length;

        /// <summary>
        /// Carries the operation value exchanged with the native API.
        /// </summary>
        public CPURegisterOperation      Operation;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public ushort                    Reserved;

        /// <summary>
        /// Carries the value value exchanged with the native API.
        /// </summary>
        public uint                      Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU Intel sideband packet component.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="segment">The segment used by the operation.</param>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <param name="port">The port used by the operation.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <param name="operation">The operation used by the operation.</param>
        /// <param name="value">The value to use for create.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUIntelSidebandPacket Create(CPULogicalProcessorTarget target, ushort segment, byte bus, byte device, byte function, byte port, ushort register, byte length, CPURegisterOperation operation, uint value = 0)
        {
            return new CPUIntelSidebandPacket
            {
                Size      = (uint)Marshal.SizeOf<CPUIntelSidebandPacket>(),
                Version   = InteropConstants.CPU_ACCESS_VERSION,
                Target    = target,
                Segment   = segment,
                Bus       = bus,
                Device    = device,
                Function  = function,
                Port      = port,
                Register  = register,
                Length    = length,
                Operation = operation,
                Value     = value,
            };
        }

        #endregion
    }
}
