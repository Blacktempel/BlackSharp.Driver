// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Backends
{
    /// <summary>
    /// Platform-specific transport used by the managed hardware access layer.
    /// </summary>
    public interface INativeHardwareBackend : IDisposable
    {
        #region Properties

        /// <summary>
        /// Gets a value indicating whether the available condition is present.
        /// </summary>
        bool IsAvailable { get; }

        /// <summary>
        /// Gets the extracted file path.
        /// </summary>
        string ExtractedFilePath { get; }

        #endregion

        #region Public

        /// <summary>
        /// Attempts to control.
        /// </summary>
        /// <param name="controlCode">The control code used by the operation.</param>
        /// <param name="inputBuffer">The input buffer used by the operation.</param>
        /// <param name="inputBufferSize">The input buffer size used by the operation.</param>
        /// <param name="outputBuffer">The output buffer used by the operation.</param>
        /// <param name="outputBufferSize">The output buffer size used by the operation.</param>
        /// <param name="bytesReturned">When this method returns, contains the bytes returned result.</param>
        /// <param name="errorCode">When this method returns, contains the native error code for this operation.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        bool TryControl(
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode);

        #endregion
    }
}
