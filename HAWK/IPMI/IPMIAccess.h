// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <Limits.h>

class SmbiosTable;

namespace IPMI
{
    struct Packet;
}

namespace IPMIAccess
{
    /// <summary>
    /// Executes an allowlisted monitoring request on an SMBIOS Type 38 KCS interface.
    /// </summary>
    /// <param name="buffer">The shared input/output packet.</param>
    /// <param name="inputLength">The available input size.</param>
    /// <param name="outputLength">The available output size.</param>
    /// <param name="information">Receives the returned packet size.</param>
    /// <returns>The native transport status.</returns>
    NTSTATUS HandleRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Exchanges one IPMI packet using the supplied KCS transport context.
    /// </summary>
    using PacketExchange = NTSTATUS (*)(const void* context, IPMI::Packet& packet);

    /// <summary>
    /// Executes a synchronous read sequence using the supplied packet exchange.
    /// </summary>
    using KcsRead = NTSTATUS (*)(IPMI::Packet& packet, PacketExchange exchange, const void* context);

    /// <summary>
    /// Checks the calling IRQL and the size of a buffered IPMI request.
    /// </summary>
    /// <param name="buffer">The shared input/output buffer, or null.</param>
    /// <param name="inputLength">The available input size.</param>
    /// <param name="outputLength">The available output size.</param>
    /// <param name="packet">Receives the packet, or null on failure.</param>
    /// <returns>The native status of the buffer check.</returns>
    _Success_(return >= 0)
    NTSTATUS GetReadPacket(void* buffer, uint32 inputLength, uint32 outputLength,
        _Outptr_result_nullonfailure_ IPMI::Packet** packet);

    /// <summary>
    /// Resolves the KCS interface from SMBIOS.
    /// Maps MMIO registers when required.
    /// Calls the read sequence under the IPMI mutex.
    /// </summary>
    /// <param name="table">The SMBIOS table that describes the interface.</param>
    /// <param name="packet">The request packet with the KCS interface index.</param>
    /// <param name="information">Receives the packet size when the read succeeds.</param>
    /// <param name="read">The synchronous read sequence called under the IPMI mutex.</param>
    /// <returns>The native status of the interface setup or read sequence.</returns>
    NTSTATUS ReadUsingKcs(const SmbiosTable& table, IPMI::Packet& packet, uint64& information, KcsRead read);
}
