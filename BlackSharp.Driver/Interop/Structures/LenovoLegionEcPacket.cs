// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Carries a Legion request with raw fan, temperature and target register values.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct LenovoLegionEcPacket
    {
        #region Fields

        /// <summary>
        /// Stores the complete packet length in bytes.
        /// </summary>
        public uint                    Size;

        /// <summary>
        /// Identifies the raw-register Legion packet ABI version.
        /// </summary>
        public uint                    Version;

        /// <summary>
        /// Selects the native controller operation.
        /// </summary>
        public LenovoLegionEcOperation Operation;

        /// <summary>
        /// Selects CPU fan zero or GPU fan one.
        /// </summary>
        public uint                    FanIndex;

        /// <summary>
        /// Supplies the raw byte target for a set operation.
        /// </summary>
        public uint                    TargetRaw;

        /// <summary>
        /// Reports modified fan tables in bits zero and one.
        /// </summary>
        public uint                    ManualMask;

        /// <summary>
        /// Reports the unconverted sixteen-bit CPU fan register value.
        /// </summary>
        public uint                    Fan1Raw;

        /// <summary>
        /// Reports the unconverted sixteen-bit GPU fan register value.
        /// </summary>
        public uint                    Fan2Raw;

        /// <summary>
        /// Reports the unconverted CPU temperature register byte.
        /// </summary>
        public byte                    CpuTemperature;

        /// <summary>
        /// Reports the unconverted GPU temperature register byte.
        /// </summary>
        public byte                    GpuTemperature;

        /// <summary>
        /// Reports the unconverted EC board temperature register byte.
        /// </summary>
        public byte                    SensorTemperature;

        /// <summary>
        /// Reports the raw CPU fan target while bit zero is set in <see cref="ManualMask"/>.
        /// </summary>
        public byte                    Fan1TargetRaw;

        /// <summary>
        /// Reports the raw GPU fan target while bit one is set in <see cref="ManualMask"/>.
        /// </summary>
        public byte                    Fan2TargetRaw;

        /// <summary>
        /// Reports the CPU fan table's final raw target point.
        /// </summary>
        public byte                    Fan1MaximumRaw;

        /// <summary>
        /// Reports the GPU fan table's final raw target point.
        /// </summary>
        public byte                    Fan2MaximumRaw;

        /// <summary>
        /// Supplies the expected final table point for a set operation; other operations require zero.
        /// </summary>
        public byte                    ExpectedMaximumRaw;

        #endregion

        #region Public

        /// <summary>
        /// Creates a controller request with its native size and ABI version.
        /// </summary>
        /// <param name="operation">The controller query, target write or restoration operation.</param>
        /// <param name="fanIndex">CPU fan zero or GPU fan one.</param>
        /// <param name="targetRaw">The raw byte target for a set operation; otherwise zero.</param>
        /// <param name="expectedMaximumRaw">The expected final table point for a set operation; otherwise zero.</param>
        /// <returns>The initialized request packet.</returns>
        public static LenovoLegionEcPacket Create(
            LenovoLegionEcOperation operation,
            byte fanIndex = 0,
            byte targetRaw = 0,
            byte expectedMaximumRaw = 0)
        {
            return new LenovoLegionEcPacket
            {
                Size               = (uint)Marshal.SizeOf<LenovoLegionEcPacket>(),
                Version            = InteropConstants.LENOVO_LEGION_EC_ACCESS_VERSION,
                Operation          = operation,
                FanIndex           = fanIndex,
                TargetRaw          = targetRaw,
                ExpectedMaximumRaw = expectedMaximumRaw,
            };
        }

        #endregion
    }
}
