// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Synchronization;
using System.Runtime.InteropServices;
using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32        = BlackSharp.Core.Interop.Windows.Native.Kernel32;
using LinuxErrorCodes = BlackSharp.Core.Interop.Linux.LinuxErrorCodes;
using OS              = BlackSharp.Core.Platform.OperatingSystem;
using Win32ErrorCodes = BlackSharp.Core.Interop.Windows.Win32ErrorCodes;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides the driver API implementation used by the hardware monitoring system.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Defines the fixed SMBus snapshot maximum attempts value used by this component.
        /// </summary>
        private const int SMBusSnapshotMaximumAttempts = 4;

        /// <summary>
        /// Identifies the GET VERSION device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_GET_VERSION = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_CORE_BASE + 0x01,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the HAWK INITIALIZE device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_HAWK_INITIALIZE = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_CORE_BASE + 0x02,
            IoControlMethod.Buffered,
            IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the HAWK HARDWARE ACCESS device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_HAWK_HARDWARE_ACCESS = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_CORE_BASE + 0x03,
            IoControlMethod.Buffered,
            IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the request that reserves an idle Windows driver for stopping.
        /// </summary>
        private static readonly uint IOCTL_HAWK_PREPARE_FOR_STOP = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_CORE_BASE + 0x04,
            IoControlMethod.Buffered,
            IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the SMB GET device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_SMB_GET = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_SMBUS_BASE + 0x00,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the SMB IDENTIFY device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_SMB_IDENTIFY = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_SMBUS_BASE + 0x01,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Gets the SMB SET device I/O control code for direct backend access.
        /// </summary>
        private static readonly uint IOCTL_SMB_SET = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_SMBUS_BASE + 0x02,
            IoControlMethod.Buffered,
            IoControlAccess.Write);

        /// <summary>
        /// Identifies the passive SMBus PCI candidate inventory request.
        /// </summary>
        private static readonly uint IOCTL_SMB_CANDIDATES = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_SMBUS_BASE + 0x03,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the explicit experimental SMBus activation request.
        /// </summary>
        private static readonly uint IOCTL_SMB_ACTIVATE_EXPERIMENTAL = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_SMBUS_BASE + 0x04,
            IoControlMethod.Buffered,
            IoControlAccess.Write);

        #endregion

        #region Public
        /// <summary>
        /// Reads a value from the selected hardware address space.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="address">The target hardware address.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadHardwareAccessValue(NativeHardwareBackend backend, DriverHardwareAccessSpace space, ulong address, uint offset, byte length, out ulong value, out DriverIoctlFailure? failure)
        {
            value = 0;
            var packet = DriverHardwareAccessPacket.Create(space, DriverHardwareAccessOperation.Read, address, offset, length);

            if (!TryHardwareAccess(backend, ref packet, out failure))
            {
                return false;
            }

            value = packet.Value;

            return true;
        }

        /// <summary>
        /// Writes a value to the selected hardware address space.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="address">The target hardware address.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteHardwareAccessValue(NativeHardwareBackend backend, DriverHardwareAccessSpace space, ulong address, uint offset, byte length, ulong value, out DriverIoctlFailure? failure)
        {
            var packet = DriverHardwareAccessPacket.Create(space, DriverHardwareAccessOperation.Write, address, offset, length, value);

            return TryHardwareAccess(backend, ref packet, out failure);
        }

        /// <summary>
        /// Reads data from an SMBus device.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="lastError">When this method returns, contains the last error result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadSMBus(NativeHardwareBackend backend, ref SMBusTransferPacket packet, out int lastError, out DriverIoctlFailure? failure)
        {
            if (!TryAcquireSMBusAccess(backend, IOCTL_SMB_GET, out var guard, out lastError, out failure))
            {
                return false;
            }

            using (guard)
            {
                var size = (uint)Marshal.SizeOf<SMBusTransferPacket>();
                var result = backend.TryControlObserved(IOCTL_SMB_GET, ref packet, size, ref packet, size, out _, out lastError, out failure);

                if (!result)
                {
                    DriverLog.Trace(
                        $"SMBus read failed. Index={packet.Index}, Address=0x{packet.Address:X2}, Command=0x{packet.Command:X4}, " +
                        $"AccessKind={packet.AccessKind}, Flags={packet.Flags}, Length={packet.Length}, NativeError=0x{lastError:X8} ({lastError}).");
                }

                return result;
            }
        }

        /// <summary>
        /// Writes data to an SMBus device.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="lastError">When this method returns, contains the last error result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteSMBus(NativeHardwareBackend backend, SMBusTransferPacket packet, out int lastError, out DriverIoctlFailure? failure)
        {
            if (!TryAcquireSMBusAccess(backend, IOCTL_SMB_SET, out var guard, out lastError, out failure))
            {
                return false;
            }

            using (guard)
            {
                var size = (uint)Marshal.SizeOf<SMBusTransferPacket>();

                return backend.TryControlObserved(IOCTL_SMB_SET, ref packet, size, ref packet, size, out _, out lastError, out failure);
            }
        }

        /// <summary>
        /// Attempts to initialize the driver for the supplied backend handle.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="result">Receives the structured initialization result returned by the driver.</param>
        /// <param name="failure">Receives the I/O control or device-status failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether driver initialization succeeded.</returns>
        internal static bool TryInitialize(NativeHardwareBackend backend, out DriverInitializationResult result, out DriverIoctlFailure? failure)
        {
            result = new DriverInitializationResult();

            var outputBufferSize = (uint)Marshal.SizeOf<DriverInitializationResult>();

            if (!backend.TryControlObserved(
                IOCTL_HAWK_INITIALIZE,
                ref result,
                outputBufferSize,
                out var bytesReturned,
                out _,
                out failure))
            {
                return false;
            }

            if (bytesReturned < outputBufferSize
             || result.Size != outputBufferSize
             || result.Version != InteropConstants.HAWK_INITIALIZATION_RESULT_VERSION)
            {
                failure = backend.ReportInvalidIoctlResponse(IOCTL_HAWK_INITIALIZE, 0, outputBufferSize, bytesReturned);
                return false;
            }

            if (result.State != DriverInitializationState.Initialized || result.Status < 0)
            {
                failure = new DriverIoctlFailure(IOCTL_HAWK_INITIALIZE, 0, 0, outputBufferSize, bytesReturned, deviceStatusCode: result.Status);

                backend.ReportIoctlFailure(failure.Value);
                return false;
            }

            failure = null;
            return true;
        }

        /// <summary>
        /// Requests Windows driver stop preparation through an uninitialized control handle.
        /// </summary>
        /// <param name="backend">The Windows backend for the control handle.</param>
        /// <param name="failure">Receives the request failure or <see langword="null"/> on success.</param>
        /// <returns>Whether the driver accepted the stop preparation.</returns>
        internal static bool TryPrepareForStop(NativeHardwareBackend backend, out DriverIoctlFailure? failure)
        {
            if (!backend.TryControlObserved(
                IOCTL_HAWK_PREPARE_FOR_STOP, IntPtr.Zero, 0, IntPtr.Zero, 0, out var bytesReturned, out _, out failure))
            {
                return false;
            }

            if (bytesReturned != 0)
            {
                failure = backend.ReportInvalidIoctlResponse(IOCTL_HAWK_PREPARE_FOR_STOP, 0, 0, bytesReturned);
                return false;
            }

            return true;
        }

        /// <summary>
        /// Reads the driver version.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryGetVersion(
            NativeHardwareBackend backend,
            out DriverVersion value,
            out DriverIoctlFailure? failure)
        {
            var version = new DriverVersion();

            var outBufferSize = (uint)Marshal.SizeOf<DriverVersion>();

            var ok = backend.TryControlObserved(IOCTL_GET_VERSION, ref version, outBufferSize, out var bytesReturned, out _, out failure);

            if (!ok)
            {
                value = default;

                return false;
            }

            // Transport success alone is insufficient because older or incompatible drivers may return a shorter
            // structure. Reject it before exposing partially initialized version fields.
            if (bytesReturned < outBufferSize)
            {
                failure = backend.ReportInvalidIoctlResponse(IOCTL_GET_VERSION, 0, outBufferSize, bytesReturned);
                value   = default;

                return false;
            }

            value = version;

            return true;
        }

        /// <summary>
        /// Retrieves identified SMBus controllers.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryGetSMBusIdentificationResults(
            NativeHardwareBackend backend,
            out IReadOnlyList<SMBusIdentificationResult> value,
            out DriverIoctlFailure? failure)
        {
            return TryReadSMBusIdentificationResults(backend, IOCTL_SMB_IDENTIFY, out value, out failure);
        }

        /// <summary>
        /// Retrieves candidate SMBus controllers.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryGetSMBusCandidateResults(
            NativeHardwareBackend backend,
            out IReadOnlyList<SMBusIdentificationResult> value,
            out DriverIoctlFailure? failure)
        {
            return TryReadSMBusIdentificationResults(backend, IOCTL_SMB_CANDIDATES, out value, out failure);
        }

        /// <summary>
        /// Activates experimental SMBus controllers.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryActivateExperimentalSMBusControllers(
            NativeHardwareBackend backend,
            out DriverIoctlFailure? failure)
        {
            if (!TryAcquireSMBusAccess(backend, IOCTL_SMB_ACTIVATE_EXPERIMENTAL, out var guard, out _, out failure))
            {
                return false;
            }

            using (guard)
            {
                return backend.TryControlObserved(
                    IOCTL_SMB_ACTIVATE_EXPERIMENTAL,
                    IntPtr.Zero,
                    0,
                    IntPtr.Zero,
                    0,
                    out _,
                    out _,
                    out failure);
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Attempts to read an SMBus identification array through a size-query IOCTL.
        /// </summary>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="controlCode">The identification IOCTL.</param>
        /// <param name="value">Receives the complete SMBus identification array on success.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the identification array was read.</returns>
        private static bool TryReadSMBusIdentificationResults(
            NativeHardwareBackend backend, uint controlCode, out IReadOnlyList<SMBusIdentificationResult> value, out DriverIoctlFailure? failure)
        {
            value   = Array.Empty<SMBusIdentificationResult>();
            failure = null;

            if (!TryAcquireSMBusAccess(backend, controlCode, out var guard, out _, out failure))
            {
                return false;
            }

            using (guard)
            {
                var structSize = Marshal.SizeOf<SMBusIdentificationResult>();
                DriverIoctlFailure? lastFailure = null;

                // Enumeration is a size/query pair because firmware discovery can change the result count concurrently.
                for (int attempt = 0; attempt < SMBusSnapshotMaximumAttempts; ++attempt)
                {
                    var sizeQuerySucceeded = backend.TryControlObserved(
                        controlCode,
                        IntPtr.Zero,
                        0,
                        IntPtr.Zero,
                        0,
                        out var requiredSize,
                        out var errorCode,
                        out failure);

                    if (!sizeQuerySucceeded)
                    {
                        if (errorCode != Win32ErrorCodes.MoreData)
                        {
                            return false;
                        }
                    }

                    if (requiredSize == 0)
                    {
                        failure = null;

                        return true;
                    }

                    if (requiredSize > int.MaxValue || requiredSize % (uint)structSize != 0)
                    {
                        failure = backend.ReportInvalidIoctlResponse(controlCode, 0, 0, requiredSize);

                        return false;
                    }

                    var ptr = Marshal.AllocHGlobal((int)requiredSize);

                    try
                    {
                        if (!backend.TryControlObserved(
                            controlCode,
                            IntPtr.Zero,
                            0,
                            ptr,
                            requiredSize,
                            out var bytesReturned,
                            out errorCode,
                            out failure))
                        {
                            if (errorCode == Win32ErrorCodes.InsufficientBuffer || errorCode == Win32ErrorCodes.MoreData)
                            {
                                lastFailure = failure;
                                continue;
                            }

                            return false;
                        }

                        if (bytesReturned == 0)
                        {
                            failure = null;

                            return true;
                        }

                        if (bytesReturned > requiredSize || bytesReturned % (uint)structSize != 0)
                        {
                            failure = backend.ReportInvalidIoctlResponse(controlCode, 0, requiredSize, bytesReturned);

                            return false;
                        }

                        var count = checked((int)(bytesReturned / (uint)structSize));
                        var list  = new List<SMBusIdentificationResult>(count);

                        for (int i = 0; i < count; ++i)
                        {
                            list.Add(Marshal.PtrToStructure<SMBusIdentificationResult>(IntPtr.Add(ptr, i * structSize)));
                        }

                        value = list;

                        return true;
                    }
                    finally
                    {
                        Marshal.FreeHGlobal(ptr);
                    }
                }

                failure = lastFailure;

                return false;
            }
        }

        /// <summary>
        /// Attempts to acquire SMBus access.
        /// </summary>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="controlCode">The I/O control code protected by the mutex.</param>
        /// <param name="guard">Receives the acquired guard.</param>
        /// <param name="errorCode">Receives the native error code.</param>
        /// <param name="failure">Receives the timeout failure.</param>
        /// <returns>Whether the mutex was acquired.</returns>
        private static bool TryAcquireSMBusAccess(
            NativeHardwareBackend backend,
            uint controlCode,
            out IDisposable guard,
            out int errorCode,
            out DriverIoctlFailure? failure)
        {
            return TryAcquireAccess(
                HardwareAccessLock.SMBus,
                backend,
                controlCode,
                out guard,
                out errorCode,
                out failure);
        }

        /// <summary>
        /// Converts an access-lock timeout into the ordinary observable I/O failure contract.
        /// </summary>
        /// <param name="accessLock">The lock domain required by the request.</param>
        /// <param name="backend">The backend that records an observable timeout failure.</param>
        /// <param name="controlCode">The I/O control code protected by the mutex.</param>
        /// <param name="guard">Receives the acquired guard, or <see langword="null"/> on timeout.</param>
        /// <param name="errorCode">Receives the platform-specific timeout code or the success code.</param>
        /// <param name="failure">Receives the timeout failure, or <see langword="null"/> after acquisition.</param>
        /// <returns><see langword="true"/> when the required access mutex was acquired.</returns>
        private static bool TryAcquireAccess(
            HardwareAccessLock accessLock,
            NativeHardwareBackend backend,
            uint controlCode,
            out IDisposable guard,
            out int errorCode,
            out DriverIoctlFailure? failure)
        {
            try
            {
                guard     = backend == null
                    ? DriverHardwareAccessMutexes.Acquire(accessLock)
                    : backend.AcquireHardwareAccess(accessLock);
                errorCode = Win32ErrorCodes.Success;
                failure   = null;

                return true;
            }
            catch (TimeoutException)
            {
                // Translate the synchronization failure into the native error family expected by the active
                // backend, keeping the public Try-method contract platform-neutral.
                guard     = null;
                errorCode = OS.IsWindows()
                    ? Win32ErrorCodes.Timeout
                    : LinuxErrorCodes.TimedOut;

                failure = DriverIoctlFailure.FromAccessMutexTimeout(controlCode, errorCode);

                backend?.AdoptIoctlFailure(failure);

                DriverLog.Warn("The hardware operation was aborted because the access mutex timed out.");

                return false;
            }
        }

        /// <summary>
        /// Executes a hardware address-space request under its required access lock.
        /// </summary>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="packet">The request and response packet.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether the operation succeeded.</returns>
        private static bool TryHardwareAccess(NativeHardwareBackend backend, ref DriverHardwareAccessPacket packet, out DriverIoctlFailure? failure)
        {
            var accessLock = DriverHardwareAccessMutexes.GetAddressSpaceLock(packet.Space);

            if (!accessLock.HasValue)
            {
                return TryHardwareAccessUnlocked(backend, ref packet, out failure);
            }

            if (!TryAcquireAccess(accessLock.Value, backend, IOCTL_HAWK_HARDWARE_ACCESS, out var guard, out _, out failure))
            {
                return false;
            }

            using (guard)
            {
                return TryHardwareAccessUnlocked(backend, ref packet, out failure);
            }
        }

        /// <summary>
        /// Exchanges a hardware address-space packet with the driver.
        /// </summary>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="packet">The request and response packet.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether the operation succeeded.</returns>
        private static bool TryHardwareAccessUnlocked(NativeHardwareBackend backend, ref DriverHardwareAccessPacket packet, out DriverIoctlFailure? failure)
        {
            var size = (uint)Marshal.SizeOf<DriverHardwareAccessPacket>();

            var succeeded = backend.TryControlObserved(
                IOCTL_HAWK_HARDWARE_ACCESS,
                ref packet,
                size,
                ref packet,
                size,
                out var bytesReturned,
                out _,
                out failure);

            if (succeeded && bytesReturned < size)
            {
                failure = backend.ReportInvalidIoctlResponse(IOCTL_HAWK_HARDWARE_ACCESS, size, size, bytesReturned);

                return false;
            }

            return succeeded;
        }

        #endregion
    }
}
