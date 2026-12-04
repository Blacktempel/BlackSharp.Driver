// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Represents CPU clock measurement packet data exchanged with the underlying platform.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct CPUClockMeasurementPacket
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
        /// Carries the kind value exchanged with the native API.
        /// </summary>
        public CPUClockMeasurementKind   Kind;

        /// <summary>
        /// Carries the reserved value exchanged with the native API.
        /// </summary>
        public ushort                    Reserved;

        /// <summary>
        /// Supplies the timed measurement duration in microseconds, or zero for successive Family 10h samples.
        /// </summary>
        public uint                      DurationMicroseconds;

        /// <summary>
        /// Carries the timestamp start value exchanged with the native API.
        /// </summary>
        public ulong                     TimestampStart;

        /// <summary>
        /// Carries the timestamp end value exchanged with the native API.
        /// </summary>
        public ulong                     TimestampEnd;

        /// <summary>
        /// Carries the counter start value exchanged with the native API.
        /// </summary>
        public ulong                     CounterStart;

        /// <summary>
        /// Carries the counter end value exchanged with the native API.
        /// </summary>
        public ulong                     CounterEnd;

        /// <summary>
        /// Carries the initial reference counter or the initial COFVID status for AMD legacy bus calibration.
        /// </summary>
        public ulong                     ReferenceStart;

        /// <summary>
        /// Carries the final reference counter or the final COFVID status for AMD legacy bus calibration.
        /// </summary>
        public ulong                     ReferenceEnd;

        /// <summary>
        /// Stores the measurement interval in nanoseconds, or zero while the Family 10h mode has no interval.
        /// </summary>
        public ulong                     ElapsedNanoseconds;

        #endregion

        #region Public

        /// <summary>
        /// Creates a clock measurement request for the specified logical processor.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="kind">The clock or counter to sample.</param>
        /// <param name="durationMicroseconds">The sample duration in microseconds, or zero for successive Family 10h samples.</param>
        /// <returns>The initialized request packet.</returns>
        public static CPUClockMeasurementPacket Create(CPULogicalProcessorTarget target, CPUClockMeasurementKind kind, uint durationMicroseconds)
        {
            return new CPUClockMeasurementPacket
            {
                Size                 = (uint)Marshal.SizeOf<CPUClockMeasurementPacket>(),
                Version              = InteropConstants.CPU_ACCESS_VERSION,
                Target               = target,
                Kind                 = kind,
                DurationMicroseconds = durationMicroseconds,
            };
        }

        #endregion
    }
}
