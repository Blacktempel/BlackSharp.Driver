// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends.Linux;
using BlackSharp.Driver.Configuration;

namespace BlackSharp.Driver.Tests.TestInfrastructure
{
    /// <summary>
    /// Records native-backend calls with controllable failures and coordinated request completion.
    /// </summary>
    internal sealed class LinuxNativeBackendTestContext : IDisposable
    {
        #region Constructor

        /// <summary>
        /// Creates a simulated context handle with events for the requested number of blocked calls.
        /// </summary>
        /// <param name="address">The simulated context pointer value.</param>
        /// <param name="blockedCalls">The number of requests that must reach the completion gate.</param>
        /// <exception cref="ArgumentException"><paramref name="address"/> is zero.</exception>
        /// <exception cref="ArgumentOutOfRangeException"><paramref name="blockedCalls"/> is negative.</exception>
        internal LinuxNativeBackendTestContext(int address = 42, int blockedCalls = 1)
        {
            Address = new IntPtr(address);
            Handle = new LinuxNativeBackendHandle(Address, IntPtr.Zero, Destroy);
            RequestsEntered = new CountdownEvent(blockedCalls);
        }

        #endregion

        #region Fields

        /// <summary>
        /// Counts dispatcher invocations across calling threads.
        /// </summary>
        private int _calls;

        /// <summary>
        /// Counts context destruction calls.
        /// </summary>
        private int _destroyCalls;

        /// <summary>
        /// Counts dispatcher calls that have not returned.
        /// </summary>
        private int _activeCalls;

        /// <summary>
        /// Records whether destruction occurred during a dispatcher call.
        /// </summary>
        private int _destroyedWhileActive;

        #endregion

        #region Properties

        /// <summary>
        /// Gets the simulated context pointer passed to the backend.
        /// </summary>
        internal IntPtr Address { get; }

        /// <summary>
        /// Gets the handle that owns the simulated context.
        /// </summary>
        internal LinuxNativeBackendHandle Handle { get; }

        /// <summary>
        /// Gets the number of dispatcher calls.
        /// </summary>
        internal int Calls => Volatile.Read(ref _calls);

        /// <summary>
        /// Gets the number of context destruction calls.
        /// </summary>
        internal int DestroyCalls => Volatile.Read(ref _destroyCalls);

        /// <summary>
        /// Gets whether the context was destroyed during an active call.
        /// </summary>
        internal bool DestroyedWhileActive => Volatile.Read(ref _destroyedWhileActive) != 0;

        /// <summary>
        /// Gets the context pointer received by the most recent dispatcher call.
        /// </summary>
        internal IntPtr LastContext { get; private set; }

        /// <summary>
        /// Gets the operation code received by the most recent dispatcher call.
        /// </summary>
        internal uint LastControlCode { get; private set; }

        /// <summary>
        /// Gets or sets whether the dispatcher waits for the completion event.
        /// </summary>
        internal bool BlockControl { get; set; }

        /// <summary>
        /// Gets or sets whether the dispatcher throws.
        /// </summary>
        internal bool ThrowOnControl { get; set; }

        /// <summary>
        /// Gets or sets the native success result returned by the dispatcher.
        /// </summary>
        internal int Result { get; set; } = 1;

        /// <summary>
        /// Gets or sets the response length reported by the dispatcher.
        /// </summary>
        internal uint ReturnedBytes { get; set; } = 40;

        /// <summary>
        /// Gets or sets the native error code reported by the dispatcher.
        /// </summary>
        internal int ErrorCode { get; set; }

        /// <summary>
        /// Gets the event counting requests that reached the completion gate.
        /// </summary>
        internal CountdownEvent RequestsEntered { get; }

        /// <summary>
        /// Gets the event that releases blocked dispatcher calls.
        /// </summary>
        internal ManualResetEventSlim ContinueControl { get; } = new();

        #endregion

        #region Public

        /// <summary>
        /// Releases the simulated handle and its coordination events.
        /// </summary>
        public void Dispose()
        {
            ContinueControl.Set();

            Handle.Dispose();
            RequestsEntered.Dispose();
            ContinueControl.Dispose();
        }

        #endregion

        #region Internal

        /// <summary>
        /// Creates a backend using this context's handle with the recording dispatcher.
        /// </summary>
        /// <returns>The backend owning the simulated handle.</returns>
        internal LinuxNativeHardwareBackend CreateBackend()
        {
            var options = new DriverOptions { DeleteExtractedLinuxLibraryOnDispose = false };

            return new LinuxNativeHardwareBackend(options, string.Empty, Handle, Control);
        }

        /// <summary>
        /// Records request metadata and returns the configured native result.
        /// </summary>
        /// <param name="context">The context pointer supplied by the backend.</param>
        /// <param name="controlCode">The requested operation.</param>
        /// <param name="inputBuffer">The unused input buffer.</param>
        /// <param name="inputBufferSize">The unused input length.</param>
        /// <param name="outputBuffer">The unused output buffer.</param>
        /// <param name="outputBufferSize">The unused output capacity.</param>
        /// <param name="bytesReturned">Receives the configured response length.</param>
        /// <param name="errorCode">Receives the configured native error.</param>
        /// <returns>The configured native success result.</returns>
        /// <exception cref="InvalidOperationException">The simulated dispatcher is configured to throw.</exception>
        internal int Control(
            IntPtr context,
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode)
        {
            Interlocked.Increment(ref _calls);
            Interlocked.Increment(ref _activeCalls);

            LastContext     = context;
            LastControlCode = controlCode;
            bytesReturned   = ReturnedBytes;
            errorCode       = ErrorCode;

            try
            {
                if (BlockControl)
                {
                    // Suspend completion until the coordination event is signaled.
                    RequestsEntered.Signal();
                    ContinueControl.Wait();
                }

                if (ThrowOnControl)
                {
                    throw new InvalidOperationException("Simulated native dispatcher failure.");
                }

                return Result;
            }
            finally
            {
                Interlocked.Decrement(ref _activeCalls);
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Records context destruction and whether a dispatcher call was still active.
        /// </summary>
        /// <param name="context">The unused context pointer supplied for destruction.</param>
        private void Destroy(IntPtr context)
        {
            if (Volatile.Read(ref _activeCalls) != 0)
            {
                Interlocked.Exchange(ref _destroyedWhileActive, 1);
            }

            Interlocked.Increment(ref _destroyCalls);
        }

        #endregion
    }
}
