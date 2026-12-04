// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop.Structures;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Simulates configurable native IPMI packet exchanges for driver API tests.
    /// </summary>
    internal sealed class IPMITestBackend : NativeHardwareBackend
    {
        #region Properties

        /// <inheritdoc/>
        public override bool IsAvailable => true;

        /// <inheritdoc/>
        public override string ExtractedFilePath => string.Empty;

        /// <summary>
        /// Gets or sets a simulated native transport error.
        /// </summary>
        public int Error { get; set; }

        /// <summary>
        /// Gets or sets a simulated response payload length.
        /// </summary>
        public uint ResponseLength { get; set; } = 1;

        /// <summary>
        /// Gets or sets the BMC completion code.
        /// </summary>
        public byte CompletionCode { get; set; }

        /// <summary>
        /// Gets or sets whether the response packet should be truncated.
        /// </summary>
        public bool Truncated { get; set; }

        /// <summary>
        /// Gets the number of native exchanges.
        /// </summary>
        public int Calls { get; private set; }

        /// <summary>
        /// Gets the last control code.
        /// </summary>
        public uint ControlCode { get; private set; }

        #endregion

        #region Public

        /// <inheritdoc/>
        public override bool TryControl(uint controlCode, IntPtr inputBuffer, uint inputBufferSize,
            IntPtr outputBuffer, uint outputBufferSize, out uint bytesReturned, out int errorCode)
        {
            ++Calls;

            ControlCode = controlCode;

            bytesReturned = 0;
            errorCode = Error;

            if (Error != 0)
            {
                return false;
            }

            var packet = Marshal.PtrToStructure<IPMIMonitoringPacket>(inputBuffer);
            packet.ResponseLength = ResponseLength;
            packet.CompletionCode = CompletionCode;
            packet.Response[0] = 0x42;

            Marshal.StructureToPtr(packet, outputBuffer, false);

            bytesReturned = Truncated ? outputBufferSize - 1 : outputBufferSize;
            return true;
        }

        /// <inheritdoc/>
        public override void Dispose()
        {
        }

        #endregion
    }
}
