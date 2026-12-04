// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Structures
{
    /// <summary>
    /// Carries a Cedar GPU telemetry request and its available readings.
    /// </summary>
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public struct AmdCedarGpuTelemetryPacket
    {
        #region Fields

        /// <summary>
        /// Specifies the caller's packet capacity in bytes.
        /// </summary>
        public uint Size;

        /// <summary>
        /// Identifies the packet contract version.
        /// </summary>
        public uint Version;

        /// <summary>
        /// Identifies the PCI segment.
        /// </summary>
        public ushort Segment;

        /// <summary>
        /// Identifies the PCI bus.
        /// </summary>
        public byte Bus;

        /// <summary>
        /// Identifies the PCI device on the bus.
        /// </summary>
        public byte Device;

        /// <summary>
        /// Identifies the PCI function on the device.
        /// </summary>
        public byte Function;

        /// <summary>
        /// Reserves one byte and remains zero in a request.
        /// </summary>
        public byte Reserved0;

        /// <summary>
        /// Reserves two bytes and remains zero in a request.
        /// </summary>
        public ushort Reserved1;

        /// <summary>
        /// Identifies the measurements present in the response.
        /// </summary>
        internal AmdCedarGpuTelemetryFields Fields;

        /// <summary>
        /// Contains the signed display-I/O temperature in half-degrees Celsius.
        /// </summary>
        internal int DispIOHalfDegreesCelsius;

        /// <summary>
        /// Contains the signed thermal-diode temperature in degrees Celsius.
        /// </summary>
        internal int ThermalDiodeDegreesCelsius;

        /// <summary>
        /// Contains the engine frequency in kilohertz.
        /// </summary>
        internal uint EngineClockKilohertz;

        /// <summary>
        /// Contains the memory frequency in kilohertz.
        /// </summary>
        internal uint MemoryClockKilohertz;

        /// <summary>
        /// Contains the fan PWM duty cycle in hundredths of a percentage point.
        /// </summary>
        internal uint FanPWMBasisPoints;

        #endregion

        #region Properties

        /// <summary>
        /// Gets the display-I/O temperature in degrees Celsius, or <see langword="null"/> when unavailable.
        /// </summary>
        public double? DispIOTemperatureCelsius =>
            (Fields & AmdCedarGpuTelemetryFields.DispIOTemperature) != 0 ? DispIOHalfDegreesCelsius / 2.0 : null;

        /// <summary>
        /// Gets the thermal-diode temperature in degrees Celsius, or <see langword="null"/> when unavailable.
        /// </summary>
        public double? ThermalDiodeTemperatureCelsius =>
            (Fields & AmdCedarGpuTelemetryFields.ThermalDiodeTemperature) != 0 ? ThermalDiodeDegreesCelsius : null;

        /// <summary>
        /// Gets the engine clock in megahertz, or <see langword="null"/> when unavailable.
        /// </summary>
        public double? EngineClockMegahertz =>
            (Fields & AmdCedarGpuTelemetryFields.EngineClock) != 0 ? EngineClockKilohertz / 1000.0 : null;

        /// <summary>
        /// Gets the memory clock in megahertz, or <see langword="null"/> when unavailable.
        /// </summary>
        public double? MemoryClockMegahertz =>
            (Fields & AmdCedarGpuTelemetryFields.MemoryClock) != 0 ? MemoryClockKilohertz / 1000.0 : null;

        /// <summary>
        /// Gets the commanded fan PWM duty percentage, or <see langword="null"/> when unavailable.
        /// </summary>
        public double? FanPWMPercent =>
            (Fields & AmdCedarGpuTelemetryFields.FanPWM) != 0 ? FanPWMBasisPoints / 100.0 : null;

        #endregion

        #region Internal

        /// <summary>
        /// Creates a telemetry request for the specified PCI function.
        /// </summary>
        /// <param name="segment">The PCI segment number.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The PCI device number.</param>
        /// <param name="function">The PCI function number.</param>
        /// <returns>A packet with the PCI address, size, and version initialized.</returns>
        internal static AmdCedarGpuTelemetryPacket Create(ushort segment, byte bus, byte device, byte function)
        {
            return new AmdCedarGpuTelemetryPacket
            {
                Size     = (uint)Marshal.SizeOf<AmdCedarGpuTelemetryPacket>(),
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
