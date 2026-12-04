// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Windows.Mutexes;
using System.Diagnostics.CodeAnalysis;

namespace BlackSharp.Driver.Synchronization.Windows
{
    /// <summary>
    /// Serializes portable Windows driver publication and service bootstrap across processes.
    /// </summary>
    [ExcludeFromCodeCoverage]
    internal sealed class WindowsDriverLifecycleLock : IDisposable
    {
        #region Constructor

        WindowsDriverLifecycleLock(WorldMutex mutex)
        {
            _mutex = mutex;
        }

        #endregion

        #region Fields

        const string MutexName = "BlackSharpDriver_WindowsDriverLifecycle";

        const uint AcquisitionTimeoutMilliseconds = 60000;

        readonly WorldMutex _mutex;

        bool _disposed;

        #endregion

        #region Internal

        /// <summary>
        /// Acquires the cross-process lifecycle lock with a 60-second wait.
        /// </summary>
        /// <returns>The acquired lifecycle lock.</returns>
        internal static WindowsDriverLifecycleLock Acquire()
        {
            var mutex = new WorldMutex(MutexName);

            try
            {
                var acquired = mutex.Lock(AcquisitionTimeoutMilliseconds);

                if (!acquired)
                {
                    // The WorldMutex implementation reports WAIT_ABANDONED as false even though the
                    // calling thread owns the mutex. Release that possible ownership and retry.
                    mutex.Unlock();

                    acquired = mutex.Lock(0);
                }

                if (!acquired)
                {
                    throw new TimeoutException("Timed out while waiting for the Windows driver lifecycle lock.");
                }

                return new WindowsDriverLifecycleLock(mutex);
            }
            catch
            {
                mutex.Dispose();
                throw;
            }
        }

        #endregion

        #region Public

        /// <inheritdoc/>
        public void Dispose()
        {
            if (_disposed)
            {
                return;
            }

            _disposed = true;

            _mutex.Unlock();
            _mutex.Dispose();
        }

        #endregion
    }
}
