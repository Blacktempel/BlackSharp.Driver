// SPDX-License-Identifier: MPL-2.0

#include "H13SRASpdAccess.h"
#include "IPMIAccess.h"
#include <Core/SmbiosTable.h>
#include <IPMI/H13SRASpdProtocol.h>
#include <Firmware/SmbiosReader.h>

namespace
{
    /// <summary>
    /// Stores successful SPD5118 device type checks by DIMM slot.
    /// The IPMI mutex serializes access to these entries.
    /// </summary>
    bool s_thermalHubVerified[H13SRASpdProtocol::SlotCount] = {};

    /// <summary>
    /// Matches the first SMBIOS baseboard record against the Supermicro H13SRA-TF.
    /// </summary>
    /// <param name="data">The SMBIOS structure stream, or null.</param>
    /// <param name="length">The number of bytes in the structure stream.</param>
    /// <returns>Whether the manufacturer and product match.</returns>
    bool MatchesBoard(const uint8* data, uint32 length)
    {
        uint32 offset = 0;

        // Find the first baseboard record before the SMBIOS end-of-table record.
        while (offset < length)
        {
            SmbiosRecord record = {};

            if (!SmbiosReader::TryReadNext(data, length, offset, record)
             || record.Data == nullptr
             || record.Data[0] == 127)
            {
                return false;
            }

            if (record.Data[0] == 2)
            {
                ANSI_STRING manufacturer;
                ANSI_STRING product;

                const ANSI_STRING expectedManufacturer = RTL_CONSTANT_STRING("Supermicro");
                const ANSI_STRING expectedProduct      = RTL_CONSTANT_STRING("H13SRA-TF");

                RtlInitAnsiString(&manufacturer, SmbiosReader::ReadString(record, 4));
                RtlInitAnsiString(&product     , SmbiosReader::ReadString(record, 5));

                return RtlEqualString(&manufacturer, &expectedManufacturer, TRUE)
                    && RtlEqualString(&product     , &expectedProduct     , TRUE);
            }
        }

        return false;
    }

    /// <summary>
    /// Carries the KCS exchange callback and the most recent failure.
    /// </summary>
    struct KcsExchange
    {
        /// <summary>
        /// Exchanges a packet on the acquired KCS interface.
        /// </summary>
        IPMIAccess::PacketExchange Exchange;

        /// <summary>
        /// Holds the mapped KCS target passed to the exchange callback.
        /// </summary>
        const void* Context;

        /// <summary>
        /// Holds the status of the most recent failed exchange.
        /// </summary>
        NTSTATUS FailureStatus;
    };

    /// <summary>
    /// Passes an SPD bridge packet to the KCS exchange callback.
    /// </summary>
    /// <param name="context">The KCS exchange state.</param>
    /// <param name="packet">The bridge request and response.</param>
    /// <returns>Whether the KCS exchange succeeded.</returns>
    bool ExchangeBridgePacket(void* context, IPMI::Packet& packet)
    {
        auto& exchange = *static_cast<KcsExchange*>(context);
        const auto status = exchange.Exchange(exchange.Context, packet);

        if (NT_SUCCESS(status))
        {
            return true;
        }

        exchange.FailureStatus = status;
        return false;
    }

    /// <summary>
    /// Maps the shared SPD read result to a driver status.
    /// </summary>
    /// <param name="result">The result of the SPD read sequence.</param>
    /// <param name="transportStatus">The status of the most recent failed KCS exchange.</param>
    /// <returns>The Windows status for the SPD read.</returns>
    NTSTATUS ToNativeStatus(H13SRASpdProtocol::ReadResult result, NTSTATUS transportStatus)
    {
        using H13SRASpdProtocol::ReadResult;

        switch (result)
        {
            case ReadResult::Success:          return STATUS_SUCCESS;
            case ReadResult::TransportFailure: return transportStatus;
            case ReadResult::UnsupportedHub:   return STATUS_NOT_SUPPORTED;
            case ReadResult::Retry:            return STATUS_RETRY;
            case ReadResult::InvalidResponse:  return STATUS_DEVICE_PROTOCOL_ERROR;
            case ReadResult::RestoreFailure:   return STATUS_IO_DEVICE_ERROR;
        }

        return STATUS_INTERNAL_ERROR;
    }

    /// <summary>
    /// Reads one DDR5 SPD page through the shared BMC protocol.
    /// </summary>
    /// <param name="packet">The validated SPD page request and its response.</param>
    /// <param name="exchange">The synchronous KCS exchange function.</param>
    /// <param name="context">The KCS transport context.</param>
    /// <returns>The native read status.</returns>
    NTSTATUS ReadPage(IPMI::Packet& packet, IPMIAccess::PacketExchange exchange, const void* context)
    {
        KcsExchange transport { exchange, context, STATUS_SUCCESS };

        const auto result = H13SRASpdProtocol::ReadPage(packet, ExchangeBridgePacket, &transport);

        return ToNativeStatus(result, transport.FailureStatus);
    }

    /// <summary>
    /// Reads one SPD hub thermal register using the selected slot's cached device type.
    /// </summary>
    /// <param name="packet">The validated SPD thermal request and its response.</param>
    /// <param name="exchange">The synchronous KCS exchange function.</param>
    /// <param name="context">The KCS transport context.</param>
    /// <returns>The native read status.</returns>
    NTSTATUS ReadThermalRegister(IPMI::Packet& packet, IPMIAccess::PacketExchange exchange, const void* context)
    {
        KcsExchange transport { exchange, context, STATUS_SUCCESS };

        const auto result = H13SRASpdProtocol::ReadThermalRegister(
            packet, ExchangeBridgePacket, &transport, s_thermalHubVerified[packet.Request[0]]);

        return ToNativeStatus(result, transport.FailureStatus);
    }

    /// <summary>
    /// Checks whether a packet contains a supported request for one of the SPD IOCTLs.
    /// </summary>
    using ValidateRequest = bool (*)(const IPMI::Packet& packet);

    /// <summary>
    /// Validates an SPD request and checks the board identity.
    /// </summary>
    /// <param name="buffer">The shared input/output packet.</param>
    /// <param name="inputLength">The available input size.</param>
    /// <param name="outputLength">The available output size.</param>
    /// <param name="information">Receives the returned packet size.</param>
    /// <param name="validate">The request check for the selected IOCTL.</param>
    /// <param name="read">The read function called by the KCS transport.</param>
    /// <returns>
    /// The validation or native read status.
    /// An unmatched baseboard yields <c>STATUS_NO_SUCH_DEVICE</c>.
    /// </returns>
    NTSTATUS HandleReadOperation(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information,
        ValidateRequest validate, IPMIAccess::KcsRead read)
    {
        information = 0;

        IPMI::Packet* packet = nullptr;
        const auto status = IPMIAccess::GetReadPacket(buffer, inputLength, outputLength, &packet);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (!validate(*packet))
        {
            return STATUS_INVALID_PARAMETER;
        }

        const SmbiosTable table;
        if (!NT_SUCCESS(table.Status()))
        {
            return table.Status();
        }

        if (!MatchesBoard(table.Data(), table.Length()))
        {
            return STATUS_NO_SUCH_DEVICE;
        }

        return IPMIAccess::ReadUsingKcs(table, *packet, information, read);
    }
}

namespace H13SRASpdAccess
{
    /// <inheritdoc/>
    NTSTATUS HandleRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        return HandleReadOperation(buffer, inputLength, outputLength, information, H13SRASpdProtocol::IsPageReadRequest, ReadPage);
    }

    /// <inheritdoc/>
    NTSTATUS HandleThermalRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        return HandleReadOperation(buffer, inputLength, outputLength, information, H13SRASpdProtocol::IsThermalReadRequest, ReadThermalRegister);
    }
}
