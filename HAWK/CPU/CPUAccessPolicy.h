// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <IOCTL.h>

namespace CpuAccessPolicy
{
    /// <summary>
    /// Determines whether the MSR read allowed condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsMsrReadAllowed(const CpuLogicalProcessorTarget& target, uint32 msr);

    /// <summary>
    /// Evaluates MSR batch read permissions using the current logical processor's capabilities.
    /// </summary>
    /// <param name="entries">The requested registers.</param>
    /// <param name="count">The number of entries, at most <c>CpuMsrReadBatchMaximumCount</c>.</param>
    /// <param name="useAmdFamily10CounterPair">Whether the current processor requires paired APERF and MPERF reads.</param>
    /// <returns>A mask with one set bit for each allowed entry, in request order.</returns>
    uint32 GetAllowedMsrReadMaskOnCurrentProcessor(const CpuMsrReadResult* entries, uint32 count, bool& useAmdFamily10CounterPair);

    /// <summary>
    /// Determines whether the MSR write allowed condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsMsrWriteAllowed(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value);

    /// <summary>
    /// Determines whether the clock measurement allowed condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="kind">The kind used by the operation.</param>
    /// <param name="useAmdFamily10CounterPair">Whether this measurement uses AMD Family 10h APERF and MPERF.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsClockMeasurementAllowed(const CpuLogicalProcessorTarget& target, CpuClockMeasurementKind kind, bool& useAmdFamily10CounterPair);

    /// <summary>
    /// Determines whether the Intel oc mailbox command allowed condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="domain">The domain used by the operation.</param>
    /// <param name="parameter">The parameter used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelOcMailboxCommandAllowed(const CpuLogicalProcessorTarget& target, uint8 command, uint8 domain, uint16 parameter, bool write);

    /// <summary>
    /// Determines whether the Intel BIOS mailbox command allowed condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="mailbox">The mailbox used by the operation.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelBiosMailboxCommandAllowed(const CpuLogicalProcessorTarget& target, uint16 mailbox, uint16 command, bool write);

    /// <summary>
    /// Determines whether the Intel sideband register allowed condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="segment">The PCI segment used by the operation.</param>
    /// <param name="bus">The PCI bus used by the operation.</param>
    /// <param name="device">The PCI device used by the operation.</param>
    /// <param name="function">The PCI function used by the operation.</param>
    /// <param name="port">The sideband port used by the operation.</param>
    /// <param name="reg">The reg used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelSidebandRegisterAllowed(
        const CpuLogicalProcessorTarget& target,
        uint16 segment,
        uint8 bus,
        uint8 device,
        uint8 function,
        uint16 port,
        uint16 reg,
        uint8 length);

    /// <summary>
    /// Determines whether the AMD SMN read allowed condition is satisfied.
    /// </summary>
    /// <param name="reg">The reg used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdSmnReadAllowed(uint32 reg);

    /// <summary>
    /// Checks the build policy, register address and requested SMN mode.
    /// </summary>
    /// <param name="reg">The requested SMN register address.</param>
    /// <param name="value">The requested register value.</param>
    /// <returns>True when CPU platform writes are enabled and the request selects the permitted initialization mode.</returns>
    bool IsAmdSmnWriteRequestAllowed(uint32 reg, uint32 value);

    /// <summary>
    /// Checks whether an SMN initialization write preserves bits outside the mode field.
    /// </summary>
    /// <param name="currentValue">The current initialization register value.</param>
    /// <param name="value">The requested initialization register value.</param>
    /// <returns>
    /// <see langword="true"/> when all bits outside the mode field match; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdSmnWriteChangeAllowed(uint32 currentValue, uint32 value);

    /// <summary>
    /// Determines whether the AMD SMU register allowed condition is satisfied.
    /// </summary>
    /// <param name="reg">The reg used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdSmuRegisterAllowed(uint32 reg);

    /// <summary>
    /// Checks a direct AMD SMU command against the current CPU's mailbox policy.
    /// </summary>
    /// <param name="packet">The requested SMU command, argument counts, and mailbox registers.</param>
    /// <returns>True if the current CPU is AMD and its direct command policy accepts the request.</returns>
    bool IsAmdSmuCommandAllowed(const CpuAmdSmuPacket& packet);

    /// <summary>
    /// Checks an AMD PM table read's PCI fields, mailbox registers and CPU-specific command sequence.
    /// </summary>
    /// <param name="packet">The requested PM table read and its mailbox parameters.</param>
    /// <returns>True if the packet matches the supported layout and command profile for the current AMD CPU.</returns>
    bool IsAmdPmtReadAllowed(const CpuAmdPmtReadPacket& packet);

    /// <summary>
    /// Determines whether the AMD FCH register allowed condition is satisfied.
    /// </summary>
    /// <param name="reg">The reg used by the operation.</param>
    /// <param name="width">The width used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdFchRegisterAllowed(uint16 reg, uint8 width, bool write);

    /// <summary>
    /// Determines whether the pcct read allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsPcctReadAllowed(const CpuPcctReadPacket& packet);

    /// <summary>
    /// Determines whether the tpmi plr allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="clear">The clear used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsTpmiPlrAllowed(const CpuTpmiPlrPacket& packet, bool clear);

    /// <summary>
    /// Determines whether the Intel MCHBAR mailbox allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelMchbarMailboxAllowed(const CpuIntelMchbarMailboxPacket& packet, bool write);

    /// <summary>
    /// Determines whether the Intel MCHBAR read allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelMchbarReadAllowed(const CpuIntelMchbarReadPacket& packet);

    /// <summary>
    /// Determines whether the Intel PCI mailbox allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelPciMailboxAllowed(const CpuIntelPciMailboxPacket& packet, bool write);

    /// <summary>
    /// Determines whether the Intel dmr mailbox allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelDmrMailboxAllowed(const CpuIntelDmrMailboxPacket& packet, bool write);
}
