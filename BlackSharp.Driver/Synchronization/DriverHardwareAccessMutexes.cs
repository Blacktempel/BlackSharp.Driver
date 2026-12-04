// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Windows.Mutexes;
using BlackSharp.Driver.Interop.Enums;
using System.Diagnostics.CodeAnalysis;

namespace BlackSharp.Driver.Synchronization
{
    /// <summary>
    /// Provides shared mutex guards for hardware access.
    /// </summary>
    [ExcludeFromCodeCoverage]
    public static class DriverHardwareAccessMutexes
    {
        #region Fields

        /// <summary>
        /// The SMBus access mutex name.
        /// </summary>
        private const string SMBusAccessMutexName              = "Access_SMBUS.HTP.Method";

        /// <summary>
        /// The ISA-bus access mutex name.
        /// </summary>
        private const string IsaBusAccessMutexName             = "Access_ISABUS.HTP.Method";

        /// <summary>
        /// The embedded-controller access mutex name.
        /// </summary>
        private const string EmbeddedControllerAccessMutexName = "Access_EC";

        /// <summary>
        /// The PCI access mutex name.
        /// </summary>
        private const string PciAccessMutexName                = "Access_PCI";

        /// <summary>
        /// The CPU access mutex name.
        /// </summary>
        private const string CPUAccessMutexName                = "Access_CPU.HTP.Method";

        /// <summary>
        /// The shared SMBus access mutex.
        /// </summary>
        private static readonly WorldMutex s_smbusAccessMutex              = new(SMBusAccessMutexName);

        /// <summary>
        /// The shared ISA-bus access mutex.
        /// </summary>
        private static readonly WorldMutex s_isaBusAccessMutex             = new(IsaBusAccessMutexName);

        /// <summary>
        /// The shared embedded-controller access mutex.
        /// </summary>
        private static readonly WorldMutex s_embeddedControllerAccessMutex = new(EmbeddedControllerAccessMutexName);

        /// <summary>
        /// The shared PCI access mutex.
        /// </summary>
        private static readonly WorldMutex s_pciAccessMutex                = new(PciAccessMutexName);

        /// <summary>
        /// The shared CPU access mutex.
        /// </summary>
        private static readonly WorldMutex s_cpuAccessMutex                = new(CPUAccessMutexName);

        #endregion

        #region Public

        /// <summary>
        /// Acquires the shared SMBus mutex within its configured timeout.
        /// </summary>
        /// <returns>A guard that releases the SMBus mutex when disposed.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        public static IDisposable AcquireSMBusAccess()
        {
            var guard = new WorldMutexGuard(s_smbusAccessMutex);

            if (guard.IsLockAcquired)
            {
                return guard;
            }

            guard.Dispose();

            throw new TimeoutException("The SMBus access mutex could not be acquired within the configured timeout.");
        }

        /// <summary>
        /// Acquires the shared ISA-bus mutex within its configured timeout.
        /// </summary>
        /// <returns>A guard that releases the ISA-bus mutex when disposed.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        public static IDisposable AcquireIsaBusAccess()
        {
            return Acquire(s_isaBusAccessMutex);
        }

        /// <summary>
        /// Acquires the shared embedded-controller mutex within its configured timeout.
        /// </summary>
        /// <returns>A guard that releases the embedded-controller mutex when disposed.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        public static IDisposable AcquireEmbeddedControllerAccess()
        {
            return Acquire(s_embeddedControllerAccessMutex);
        }

        /// <summary>
        /// Attempts to acquire the embedded-controller mutex and reports the acquisition result.
        /// </summary>
        /// <param name="guard">Receives the acquired mutex guard, or <see langword="null"/> on failure.</param>
        /// <returns><see langword="true"/> only when the mutex was acquired.</returns>
        public static bool TryAcquireEmbeddedControllerAccess(out IDisposable guard)
        {
            return TryAcquire(s_embeddedControllerAccessMutex, out guard);
        }

        /// <summary>
        /// Acquires the shared PCI mutex within its configured timeout.
        /// </summary>
        /// <returns>A guard that releases the PCI mutex when disposed.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        public static IDisposable AcquirePciAccess()
        {
            return Acquire(s_pciAccessMutex);
        }

        /// <summary>
        /// Acquires the shared CPU mutex within its configured timeout.
        /// </summary>
        /// <returns>A guard that releases the CPU mutex when disposed.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        public static IDisposable AcquireCPUAccess()
        {
            return Acquire(s_cpuAccessMutex);
        }

        /// <summary>
        /// Attempts to acquire hardware access.
        /// </summary>
        /// <param name="space">The space used by the operation.</param>
        /// <param name="guard">When this method returns, contains the guard result.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryAcquireHardwareAccess(DriverHardwareAccessSpace space, out IDisposable guard)
        {
            switch (GetAddressSpaceLock(space))
            {
                case HardwareAccessLock.IsaBus:
                {
                    return TryAcquire(s_isaBusAccessMutex, out guard);
                }
                case HardwareAccessLock.Pci:
                {
                    return TryAcquire(s_pciAccessMutex, out guard);
                }
                default:
                {
                    guard = null;

                    return false;
                }
            }
        }

        #endregion

        #region Internal

        /// <summary>
        /// Acquires the mutex for the specified hardware lock domain.
        /// </summary>
        /// <param name="accessLock">The hardware lock domain.</param>
        /// <returns>A guard that releases the mutex when disposed.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        /// <exception cref="ArgumentOutOfRangeException">The lock domain is not supported.</exception>
        internal static IDisposable Acquire(HardwareAccessLock accessLock)
        {
            return accessLock switch
            {
                HardwareAccessLock.CPU    => AcquireCPUAccess(),
                HardwareAccessLock.IsaBus => AcquireIsaBusAccess(),
                HardwareAccessLock.Pci    => AcquirePciAccess(),
                HardwareAccessLock.SMBus  => AcquireSMBusAccess(),
                _ => throw new ArgumentOutOfRangeException(nameof(accessLock)),
            };
        }

        /// <summary>
        /// Identifies the mutex used for a hardware address space.
        /// </summary>
        /// <param name="space">The hardware address space.</param>
        /// <returns>The lock domain, or <see langword="null"/> if the space has no shared mutex.</returns>
        internal static HardwareAccessLock? GetAddressSpaceLock(DriverHardwareAccessSpace space)
        {
            // Indexed ports and SMI calls share the ISA I/O path with direct port access.
            return space switch
            {
                DriverHardwareAccessSpace.IoPort
                    or DriverHardwareAccessSpace.IndexedIoPort
                    or DriverHardwareAccessSpace.SmiCall => HardwareAccessLock.IsaBus,
                DriverHardwareAccessSpace.PciConfiguration => HardwareAccessLock.Pci,
                _ => null,
            };
        }

        #endregion

        #region Private

        /// <summary>
        /// Tries to acquire the specified mutex.
        /// </summary>
        /// <param name="mutex">The shared hardware mutex to acquire.</param>
        /// <param name="guard">Receives the acquired guard, or <see langword="null"/> when the wait expires.</param>
        /// <returns><see langword="true"/> when ownership was acquired within the mutex timeout.</returns>
        private static bool TryAcquire(WorldMutex mutex, out IDisposable guard)
        {
            var candidate = new WorldMutexGuard(mutex);

            if (candidate.IsLockAcquired)
            {
                guard = candidate;

                return true;
            }

            candidate.Dispose();

            guard = null;

            return false;
        }

        /// <summary>
        /// Acquires the shared hardware mutex or throws when its configured wait expires.
        /// </summary>
        /// <param name="mutex">The shared hardware mutex to acquire.</param>
        /// <returns>A guard that releases the acquired mutex when disposed.</returns>
        /// <exception cref="TimeoutException">The mutex was not acquired within its configured timeout.</exception>
        private static IDisposable Acquire(WorldMutex mutex)
        {
            var guard = new WorldMutexGuard(mutex);

            if (guard.IsLockAcquired)
            {
                return guard;
            }

            guard.Dispose();

            throw new TimeoutException("The hardware access mutex could not be acquired within the configured timeout.");
        }

        #endregion
    }
}
