// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.API;
using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Implements CPU hardware-access operations for an open driver device.
    /// </summary>
    public sealed partial class DriverDevice
    {
        #region Public
        /// <summary>
        /// Attempts to read the thermal register of a recognized Intel PCH.
        /// </summary>
        /// <param name="packet">Receives the raw register and hardware identity.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns>Whether the read completed successfully.</returns>
        public bool TryReadIntelPchTemperature(out CPUIntelPchTemperaturePacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelPchTemperature(Handle, out packet, out failure);
        }

        /// <summary>
        /// Attempts to execute CPUID.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="leaf">The CPUID leaf to query.</param>
        /// <param name="subleaf">The CPUID subleaf to query.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryExecuteCPUID(CPULogicalProcessorTarget target, uint leaf, uint subleaf, out CPUCpuidPacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryExecuteCPUID(Handle, target, leaf, subleaf, out packet, out failure);
        }

        /// <summary>
        /// Attempts to read MSR.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadMSR(CPULogicalProcessorTarget target, uint register, out ulong value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadMSR(Handle, target, register, out value, out failure);
        }

        /// <summary>
        /// Reads the requested model-specific registers on one logical processor.
        /// </summary>
        /// <param name="target">The processor shared by all reads.</param>
        /// <param name="registers">The register addresses in request order.</param>
        /// <param name="results">Receives one result per requested register on batch success.</param>
        /// <param name="failure">Receives a batch-level I/O control failure, if any.</param>
        /// <returns>Whether the batch returned results; each result reports whether its read succeeded.</returns>
        /// <exception cref="ArgumentOutOfRangeException"><paramref name="registers"/> is empty or exceeds <see cref="DriverAPI.MaximumMSRReadBatchCount"/>.</exception>
        /// <exception cref="ArgumentException"><paramref name="results"/> cannot hold all requested results.</exception>
        /// <exception cref="ObjectDisposedException">The device is disposed.</exception>
        public bool TryReadMSRs(
            CPULogicalProcessorTarget target,
            ReadOnlySpan<uint> registers,
            Span<CPUMsrReadResult> results,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadMSRs(Handle, target, registers, results, out failure);
        }

        /// <summary>
        /// Attempts to write MSR.
        /// </summary>
        /// <param name="target">The logical processor targeted by the operation.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">The value to write to the target device or register.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryWriteMSR(CPULogicalProcessorTarget target, uint register, ulong value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteMSR(Handle, target, register, value, out failure);
        }

        /// <summary>
        /// Reads an Intel MCHBAR register.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadIntelMCHBAR(CPUIntelMchbarReadPacket packet, out ulong value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelMCHBAR(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Retrieves the AMD PMT configuration for a host bridge.
        /// </summary>
        /// <param name="hostBridgeIndex">The AMD host-bridge index.</param>
        /// <param name="packet">When this method returns, contains the packet result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryGetAmdPMTConfiguration(uint hostBridgeIndex, out CPUAmdPmtConfigurationPacket packet, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryGetAmdPMTConfiguration(Handle, hostBridgeIndex, out packet, out failure);
        }

        /// <summary>
        /// Reads an AMD SMN register.
        /// </summary>
        /// <param name="hostBridgeIndex">The AMD host-bridge index.</param>
        /// <param name="register">The hardware register addressed by the operation.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadAmdSMN(uint hostBridgeIndex, uint register, out uint value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdSMN(Handle, hostBridgeIndex, register, out value, out failure);
        }

        /// <summary>
        /// Reads AMD PCI configuration space.
        /// </summary>
        /// <param name="bus">The PCI bus number.</param>
        /// <param name="device">The device involved in the operation.</param>
        /// <param name="function">The PCI function number.</param>
        /// <param name="offset">The zero-based byte offset at which processing begins.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadAmdPciConfig(byte bus, byte device, byte function, ushort offset, byte width, out uint value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdPciConfig(Handle, bus, device, function, offset, width, out value, out failure);
        }

        /// <summary>
        /// Reads an AMD legacy thermtrip register.
        /// </summary>
        /// <param name="cpuIndex">The processor index.</param>
        /// <param name="coreIndex">The processor core index.</param>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadAmdLegacyThermtrip(uint cpuIndex, uint coreIndex, out uint value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdLegacyThermtrip(Handle, cpuIndex, coreIndex, out value, out failure);
        }

        /// <summary>
        /// Reads AMD legacy C-state residency.
        /// </summary>
        /// <param name="value">When this method returns, contains the value result.</param>
        /// <param name="failure">Receives the failed I/O control request, if any.</param>
        /// <returns><see langword="true"/> when the operation succeeds; otherwise, <see langword="false"/>.</returns>
        public bool TryReadAmdLegacyCstateResidency(out uint value, out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdLegacyCstateResidency(Handle, out value, out failure);
        }

        /// <summary>
        /// Measures a processor clock or performance counter.
        /// </summary>
        /// <param name="target">The target logical processor.</param>
        /// <param name="kind">The clock or performance counter to measure.</param>
        /// <param name="durationMicroseconds">The measurement duration in microseconds.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryMeasureCPUClock(
            CPULogicalProcessorTarget target,
            CPUClockMeasurementKind kind,
            uint durationMicroseconds,
            out CPUClockMeasurementPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryMeasureCPUClock(Handle, target, kind, durationMicroseconds, out value, out failure);
        }

        /// <summary>
        /// Measures last-level cache misses on an Intel processor.
        /// </summary>
        /// <param name="target">The target logical processor.</param>
        /// <param name="durationMicroseconds">The measurement duration in microseconds.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryMeasureIntelLastLevelCacheMisses(
            CPULogicalProcessorTarget target,
            uint durationMicroseconds,
            out CPUClockMeasurementPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryMeasureIntelLastLevelCacheMisses(Handle, target, durationMicroseconds, out value, out failure);
        }

        /// <summary>
        /// Reads the Intel overclocking mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadIntelOcMailbox(
            CPUIntelOcMailboxPacket packet,
            out CPUIntelOcMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelOcMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Writes the Intel overclocking mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteIntelOcMailbox(
            CPUIntelOcMailboxPacket packet,
            out CPUIntelOcMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteIntelOcMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Reads the Intel BIOS mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadIntelBiosMailbox(
            CPUIntelBiosMailboxPacket packet,
            out CPUIntelBiosMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelBiosMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Writes the Intel BIOS mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteIntelBiosMailbox(
            CPUIntelBiosMailboxPacket packet,
            out CPUIntelBiosMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteIntelBiosMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Reads the Intel MCHBAR mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadIntelMCHBARMailbox(
            CPUIntelMchbarMailboxPacket packet,
            out CPUIntelMchbarMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelMCHBARMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Writes the Intel MCHBAR mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteIntelMCHBARMailbox(
            CPUIntelMchbarMailboxPacket packet,
            out CPUIntelMchbarMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteIntelMCHBARMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Reads the Intel PCI mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadIntelPCIMailbox(
            CPUIntelPciMailboxPacket packet,
            out CPUIntelPciMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelPCIMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Writes the Intel PCI mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteIntelPCIMailbox(
            CPUIntelPciMailboxPacket packet,
            out CPUIntelPciMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteIntelPCIMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Reads the Intel DMR mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadIntelDMRMailbox(
            CPUIntelDmrMailboxPacket packet,
            out CPUIntelDmrMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelDMRMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Writes the Intel DMR mailbox.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteIntelDMRMailbox(
            CPUIntelDmrMailboxPacket packet,
            out CPUIntelDmrMailboxPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteIntelDMRMailbox(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Reads an Intel sideband register.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadIntelSideband(
            CPUIntelSidebandPacket packet,
            out uint value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadIntelSideband(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Reads an AMD PMT table.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadAmdPMT(
            ref CPUAmdPmtReadPacket packet,
            out byte[] value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdPMT(Handle, ref packet, out value, out failure);
        }

        /// <summary>
        /// Writes an AMD SMN register.
        /// </summary>
        /// <param name="hostBridgeIndex">The AMD host-bridge index.</param>
        /// <param name="register">The target register address.</param>
        /// <param name="value">The value to write.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteAmdSMN(
            uint hostBridgeIndex,
            uint register,
            uint value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteAmdSMN(Handle, hostBridgeIndex, register, value, out failure);
        }

        /// <summary>
        /// Executes an AMD SMU command.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryExecuteAmdSMUCommand(
            CPUAmdSmuPacket packet,
            out CPUAmdSmuPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryExecuteAmdSMUCommand(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Reads an AMD FCH register.
        /// </summary>
        /// <param name="register">The target register address.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadAmdFCH(
            ushort register,
            byte width,
            out uint value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadAmdFCH(Handle, register, width, out value, out failure);
        }

        /// <summary>
        /// Writes an AMD FCH register.
        /// </summary>
        /// <param name="register">The target register address.</param>
        /// <param name="width">The register-access width in bytes.</param>
        /// <param name="value">The value to write.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryWriteAmdFCH(
            ushort register,
            byte width,
            uint value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryWriteAmdFCH(Handle, register, width, value, out failure);
        }

        /// <summary>
        /// Reads the platform communications channel table.
        /// </summary>
        /// <param name="subspaceIndex">The index of the selected subspace.</param>
        /// <param name="regionOffset">The offset within the selected region.</param>
        /// <param name="length">The number of bytes to read.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadPCCT(
            uint subspaceIndex,
            uint regionOffset,
            uint length,
            out byte[] value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadPCCT(Handle, subspaceIndex, regionOffset, length, out value, out failure);
        }

        /// <summary>
        /// Reads the TPM initialization-protection register.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryReadTPMIPLR(
            CPUTpmiPlrPacket packet,
            out CPUTpmiPlrPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryReadTPMIPLR(Handle, packet, out value, out failure);
        }

        /// <summary>
        /// Clears the TPM initialization-protection register.
        /// </summary>
        /// <param name="packet">The request packet exchanged with the driver.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryClearTPMIPLR(
            CPUTpmiPlrPacket packet,
            out CPUTpmiPlrPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryClearTPMIPLR(Handle, packet, out value, out failure);
        }

        #endregion
    }
}
