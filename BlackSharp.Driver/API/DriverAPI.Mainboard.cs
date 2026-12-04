// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Synchronization;
using System.Runtime.InteropServices;
using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32        = BlackSharp.Core.Interop.Windows.Native.Kernel32;
using Win32ErrorCodes = BlackSharp.Core.Interop.Windows.Win32ErrorCodes;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides mainboard chip device I/O control operations exposed by the BlackSharp driver.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Defines the fixed mainboard chip snapshot maximum attempts value used by this component.
        /// </summary>
        private const int MainboardChipSnapshotMaximumAttempts = 4;

        /// <summary>
        /// Identifies the MAINBOARD CHIP DETECT device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_MAINBOARD_CHIP_DETECT = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x00,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the MAINBOARD CHIP IDENTIFY device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_MAINBOARD_CHIP_IDENTIFY = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x01,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        /// <summary>
        /// Identifies the MAINBOARD CHIP REGISTER ACCESS device I/O control code.
        /// </summary>
        private static readonly uint IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_MAINBOARD_CHIP_BASE + 0x02,
            IoControlMethod.Buffered,
            IoControlAccess.Read | IoControlAccess.Write);

        #endregion

        #region Public

        /// <summary>
        /// Detects supported mainboard monitoring chips.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryDetectMainboardChips(
            NativeHardwareBackend backend,
            out uint value,
            out DriverIoctlFailure? failure)
        {
            value = default;

            // Detection enters Super I/O configuration modes and must not overlap sensor traffic on the ISA bus.
            // Super I/O index/data ports are shared machine resources and must be serialized across callers.
            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_MAINBOARD_CHIP_DETECT,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                const uint outBufferSize = sizeof(uint);

                if (!backend.TryControlObserved(IOCTL_MAINBOARD_CHIP_DETECT, ref value, outBufferSize, out var bytesReturned, out _, out failure))
                {
                    value = default;

                    return false;
                }

                if (bytesReturned < outBufferSize)
                {
                    failure = backend.ReportInvalidIoctlResponse(IOCTL_MAINBOARD_CHIP_DETECT, 0, outBufferSize, bytesReturned);

                    value = default;

                    return false;
                }

                return true;
            }
        }

        /// <summary>
        /// Retrieves identification results for detected mainboard monitoring chips.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryGetMainboardChipIdentificationResults(
            NativeHardwareBackend backend,
            out IReadOnlyList<MainboardChipInfo> value,
            out DriverIoctlFailure? failure)
        {
            value   = Array.Empty<MainboardChipInfo>();
            failure = null;

            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_MAINBOARD_CHIP_IDENTIFY,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                var structSize = Marshal.SizeOf<MainboardChipInfo>();
                DriverIoctlFailure? lastFailure = null;

                // Query the byte count before allocating; retry when the driver snapshot grows between the two IOCTL calls.
                for (int attempt = 0; attempt < MainboardChipSnapshotMaximumAttempts; ++attempt)
                {
                    var sizeQuerySucceeded = backend.TryControlObserved(
                        IOCTL_MAINBOARD_CHIP_IDENTIFY,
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
                        failure = backend.ReportInvalidIoctlResponse(IOCTL_MAINBOARD_CHIP_IDENTIFY, 0, 0, requiredSize);

                        return false;
                    }

                    var ptr = Marshal.AllocHGlobal((int)requiredSize);

                    try
                    {
                        if (!backend.TryControlObserved(
                            IOCTL_MAINBOARD_CHIP_IDENTIFY,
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
                            failure = backend.ReportInvalidIoctlResponse(IOCTL_MAINBOARD_CHIP_IDENTIFY, 0, requiredSize, bytesReturned);

                            return false;
                        }

                        var count = checked((int)(bytesReturned / (uint)structSize));
                        var list = new List<MainboardChipInfo>(count);

                        for (int i = 0; i < count; ++i)
                        {
                            list.Add(Marshal.PtrToStructure<MainboardChipInfo>(IntPtr.Add(ptr, i * structSize)));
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
        /// Reads a register from a mainboard monitoring chip.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="registerIndex">The register address within the selected chip space.</param>
        /// <param name="bank">The register bank.</param>
        /// <param name="flags">The register-access flags.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadMainboardChipRegister(
            NativeHardwareBackend backend,
            uint chipIndex,
            MainboardChipRegisterSpace space,
            byte registerIndex,
            byte bank,
            MainboardChipRegisterAccessFlags flags,
            out byte value,
            out DriverIoctlFailure? failure)
        {
            value = default;

            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                if (bank != 0)
                {
                    // A nonzero bank is meaningful only when the packet explicitly enables bank selection.
                    flags |= MainboardChipRegisterAccessFlags.UseBank;
                }

                var packet = MainboardChipRegisterAccessPacket.Create(
                    chipIndex,
                    space,
                    MainboardChipRegisterOperation.Read,
                    registerIndex,
                    bank,
                    flags);

                var size = (uint)Marshal.SizeOf<MainboardChipRegisterAccessPacket>();

                if (!backend.TryControlObserved(
                    IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS,
                    ref packet,
                    size,
                    ref packet,
                    size,
                    out var bytesReturned,
                    out _,
                    out failure))
                {
                    return false;
                }

                // Reject truncated packets before interpreting the driver's in-place response value.
                if (bytesReturned < size)
                {
                    failure = backend.ReportInvalidIoctlResponse(IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS, size, size, bytesReturned);

                    return false;
                }

                value = (byte)(packet.Value & 0xFF);

                return true;
            }
        }

        /// <summary>
        /// Writes a mainboard-chip register.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="chipIndex">The index of the detected mainboard monitoring chip.</param>
        /// <param name="space">The target hardware address space.</param>
        /// <param name="registerIndex">The register address within the selected chip space.</param>
        /// <param name="value">The value to write.</param>
        /// <param name="bank">The register bank.</param>
        /// <param name="flags">The register-access flags.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteMainboardChipRegister(
            NativeHardwareBackend backend,
            uint chipIndex,
            MainboardChipRegisterSpace space,
            byte registerIndex,
            byte value,
            byte bank,
            MainboardChipRegisterAccessFlags flags,
            out DriverIoctlFailure? failure)
        {
            if (!TryAcquireAccess(
                HardwareAccessLock.IsaBus,
                backend,
                IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                if (bank != 0)
                {
                    flags |= MainboardChipRegisterAccessFlags.UseBank;
                }

                var packet = MainboardChipRegisterAccessPacket.Create(
                    chipIndex,
                    space,
                    MainboardChipRegisterOperation.Write,
                    registerIndex,
                    bank,
                    flags,
                    value);

                var size = (uint)Marshal.SizeOf<MainboardChipRegisterAccessPacket>();

                return backend.TryControlObserved(IOCTL_MAINBOARD_CHIP_REGISTER_ACCESS, ref packet, size, ref packet, size, out _, out _, out failure);
            }
        }

        #endregion
    }
}
