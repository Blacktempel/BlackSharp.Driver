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

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides CPU-specific device I/O control operations exposed by the BlackSharp driver.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Limits the number of registers in one read-only MSR batch.
        /// </summary>
        public const int MaximumMSRReadBatchCount = 16;

        /// <summary>
        /// Identifies the CPU AMD FCH read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_FCH_READ               = CreateCPUIoctl(0x00, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU AMD FCH write device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_FCH_WRITE              = CreateCPUIoctl(0x01, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU AMD PCI CONFIG read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_PCI_CONFIG_READ        = CreateCPUIoctl(0x02, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU AMD PMT configuration device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_PMT_CONFIGURATION      = CreateCPUIoctl(0x03, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU AMD PMT read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_PMT_READ               = CreateCPUIoctl(0x04, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU AMD SMN read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_SMN_READ               = CreateCPUIoctl(0x05, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU AMD SMN write device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_SMN_WRITE              = CreateCPUIoctl(0x06, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU AMD SMU command device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_SMU_COMMAND            = CreateCPUIoctl(0x07, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU CPUID device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_CPUID                      = CreateCPUIoctl(0x08, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU Intel BIOS MAILBOX read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_BIOS_MAILBOX_READ    = CreateCPUIoctl(0x09, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU Intel BIOS MAILBOX write device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_BIOS_MAILBOX_WRITE   = CreateCPUIoctl(0x0A, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU Intel DMR MAILBOX read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_DMR_MAILBOX_READ     = CreateCPUIoctl(0x0B, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU Intel DMR MAILBOX write device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_DMR_MAILBOX_WRITE    = CreateCPUIoctl(0x0C, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU Intel MCHBAR MAILBOX read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_MCHBAR_MAILBOX_READ  = CreateCPUIoctl(0x0D, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU Intel MCHBAR MAILBOX write device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_MCHBAR_MAILBOX_WRITE = CreateCPUIoctl(0x0E, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU Intel MCHBAR read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_MCHBAR_READ          = CreateCPUIoctl(0x0F, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU Intel OC MAILBOX read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_OC_MAILBOX_READ      = CreateCPUIoctl(0x10, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU Intel OC MAILBOX write device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_OC_MAILBOX_WRITE     = CreateCPUIoctl(0x11, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU Intel PCI MAILBOX read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_PCI_MAILBOX_READ     = CreateCPUIoctl(0x12, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU Intel PCI MAILBOX write device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_PCI_MAILBOX_WRITE    = CreateCPUIoctl(0x13, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU Intel SIDEBAND read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_SIDEBAND_READ        = CreateCPUIoctl(0x14, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU MEASURE CLOCK device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_MEASURE_CLOCK              = CreateCPUIoctl(0x15, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU PCCT read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_PCCT_READ                  = CreateCPUIoctl(0x16, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU AMD LEGACY THERMTRIP read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_LEGACY_THERMTRIP_READ  = CreateCPUIoctl(0x17, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU read MSR device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_READ_MSR                   = CreateCPUIoctl(0x18, IoControlAccess.Read);

        /// <summary>
        /// Selects the read-only batch for model-specific registers.
        /// </summary>
        static readonly uint IOCTL_CPU_READ_MSR_BATCH             = CreateCPUIoctl(0x1E, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU TPMI CLEAR device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_TPMI_CLEAR                 = CreateCPUIoctl(0x19, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU TPMI read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_TPMI_READ                  = CreateCPUIoctl(0x1A, IoControlAccess.Read);

        /// <summary>
        /// Identifies the CPU write MSR device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_WRITE_MSR                  = CreateCPUIoctl(0x1B, IoControlAccess.Write);

        /// <summary>
        /// Identifies the CPU AMD LEGACY CSTATE read device I/O control code.
        /// </summary>
        static readonly uint IOCTL_CPU_AMD_LEGACY_CSTATE_READ     = CreateCPUIoctl(0x1C, IoControlAccess.Read | IoControlAccess.Write);

        /// <summary>
        /// Reads a recognized Intel PCH thermal register.
        /// </summary>
        static readonly uint IOCTL_CPU_INTEL_PCH_TEMPERATURE_READ = CreateCPUIoctl(0x1D, IoControlAccess.Read);

        /// <summary>
        /// Defines the expected size of AMD PMT maximum table length.
        /// </summary>
        const uint AmdPmtMaximumTableLength = 0x1D00;

        #endregion

        #region Public
        /// <summary>
        /// Attempts to read a supported Intel PCH temperature register through the Windows driver.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">Receives the raw register and the selected layout.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns>Whether a supported PCH register was read.</returns>
        public static bool TryReadIntelPchTemperature(NativeHardwareBackend backend, out CPUIntelPchTemperaturePacket packet, out DriverIoctlFailure? failure)
        {
            packet = CPUIntelPchTemperaturePacket.Create();

            return TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_PCH_TEMPERATURE_READ, ref packet, true, out _, out failure);
        }

        /// <summary>
        /// Attempts to execute CPUID.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="leaf">The CPUID leaf to query.</param>
        /// <param name="subleaf">The CPUID subleaf to query.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryExecuteCPUID(NativeHardwareBackend backend, CPULogicalProcessorTarget target, uint leaf, uint subleaf, out CPUCpuidPacket packet, out DriverIoctlFailure? failure)
        {
            packet = CPUCpuidPacket.Create(target, leaf, subleaf);

            return TryExecuteCPUIoctl(backend, IOCTL_CPU_CPUID, ref packet, true, out _, out failure);
        }

        /// <summary>
        /// Attempts to read MSR.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadMSR(NativeHardwareBackend backend, CPULogicalProcessorTarget target, uint register, out ulong value, out DriverIoctlFailure? failure)
        {
            var packet = CPUMsrPacket.Create(target, register);

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_READ_MSR, ref packet, true, out _, out failure);

            value = packet.Value;

            return succeeded;
        }

        /// <summary>
        /// Reads a set of model-specific registers on one logical processor.
        /// </summary>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="target">The processor shared by all reads.</param>
        /// <param name="registers">The register addresses in request order.</param>
        /// <param name="results">Receives one result per requested register on batch success.</param>
        /// <param name="failure">Receives a batch-level I/O control failure, if any.</param>
        /// <returns>Whether the batch returned results; each result reports whether its read succeeded.</returns>
        /// <exception cref="ArgumentOutOfRangeException"><paramref name="registers"/> is empty or exceeds <see cref="MaximumMSRReadBatchCount"/>.</exception>
        /// <exception cref="ArgumentException"><paramref name="results"/> cannot hold all requested results.</exception>
        public static unsafe bool TryReadMSRs(
            NativeHardwareBackend backend,
            CPULogicalProcessorTarget target,
            ReadOnlySpan<uint> registers,
            Span<CPUMsrReadResult> results,
            out DriverIoctlFailure? failure)
        {
            if (registers.IsEmpty || registers.Length > MaximumMSRReadBatchCount)
            {
                throw new ArgumentOutOfRangeException(nameof(registers));
            }

            if (results.Length < registers.Length)
            {
                throw new ArgumentException("The result span must hold all requested registers.", nameof(results));
            }

            if (!TryAcquireAccess(
                HardwareAccessLock.CPU,
                backend,
                IOCTL_CPU_READ_MSR_BATCH,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                // Allocate the batch header and requested result entries in one stack buffer for the request and response.
                var size = sizeof(CPUMsrReadBatchHeader) + registers.Length * sizeof(CPUMsrReadResult);
                byte* buffer = stackalloc byte[size];

                var header  = (CPUMsrReadBatchHeader*)buffer;
                var entries = (CPUMsrReadResult*)(buffer + sizeof(CPUMsrReadBatchHeader));

                *header = new CPUMsrReadBatchHeader
                {
                    Size    = (uint)size,
                    Version = InteropConstants.CPU_ACCESS_VERSION,
                    Target  = target,
                    Count   = (uint)registers.Length,
                };

                // Write each requested address and initialize its output fields.
                for (int i = 0; i < registers.Length; ++i)
                {
                    entries[i] = new CPUMsrReadResult(registers[i], 0, 0);
                }

                if (!backend.TryControlObserved(
                    IOCTL_CPU_READ_MSR_BATCH,
                    (IntPtr)buffer,
                    (uint)size,
                    (IntPtr)buffer,
                    (uint)size,
                    out var bytesReturned,
                    out _,
                    out failure))
                {
                    return false;
                }

                if (bytesReturned != size
                 || header->Size != size
                 || header->Version != InteropConstants.CPU_ACCESS_VERSION
                 || header->Target.Group != target.Group
                 || header->Target.Number != target.Number
                 || header->Count != registers.Length)
                {
                    failure = backend.ReportInvalidIoctlResponse(IOCTL_CPU_READ_MSR_BATCH, (uint)size, (uint)size, bytesReturned);

                    return false;
                }

                // Validate every returned address before exposing any result to the caller.
                for (int i = 0; i < registers.Length; ++i)
                {
                    if (entries[i].Register != registers[i])
                    {
                        failure = backend.ReportInvalidIoctlResponse(IOCTL_CPU_READ_MSR_BATCH, (uint)size, (uint)size, bytesReturned);

                        return false;
                    }
                }

                new ReadOnlySpan<CPUMsrReadResult>(entries, registers.Length).CopyTo(results);

                return true;
            }
        }

        /// <summary>
        /// Attempts to write MSR.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryWriteMSR(NativeHardwareBackend backend, CPULogicalProcessorTarget target, uint register, ulong value, out DriverIoctlFailure? failure)
        {
            var packet = CPUMsrPacket.Create(target, register, value);

            return TryExecuteCPUIoctl(backend, IOCTL_CPU_WRITE_MSR, ref packet, false, out _, out failure);
        }

        /// <summary>
        /// Reads an Intel MCHBAR register.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadIntelMCHBAR(NativeHardwareBackend backend, CPUIntelMchbarReadPacket packet, out ulong value, out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_MCHBAR_READ, ref packet, true, out _, out failure);

            value = packet.Value;

            return succeeded;
        }

        /// <summary>
        /// Retrieves the AMD PMT configuration for a host bridge.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="hostBridgeIndex">The AMD host-bridge index.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryGetAmdPMTConfiguration(NativeHardwareBackend backend, uint hostBridgeIndex, out CPUAmdPmtConfigurationPacket packet, out DriverIoctlFailure? failure)
        {
            packet = CPUAmdPmtConfigurationPacket.Create(hostBridgeIndex);

            return TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_PMT_CONFIGURATION, ref packet, true, out _, out failure);
        }

        /// <summary>
        /// Reads an AMD SMN register.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="hostBridgeIndex">The AMD host-bridge index.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadAmdSMN(NativeHardwareBackend backend, uint hostBridgeIndex, uint register, out uint value, out DriverIoctlFailure? failure)
        {
            var packet = CPUAmdSmnPacket.Create(hostBridgeIndex, register);

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_SMN_READ, ref packet, true, out _, out failure);

            value = packet.Value;

            return succeeded;
        }

        /// <summary>
        /// Reads AMD PCI configuration space.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadAmdPciConfig(NativeHardwareBackend backend, byte bus, byte device, byte function, ushort offset, byte width, out uint value, out DriverIoctlFailure? failure)
        {
            var packet = CPUAmdPciConfigPacket.Create(bus, device, function, offset, width);

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_PCI_CONFIG_READ, ref packet, true, out _, out failure);

            value = packet.Value;

            return succeeded;
        }

        /// <summary>
        /// Reads an AMD legacy thermtrip register.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="cpuIndex">The processor index.</param>
        /// <param name="coreIndex">The processor core index.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadAmdLegacyThermtrip(NativeHardwareBackend backend, uint cpuIndex, uint coreIndex, out uint value, out DriverIoctlFailure? failure)
        {
            var packet = CPUAmdLegacyThermtripPacket.Create(cpuIndex, coreIndex);

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_LEGACY_THERMTRIP_READ, ref packet, true, out _, out failure);

            value = packet.Value;

            return succeeded;
        }

        /// <summary>
        /// Reads AMD legacy C-state residency.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public static bool TryReadAmdLegacyCstateResidency(NativeHardwareBackend backend, out uint value, out DriverIoctlFailure? failure)
        {
            var packet = CPUAmdLegacyCstateResidencyPacket.Create();

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_LEGACY_CSTATE_READ, ref packet, true, out _, out failure);

            value = packet.Value;

            return succeeded;
        }

        /// <summary>
        /// Measures a processor clock or performance counter.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="target">The target logical processor.</param>
        /// <param name="kind">The clock or performance counter to measure.</param>
        /// <param name="durationMicroseconds">The measurement duration in microseconds.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryMeasureCPUClock(
            NativeHardwareBackend backend,
            CPULogicalProcessorTarget target,
            CPUClockMeasurementKind kind,
            uint durationMicroseconds,
            out CPUClockMeasurementPacket value,
            out DriverIoctlFailure? failure)
        {
            var packet = CPUClockMeasurementPacket.Create(target, kind, durationMicroseconds);

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_MEASURE_CLOCK, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Measures last-level cache misses on an Intel processor.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="target">The target logical processor.</param>
        /// <param name="durationMicroseconds">The measurement duration in microseconds.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryMeasureIntelLastLevelCacheMisses(
            NativeHardwareBackend backend,
            CPULogicalProcessorTarget target,
            uint durationMicroseconds,
            out CPUClockMeasurementPacket value,
            out DriverIoctlFailure? failure)
        {
            return TryMeasureCPUClock(backend, target, CPUClockMeasurementKind.IntelLastLevelCacheMisses, durationMicroseconds, out value, out failure);
        }

        /// <summary>
        /// Reads the Intel overclocking mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadIntelOcMailbox(
            NativeHardwareBackend backend,
            CPUIntelOcMailboxPacket packet,
            out CPUIntelOcMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_OC_MAILBOX_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Writes the Intel overclocking mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteIntelOcMailbox(
            NativeHardwareBackend backend,
            CPUIntelOcMailboxPacket packet,
            out CPUIntelOcMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_OC_MAILBOX_WRITE, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Reads the Intel BIOS mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadIntelBiosMailbox(
            NativeHardwareBackend backend,
            CPUIntelBiosMailboxPacket packet,
            out CPUIntelBiosMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_BIOS_MAILBOX_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Writes the Intel BIOS mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteIntelBiosMailbox(
            NativeHardwareBackend backend,
            CPUIntelBiosMailboxPacket packet,
            out CPUIntelBiosMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_BIOS_MAILBOX_WRITE, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Reads the Intel MCHBAR mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadIntelMCHBARMailbox(
            NativeHardwareBackend backend,
            CPUIntelMchbarMailboxPacket packet,
            out CPUIntelMchbarMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_MCHBAR_MAILBOX_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Writes the Intel MCHBAR mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteIntelMCHBARMailbox(
            NativeHardwareBackend backend,
            CPUIntelMchbarMailboxPacket packet,
            out CPUIntelMchbarMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_MCHBAR_MAILBOX_WRITE, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Reads the Intel PCI mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadIntelPCIMailbox(
            NativeHardwareBackend backend,
            CPUIntelPciMailboxPacket packet,
            out CPUIntelPciMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_PCI_MAILBOX_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Writes the Intel PCI mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteIntelPCIMailbox(
            NativeHardwareBackend backend,
            CPUIntelPciMailboxPacket packet,
            out CPUIntelPciMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_PCI_MAILBOX_WRITE, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Reads the Intel DMR mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadIntelDMRMailbox(
            NativeHardwareBackend backend,
            CPUIntelDmrMailboxPacket packet,
            out CPUIntelDmrMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_DMR_MAILBOX_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Writes the Intel DMR mailbox.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteIntelDMRMailbox(
            NativeHardwareBackend backend,
            CPUIntelDmrMailboxPacket packet,
            out CPUIntelDmrMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_DMR_MAILBOX_WRITE, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Reads an Intel sideband register.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadIntelSideband(
            NativeHardwareBackend backend,
            CPUIntelSidebandPacket packet,
            out uint value,
            out DriverIoctlFailure? failure)
        {
            packet.Operation = CPURegisterOperation.Read;

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_INTEL_SIDEBAND_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet.Value : default;

            return succeeded;
        }

        /// <summary>
        /// Reads an AMD PMT table.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadAmdPMT(
            NativeHardwareBackend backend,
            ref CPUAmdPmtReadPacket packet,
            out byte[] value,
            out DriverIoctlFailure? failure)
        {
            if (!TryExecuteCPUBlockRead(backend, IOCTL_CPU_AMD_PMT_READ, ref packet, AmdPmtMaximumTableLength, out value, out failure, false))
            {
                return false;
            }

            if (packet.TableLength != (uint)value.Length || packet.BytesReturned != (uint)value.Length)
            {
                failure = backend.ReportInvalidIoctlResponse(IOCTL_CPU_AMD_PMT_READ, (uint)Marshal.SizeOf<CPUAmdPmtReadPacket>(), AmdPmtMaximumTableLength, (uint)value.Length);
                value = Array.Empty<byte>();

                return false;
            }

            return true;
        }

        /// <summary>
        /// Writes an AMD SMN register.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="hostBridgeIndex">The AMD host-bridge index.</param>
        /// <param name="register">The target register address.</param>
        /// <param name="value">The value to write.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteAmdSMN(
            NativeHardwareBackend backend,
            uint hostBridgeIndex,
            uint register,
            uint value,
            out DriverIoctlFailure? failure)
        {
            var packet = CPUAmdSmnPacket.Create(hostBridgeIndex, register, value);

            return TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_SMN_WRITE, ref packet, false, out _, out failure);
        }

        /// <summary>
        /// Executes an AMD SMU command.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryExecuteAmdSMUCommand(
            NativeHardwareBackend backend,
            CPUAmdSmuPacket packet,
            out CPUAmdSmuPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_SMU_COMMAND, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Reads an AMD FCH register.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="register">The target register address.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadAmdFCH(
            NativeHardwareBackend backend,
            ushort register,
            byte width,
            out uint value,
            out DriverIoctlFailure? failure)
        {
            var packet = CPUAmdFchPacket.Create(register, width, CPURegisterOperation.Read);

            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_FCH_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet.Value : default;

            return succeeded;
        }

        /// <summary>
        /// Writes an AMD FCH register.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="register">The target register address.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">The value to write.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryWriteAmdFCH(
            NativeHardwareBackend backend,
            ushort register,
            byte width,
            uint value,
            out DriverIoctlFailure? failure)
        {
            var packet = CPUAmdFchPacket.Create(register, width, CPURegisterOperation.Write, value);

            return TryExecuteCPUIoctl(backend, IOCTL_CPU_AMD_FCH_WRITE, ref packet, false, out _, out failure);
        }

        /// <summary>
        /// Reads the platform communications channel table.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="subspaceIndex">The index of the selected subspace.</param>
        /// <param name="regionOffset">The offset within the selected region.</param>
        /// <param name="length">The number of bytes to read.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadPCCT(
            NativeHardwareBackend backend,
            uint subspaceIndex,
            uint regionOffset,
            uint length,
            out byte[] value,
            out DriverIoctlFailure? failure)
        {
            var packet = CPUPcctReadPacket.Create(subspaceIndex, regionOffset, length);

            return TryExecuteCPUBlockRead(backend, IOCTL_CPU_PCCT_READ, ref packet, length, out value, out failure);
        }

        /// <summary>
        /// Reads the TPM initialization-protection register.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryReadTPMIPLR(
            NativeHardwareBackend backend,
            CPUTpmiPlrPacket packet,
            out CPUTpmiPlrPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_TPMI_READ, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        /// <summary>
        /// Clears the TPM initialization-protection register.
        /// </summary>
        /// <param name="backend">The native hardware backend.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public static bool TryClearTPMIPLR(
            NativeHardwareBackend backend,
            CPUTpmiPlrPacket packet,
            out CPUTpmiPlrPacket value,
            out DriverIoctlFailure? failure)
        {
            var succeeded = TryExecuteCPUIoctl(backend, IOCTL_CPU_TPMI_CLEAR, ref packet, true, out _, out failure);

            value = succeeded ? packet : default;

            return succeeded;
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates CPU IOCTL.
        /// </summary>
        /// <param name="functionOffset">The function offset used by the operation.</param>
        /// <param name="access">The I/O control access mode.</param>
        /// <returns>A new CPU IOCTL instance.</returns>
        private static uint CreateCPUIoctl(uint functionOffset, IoControlAccess access)
        {
            return Kernel32.CtlCode(
                InteropConstants.HAWK_DEVICE_TYPE,
                InteropConstants.HAWK_IOCTL_CPU_BASE + functionOffset,
                IoControlMethod.Buffered,
                access);
        }

        /// <summary>
        /// Reads a block of CPU telemetry data.
        /// </summary>
        /// <typeparam name="T">The T type.</typeparam>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <param name="ioctl">The I/O control code.</param>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="length">The number of bytes or entries to process.</param>
        /// <param name="data">Receives the returned data on success.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <param name="requireExactLength">The require exact length used by the operation.</param>
        /// <returns>Whether the block read succeeded.</returns>
        /// <exception cref="ArgumentOutOfRangeException">
        /// Thrown when <paramref name="length"/> is outside the supported range.
        /// </exception>
        private static bool TryExecuteCPUBlockRead<T>(
            NativeHardwareBackend backend,
            uint ioctl,
            ref T packet,
            uint length,
            out byte[] data,
            out DriverIoctlFailure? failure,
            bool requireExactLength = true)
            where T : struct
        {
            data    = Array.Empty<byte>();
            failure = null;

            // Bound block transfers to the driver's fixed packet contract before entering the shared CPU-access critical section.
            if (length == 0 || length > 0x4000)
            {
                throw new ArgumentOutOfRangeException(nameof(length));
            }

            // Aquire the global CPU access mutex to ensure that the driver is not concurrently accessed by multiple threads or processes.
            if (!TryAcquireAccess(
                HardwareAccessLock.CPU,
                backend,
                ioctl,
                out var guard,
                out _,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                NormalizeCPUPacket(ref packet);

                var headerSize = Marshal.SizeOf(typeof(T));
                var totalSize  = checked(headerSize + (int)length);
                var buffer     = Marshal.AllocHGlobal(totalSize);

                bool structureWritten = false;

                try
                {
                    // Zero out the entire buffer to ensure that any padding bytes are cleared before marshalling the structure.
                    for (int i = 0; i < totalSize; ++i)
                    {
                        Marshal.WriteByte(buffer, i, 0);
                    }

                    Marshal.StructureToPtr(packet, buffer, false);

                    structureWritten = true;

                    // Call the driver to perform the operation.
                    var result = backend.TryControlObserved(
                        ioctl,
                        buffer,
                        (uint)headerSize,
                        buffer,
                        (uint)totalSize,
                        out var bytesReturned,
                        out _,
                        out failure);

                    if (!result)
                    {
                        return false;
                    }

                    if (bytesReturned < (uint)headerSize
                     || bytesReturned > (uint)totalSize
                     || (requireExactLength && bytesReturned != (uint)totalSize))
                    {
                        failure = backend.ReportInvalidIoctlResponse(ioctl, (uint)headerSize, (uint)totalSize, bytesReturned);

                        return false;
                    }

                    packet = Marshal.PtrToStructure<T>(buffer);

                    var dataLength = checked((int)bytesReturned - headerSize);
                    data           = new byte[dataLength];

                    Marshal.Copy(IntPtr.Add(buffer, headerSize), data, 0, data.Length);

                    return true;
                }
                finally
                {
                    if (structureWritten)
                    {
                        Marshal.DestroyStructure<T>(buffer);
                    }

                    Marshal.FreeHGlobal(buffer);
                }
            }
        }

        /// <summary>
        /// Normalizes CPU packet.
        /// </summary>
        /// <typeparam name="T">The T type.</typeparam>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        private static void NormalizeCPUPacket<T>(ref T packet)
            where T : struct
        {
            // Keep native ABI validation and resource ownership within the same operation boundary.
            if (typeof(T) == typeof(CPUIntelOcMailboxPacket))
            {
                object value   = packet;
                var    mailbox = (CPUIntelOcMailboxPacket)value;

                if (mailbox.Reserved == null || mailbox.Reserved.Length != 3)
                {
                    mailbox.Reserved = new byte[3];
                }

                packet = (T)(object)mailbox;
            }
            else if (typeof(T) == typeof(CPUAmdSmuPacket))
            {
                object value = packet;
                var    smu   = (CPUAmdSmuPacket)value;

                if (smu.Arguments == null || smu.Arguments.Length != 6)
                {
                    var arguments = new uint[6];

                    if (smu.Arguments != null)
                    {
                        Array.Copy(smu.Arguments, arguments, Math.Min(smu.Arguments.Length, arguments.Length));
                    }

                    smu.Arguments = arguments;
                }

                packet = (T)(object)smu;
            }
            else if (typeof(T) == typeof(CPUAmdPmtReadPacket))
            {
                object value = packet;
                var    pmt   = (CPUAmdPmtReadPacket)value;

                if (pmt.ArgumentRegisters == null || pmt.ArgumentRegisters.Length != 6)
                {
                    var registers = new uint[6];

                    if (pmt.ArgumentRegisters != null)
                    {
                        Array.Copy(pmt.ArgumentRegisters, registers, Math.Min(pmt.ArgumentRegisters.Length, registers.Length));
                    }

                    pmt.ArgumentRegisters = registers;
                }

                packet = (T)(object)pmt;
            }
            else if (typeof(T) == typeof(CPUAmdPmtConfigurationPacket))
            {
                object value         = packet;
                var    configuration = (CPUAmdPmtConfigurationPacket)value;

                if (configuration.ArgumentRegisters == null || configuration.ArgumentRegisters.Length != 6)
                {
                    var registers = new uint[6];

                    if (configuration.ArgumentRegisters != null)
                    {
                        Array.Copy(configuration.ArgumentRegisters, registers, Math.Min(configuration.ArgumentRegisters.Length, registers.Length));
                    }

                    configuration.ArgumentRegisters = registers;
                }

                packet = (T)(object)configuration;
            }
        }

        /// <summary>
        /// Executes a CPU I/O control request with a fixed-size packet.
        /// </summary>
        /// <typeparam name="T">The native packet type.</typeparam>
        /// <param name="backend">The hardware access backend.</param>
        /// <param name="ioctl">The I/O control code.</param>
        /// <param name="packet">The request and response packet.</param>
        /// <param name="hasOutput">Whether a response packet is expected.</param>
        /// <param name="errorCode">Receives the native error code.</param>
        /// <param name="failure">Receives the failed request, or <see langword="null"/> on success.</param>
        /// <returns>Whether the request succeeded and returned a complete response.</returns>
        private static bool TryExecuteCPUIoctl<T>(NativeHardwareBackend backend, uint ioctl, ref T packet, bool hasOutput, out int errorCode, out DriverIoctlFailure? failure)
            where T : struct
        {
            if (!TryAcquireAccess(
                HardwareAccessLock.CPU,
                backend,
                ioctl,
                out var guard,
                out errorCode,
                out failure))
            {
                return false;
            }

            using (guard)
            {
                // Marshal the managed request into the fixed driver ABI and validate the returned byte count before exposing response fields.
                NormalizeCPUPacket(ref packet);

                var size   = Marshal.SizeOf(typeof(T));
                var buffer = Marshal.AllocHGlobal(size);

                bool structureWritten = false;

                try
                {
                    Marshal.StructureToPtr(packet, buffer, false);

                    structureWritten = true;

                    var result = backend.TryControlObserved(
                        ioctl,
                        buffer,
                        (uint)size,
                        hasOutput ? buffer : IntPtr.Zero,
                        hasOutput ? (uint)size : 0,
                        out var bytesReturned,
                        out errorCode,
                        out failure);

                    if (hasOutput && (result || bytesReturned > 0))
                    {
                        packet = Marshal.PtrToStructure<T>(buffer);
                    }

                    if (result && hasOutput && bytesReturned < (uint)size)
                    {
                        failure = backend.ReportInvalidIoctlResponse(ioctl, (uint)size, (uint)size, bytesReturned);

                        return false;
                    }

                    return result;
                }
                finally
                {
                    if (structureWritten)
                    {
                        Marshal.DestroyStructure<T>(buffer);
                    }

                    Marshal.FreeHGlobal(buffer);
                }
            }
        }

        #endregion
    }
}
