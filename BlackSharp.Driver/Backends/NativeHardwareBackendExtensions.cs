// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Backends
{
    /// <summary>
    /// Provides reusable operations for native hardware backend.
    /// </summary>
    internal static class NativeHardwareBackendExtensions
    {
        #region Public

        /// <summary>
        /// Executes an output-only I/O control request with a marshalled response packet.
        /// </summary>
        /// <typeparam name="TOutput">The output packet type.</typeparam>
        /// <param name="backend">The hardware backend.</param>
        /// <param name="controlCode">The I/O control code.</param>
        /// <param name="output">The output packet.</param>
        /// <param name="outputBufferSize">The output buffer size.</param>
        /// <param name="bytesReturned">Receives the response size.</param>
        /// <param name="errorCode">Receives the native error code.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether the request succeeded.</returns>
        public static bool TryControlObserved<TOutput>(
            this NativeHardwareBackend backend,
            uint controlCode,
            ref TOutput output,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode,
            out DriverIoctlFailure? failure)
            where TOutput : struct
        {
            // Marshal the caller's initial struct because some IOCTLs use a shared in-place output packet.
            var  outputBuffer = Marshal.AllocHGlobal(checked((int)outputBufferSize));
            bool outputWritten = false;

            try
            {
                Marshal.StructureToPtr(output, outputBuffer, false);
                outputWritten = true;

                var result = TryControlObserved(
                    backend,
                    controlCode,
                    IntPtr.Zero,
                    0,
                    outputBuffer,
                    outputBufferSize,
                    out bytesReturned,
                    out errorCode,
                    out failure);

                if (result)
                {
                    // Copy native changes back only after the backend reports a successful control operation.
                    output = Marshal.PtrToStructure<TOutput>(outputBuffer);
                }

                return result;
            }
            finally
            {
                if (outputWritten)
                {
                    Marshal.DestroyStructure<TOutput>(outputBuffer);
                }

                Marshal.FreeHGlobal(outputBuffer);
            }
        }

        /// <summary>
        /// Executes an I/O control request with marshalled request and response packets.
        /// </summary>
        /// <typeparam name="TPacket">The packet type.</typeparam>
        /// <param name="backend">The hardware backend.</param>
        /// <param name="controlCode">The I/O control code.</param>
        /// <param name="input">The input packet.</param>
        /// <param name="inputBufferSize">The input buffer size.</param>
        /// <param name="output">The output packet.</param>
        /// <param name="outputBufferSize">The output buffer size.</param>
        /// <param name="bytesReturned">Receives the response size.</param>
        /// <param name="errorCode">Receives the native error code.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether the request succeeded.</returns>
        public static bool TryControlObserved<TPacket>(
            this NativeHardwareBackend backend,
            uint controlCode,
            ref TPacket input,
            uint inputBufferSize,
            ref TPacket output,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode,
            out DriverIoctlFailure? failure)
            where TPacket : struct
        {
            var  inputBuffer   = Marshal.AllocHGlobal(checked((int)inputBufferSize));
            var  outputBuffer  = Marshal.AllocHGlobal(checked((int)outputBufferSize));
            bool inputWritten  = false;
            bool outputWritten = false;

            try
            {
                // Convert native status codes into the common control result while preserving unsupported-operation semantics for fallback backends.
                Marshal.StructureToPtr(input, inputBuffer, false);
                inputWritten = true;

                Marshal.StructureToPtr(output, outputBuffer, false);
                outputWritten = true;

                var result = TryControlObserved(
                    backend,
                    controlCode,
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    out bytesReturned,
                    out errorCode,
                    out failure);

                if (result)
                {
                    output = Marshal.PtrToStructure<TPacket>(outputBuffer);
                }

                return result;
            }
            finally
            {
                if (inputWritten)
                {
                    Marshal.DestroyStructure<TPacket>(inputBuffer);
                }

                if (outputWritten)
                {
                    Marshal.DestroyStructure<TPacket>(outputBuffer);
                }

                Marshal.FreeHGlobal(inputBuffer);
                Marshal.FreeHGlobal(outputBuffer);
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Executes an I/O control request with the supplied native buffers.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="controlCode">The I/O control code.</param>
        /// <param name="inputBuffer">The input buffer.</param>
        /// <param name="inputBufferSize">The number of input bytes.</param>
        /// <param name="outputBuffer">The output buffer.</param>
        /// <param name="outputBufferSize">The number of output bytes requested.</param>
        /// <param name="bytesReturned">Receives the number of bytes returned.</param>
        /// <param name="errorCode">Receives the native error code.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether the request succeeded.</returns>
        private static bool TryControlObserved(
            NativeHardwareBackend backend,
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode,
            out DriverIoctlFailure? failure)
        {
            return backend.TryControlObserved(
                controlCode,
                inputBuffer,
                inputBufferSize,
                outputBuffer,
                outputBufferSize,
                out bytesReturned,
                out errorCode,
                out failure);
        }

        #endregion
    }
}
