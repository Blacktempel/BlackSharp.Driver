// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents mainboard chip register access packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct MainboardChipRegisterAccessPacket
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
        /// Contains the generation-bound chip handle returned by the native driver.
        /// </summary>
        public uint ChipIndex;

        /// <summary>
        /// Carries the space value exchanged with the native API.
        /// </summary>
        public MainboardChipRegisterSpace       Space;

        /// <summary>
        /// Carries the operation value exchanged with the native API.
        /// </summary>
        public MainboardChipRegisterOperation   Operation;

        /// <summary>
        /// Carries the flags value exchanged with the native API.
        /// </summary>
        public MainboardChipRegisterAccessFlags Flags;

        /// <summary>
        /// Carries the bank value exchanged with the native API.
        /// </summary>
        public byte   Bank;

        /// <summary>
        /// Carries the register index value exchanged with the native API.
        /// </summary>
        public byte   RegisterIndex;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public ushort Reserved;

        /// <summary>
        /// Contains the register value transferred by the operation.
        /// </summary>
        /// <remarks>
        /// Super I/O accesses use the low byte. The field remains 32-bit so the native packet can support wider
        /// register spaces.
        /// </remarks>
        public uint Value;

        #endregion

        #region Public

        /// <summary>
        /// Processes create for the mainboard chip register access packet component.
        /// </summary>
        /// <param name="chipIndex">The chip index used by the operation.</param>
        /// <param name="space">The space used by the operation.</param>
        /// <param name="operation">The operation used by the operation.</param>
        /// <param name="registerIndex">The register index used by the operation.</param>
        /// <param name="bank">The bank used by the operation.</param>
        /// <param name="flags">The flags used by the operation.</param>
        /// <param name="value">The value to use for create.</param>
        /// <returns>The value produced by create.</returns>
        public static MainboardChipRegisterAccessPacket Create(
            uint chipIndex,
            MainboardChipRegisterSpace space,
            MainboardChipRegisterOperation operation,
            byte registerIndex,
            byte bank = 0,
            MainboardChipRegisterAccessFlags flags = MainboardChipRegisterAccessFlags.None,
            byte value = 0)
        {
            return new MainboardChipRegisterAccessPacket
            {
                Size          = (uint)Marshal.SizeOf<MainboardChipRegisterAccessPacket>(),
                Version       = InteropConstants.MAINBOARD_CHIP_REGISTER_ACCESS_VERSION,
                ChipIndex     = chipIndex,
                Space         = space,
                Operation     = operation,
                Flags         = flags,
                Bank          = bank,
                RegisterIndex = registerIndex,
                Value         = value,
            };
        }

        #endregion
    }
}
