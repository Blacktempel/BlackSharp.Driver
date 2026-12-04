// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU AMD PMT read packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUAmdPmtReadPacket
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
        /// Carries the bus value exchanged with the native API.
        /// </summary>
        public byte Bus;

        /// <summary>
        /// Carries the device value exchanged with the native API.
        /// </summary>
        public byte Device;

        /// <summary>
        /// Carries the function value exchanged with the native API.
        /// </summary>
        public byte Function;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public byte Reserved;

        /// <summary>
        /// Identifies the hardware register used for message register.
        /// </summary>
        public uint MessageRegister;

        /// <summary>
        /// Identifies the hardware register used for response register.
        /// </summary>
        public uint ResponseRegister;

        /// <summary>
        /// Stores the known argument registers entries used by this component.
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 6)]
        public uint[] ArgumentRegisters;

        /// <summary>
        /// Carries the enable message value exchanged with the native API.
        /// </summary>
        public uint   EnableMessage;

        /// <summary>
        /// Carries the version message value exchanged with the native API.
        /// </summary>
        public uint   VersionMessage;

        /// <summary>
        /// Carries the transfer message value exchanged with the native API.
        /// </summary>
        public uint   TransferMessage;

        /// <summary>
        /// Carries the transfer argument value exchanged with the native API.
        /// </summary>
        public uint   TransferArgument;

        /// <summary>
        /// Carries the set message value exchanged with the native API.
        /// </summary>
        public uint   SetMessage;

        /// <summary>
        /// Carries the set argument value exchanged with the native API.
        /// </summary>
        public uint   SetArgument;

        /// <summary>
        /// Carries the address message value exchanged with the native API.
        /// </summary>
        public uint   AddressMessage;

        /// <summary>
        /// Carries the address argument value exchanged with the native API.
        /// </summary>
        public uint   AddressArgument;

        /// <summary>
        /// Defines the expected size of table length.
        /// </summary>
        public uint   TableLength;

        /// <summary>
        /// Defines the expected size of retry count.
        /// </summary>
        public uint   RetryCount;

        /// <summary>
        /// Carries the table version value exchanged with the native API.
        /// </summary>
        public uint   TableVersion;

        /// <summary>
        /// Carries the physical address value exchanged with the native API.
        /// </summary>
        public ulong  PhysicalAddress;

        /// <summary>
        /// Carries the response value exchanged with the native API.
        /// </summary>
        public uint   Response;

        /// <summary>
        /// Carries the bytes returned value exchanged with the native API.
        /// </summary>
        public uint   BytesReturned;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the CPU AMD PMT read packet component.
        /// </summary>
        /// <param name="bus">The bus used by the operation.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The function used by the operation.</param>
        /// <param name="messageRegister">The message register used by the operation.</param>
        /// <param name="responseRegister">The response register used by the operation.</param>
        /// <param name="argumentRegisters">The argument registers used by the operation.</param>
        /// <param name="enableMessage">The enable message used by the operation.</param>
        /// <param name="versionMessage">The version message used by the operation.</param>
        /// <param name="transferMessage">The transfer message used by the operation.</param>
        /// <param name="transferArgument">The transfer argument used by the operation.</param>
        /// <param name="setMessage">The set message used by the operation.</param>
        /// <param name="setArgument">The set argument used by the operation.</param>
        /// <param name="addressMessage">The address message used by the operation.</param>
        /// <param name="addressArgument">The address argument used by the operation.</param>
        /// <returns>The value produced by create.</returns>
        public static CPUAmdPmtReadPacket Create(
            byte bus,
            byte device,
            byte function,
            uint messageRegister,
            uint responseRegister,
            uint[] argumentRegisters,
            uint enableMessage,
            uint versionMessage,
            uint transferMessage,
            uint transferArgument,
            uint setMessage,
            uint setArgument,
            uint addressMessage,
            uint addressArgument)
        {
            var registers = new uint[6];

            if (argumentRegisters != null)
            {
                Array.Copy(argumentRegisters, registers, Math.Min(argumentRegisters.Length, registers.Length));
            }

            return new CPUAmdPmtReadPacket
            {
                Size              = (uint)Marshal.SizeOf<CPUAmdPmtReadPacket>(),
                Version           = InteropConstants.CPU_ACCESS_VERSION,
                Bus               = bus,
                Device            = device,
                Function          = function,
                MessageRegister   = messageRegister,
                ResponseRegister  = responseRegister,
                ArgumentRegisters = registers,
                EnableMessage     = enableMessage,
                VersionMessage    = versionMessage,
                TransferMessage   = transferMessage,
                TransferArgument  = transferArgument,
                SetMessage        = setMessage,
                SetArgument       = setArgument,
                AddressMessage    = addressMessage,
                AddressArgument   = addressArgument,
            };
        }

        #endregion
    }
}
