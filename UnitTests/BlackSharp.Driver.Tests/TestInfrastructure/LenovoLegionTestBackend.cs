// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Structures;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests.TestInfrastructure
{
    /// <summary>
    /// Captures Legion requests and supplies raw register values or transport failures.
    /// </summary>
    internal sealed class LenovoLegionTestBackend : SimulatedHardwareBackend
    {
        #region Properties

        /// <inheritdoc/>
        public override bool IsAvailable => true;

        /// <inheritdoc/>
        public override string ExtractedFilePath => string.Empty;

        /// <summary>
        /// Gets or sets a complete replacement response, or null for the generated telemetry.
        /// </summary>
        public LenovoLegionEcPacket? Response { get; set; }

        /// <summary>
        /// Gets or sets the number of response bytes reported by the simulated transport.
        /// </summary>
        public uint ReturnedLength { get; set; } = 40;

        /// <summary>
        /// Gets or sets the native error returned by the simulated transport.
        /// </summary>
        public int Error { get; set; }

        /// <summary>
        /// Gets the most recent request before its telemetry fields were populated.
        /// </summary>
        public LenovoLegionEcPacket LastRequest { get; private set; }

        /// <summary>
        /// Gets the number of native requests received.
        /// </summary>
        public int Calls { get; private set; }

        /// <summary>
        /// Gets the most recent native control code.
        /// </summary>
        public uint ControlCode { get; private set; }

        #endregion

        #region Public

        /// <inheritdoc/>
        public override bool TryControl(
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode)
        {
            ++Calls;

            ControlCode = controlCode;
            LastRequest = Marshal.PtrToStructure<LenovoLegionEcPacket>(inputBuffer);

            Assert.AreEqual(40U, inputBufferSize);
            Assert.AreEqual(40U, outputBufferSize);

            errorCode     = Error;
            bytesReturned = Error == 0 ? ReturnedLength : 0;

            if (Error != 0)
            {
                return false;
            }

            var packet = Response ?? LastRequest;

            if (!Response.HasValue)
            {
                packet.Fan1Raw           = 2300;
                packet.Fan2Raw           = 2500;
                packet.CpuTemperature    = 52;
                packet.GpuTemperature    = 47;
                packet.SensorTemperature = byte.MaxValue;
                packet.Fan1MaximumRaw    = 240;
                packet.Fan2MaximumRaw    = byte.MaxValue;
            }

            Marshal.StructureToPtr(packet, outputBuffer, false);

            return true;
        }

        /// <inheritdoc/>
        public override void Dispose()
        {
        }

        #endregion
    }
}
