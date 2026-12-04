// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends.Windows;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Synchronization;
using Microsoft.Win32.SafeHandles;

namespace BlackSharp.Driver.Backends
{
    /// <summary>
    /// Provides a base implementation for native hardware backend.
    /// </summary>
    public abstract class NativeHardwareBackend : INativeHardwareBackend
    {
        #region Fields

        /// <summary>
        /// Keeps the most recent failure local to the calling thread's asynchronous flow.
        /// </summary>
        private readonly AsyncLocal<DriverIoctlFailure?> _lastIoctlFailure = new();

        #endregion

        #region Properties

        /// <inheritdoc/>
        public abstract bool IsAvailable { get; }

        /// <inheritdoc/>
        public abstract string ExtractedFilePath { get; }

        /// <summary>
        /// Gets the most recent failed I/O control request in the current asynchronous flow.
        /// A successful request clears this value.
        /// </summary>
        public DriverIoctlFailure? LastIoctlFailure => _lastIoctlFailure.Value;

        /// <summary>
        /// Gets whether access-lock acquisition uses the shared hardware mutexes.
        /// </summary>
        /// <remarks>
        /// Pure in-memory backends may override this property to return false.
        /// Backends that access physical hardware must retain the default value of true.
        /// </remarks>
        protected virtual bool RequiresHardwareSynchronization => true;

        #endregion

        #region Operators

        /// <summary>
        /// Converts the supplied value to <see cref="NativeHardwareBackend"/>.
        /// </summary>
        /// <param name="handle">The native handle used by the operation.</param>
        /// <returns>The converted value.</returns>
        public static implicit operator NativeHardwareBackend(SafeFileHandle handle)
        {
            return WindowsNativeHardwareBackend.Borrow(handle);
        }

        #endregion

        #region Public

        /// <inheritdoc/>
        public abstract bool TryControl(
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode);

        /// <inheritdoc/>
        public abstract void Dispose();

        #endregion

        #region Internal

        /// <summary>
        /// Acquires the synchronization guard for a hardware request.
        /// </summary>
        /// <param name="accessLock">The lock domain required by the request.</param>
        /// <returns>The acquired guard, or null when this backend does not require hardware synchronization.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        /// <exception cref="ArgumentOutOfRangeException">The lock domain is not supported.</exception>
        internal virtual IDisposable AcquireHardwareAccess(HardwareAccessLock accessLock)
        {
            if (!RequiresHardwareSynchronization)
            {
                return null;
            }

            return DriverHardwareAccessMutexes.Acquire(accessLock);
        }

        /// <summary>
        /// Executes a native I/O control request.
        /// </summary>
        /// <param name="controlCode">The I/O control code.</param>
        /// <param name="inputBuffer">The input buffer.</param>
        /// <param name="inputBufferSize">The number of input bytes.</param>
        /// <param name="outputBuffer">The output buffer.</param>
        /// <param name="outputBufferSize">The number of output bytes requested.</param>
        /// <param name="bytesReturned">Receives the number of bytes returned.</param>
        /// <param name="errorCode">Receives the native error code.</param>
        /// <param name="failure">Receives the failed request, or <see langword="null"/> on success.</param>
        /// <returns>Whether the native transport succeeded.</returns>
        internal bool TryControlObserved(
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryControl(
                controlCode,
                inputBuffer,
                inputBufferSize,
                outputBuffer,
                outputBufferSize,
                out bytesReturned,
                out errorCode);

            if (succeeded)
            {
                _lastIoctlFailure.Value = null;

                failure = null;
            }
            else
            {
                failure = new DriverIoctlFailure(
                    controlCode,
                    errorCode,
                    inputBufferSize,
                    outputBufferSize,
                    bytesReturned);

                ReportIoctlFailure(failure.Value);
            }

            return succeeded;
        }

        /// <summary>
        /// Records an invalid response after a native control request succeeded.
        /// </summary>
        /// <param name="controlCode">The control code used by the request.</param>
        /// <param name="inputBufferSize">The size of the request buffer.</param>
        /// <param name="outputBufferSize">The required response size.</param>
        /// <param name="bytesReturned">The actual response size.</param>
        /// <returns>The structured invalid-response failure.</returns>
        internal DriverIoctlFailure ReportInvalidIoctlResponse(uint controlCode, uint inputBufferSize, uint outputBufferSize, uint bytesReturned)
        {
            var failure = new DriverIoctlFailure(
                controlCode,
                0,
                inputBufferSize,
                outputBufferSize,
                bytesReturned,
                true);

            ReportIoctlFailure(failure);

            return failure;
        }

        /// <summary>
        /// Preserves a failure reported by a platform-specific device outside the main backend transport.
        /// </summary>
        /// <param name="failure">The external device failure, or <see langword="null"/> after success.</param>
        internal void AdoptIoctlFailure(DriverIoctlFailure? failure)
        {
            _lastIoctlFailure.Value = failure;
        }

        /// <summary>
        /// Clears any failure from an earlier operation before a new public Try call begins.
        /// </summary>
        internal void ResetIoctlFailure()
        {
            _lastIoctlFailure.Value = null;
        }

        /// <summary>
        /// Preserves and logs diagnostic metadata for one failure.
        /// </summary>
        /// <param name="failure">The failed request metadata.</param>
        internal void ReportIoctlFailure(DriverIoctlFailure failure)
        {
            _lastIoctlFailure.Value = failure;
            DriverLog.LogIoctlFailure(failure);
        }

        #endregion
    }
}
