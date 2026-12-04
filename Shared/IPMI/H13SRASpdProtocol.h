// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "IPMIPackets.h"
#include <string.h>

namespace H13SRASpdProtocol
{
    /// <summary>
    /// Describes the outcome of an SPD read sequence.
    /// </summary>
    enum class ReadResult
    {
        /// <summary>
        /// Indicates a complete response, including a possible BMC rejection.
        /// </summary>
        Success,

        /// <summary>
        /// Indicates that an IPMI exchange failed.
        /// </summary>
        TransportFailure,

        /// <summary>
        /// Indicates an unrecognized SPD hub device type.
        /// </summary>
        UnsupportedHub,

        /// <summary>
        /// Indicates a change in the expected hub page state or the temperature sample.
        /// </summary>
        Retry,

        /// <summary>
        /// Indicates an unexpected payload length in a successful bridge reply.
        /// </summary>
        InvalidResponse,

        /// <summary>
        /// Indicates a rejected page restoration operation or an unexpected restored page selection.
        /// </summary>
        RestoreFailure,
    };

    /// <summary>
    /// Exchanges one BMC bridge packet through a synchronous transport.
    /// A false result indicates a transport failure.
    /// </summary>
    using PacketExchange = bool (*)(void* context, IPMI::Packet& packet);

    /// <summary>
    /// Identifies the SPD5118 register that selects the legacy address mode and NVM page.
    /// </summary>
    constexpr uint8_t SpdLegacyModeRegister = 0x0B;

    /// <summary>
    /// Identifies the first NVM offset in the current legacy SPD page.
    /// </summary>
    constexpr uint8_t SpdNvmPageBase = 0x80;

    /// <summary>
    /// Defines the number of bytes in a DDR5 SPD page.
    /// </summary>
    constexpr uint8_t SpdPageLength = 128;

    /// <summary>
    /// Defines the number of page bytes in one BMC transfer.
    /// </summary>
    constexpr uint8_t SpdChunkLength = 32;

    /// <summary>
    /// Defines the number of DIMM slots on the H13SRA-TF.
    /// </summary>
    constexpr uint8_t SlotCount = 4;

    /// <summary>
    /// Checks the packet layout and slot index for either SPD request.
    /// </summary>
    /// <param name="packet">The request packet.</param>
    /// <returns>Whether the packet names one of the four board slots on the primary IPMI interface.</returns>
    inline bool IsSlotRequest(const IPMI::Packet& packet)
    {
        return packet.Size == sizeof(packet)
            && packet.Version == IPMI::PacketVersion
            && packet.Index == 0
            && packet.NetFn == 0
            && packet.Lun == 0
            && packet.Command == 0
            && packet.RequestLength == 2
            && packet.Request[0] < SlotCount;
    }

    /// <summary>
    /// Checks the slot and the requested SPD page number.
    /// </summary>
    /// <param name="packet">The request packet.</param>
    /// <returns>Whether the packet names a supported slot and page.</returns>
    inline bool IsPageReadRequest(const IPMI::Packet& packet)
    {
        return IsSlotRequest(packet) && packet.Request[1] < 8;
    }

    /// <summary>
    /// Determines the width of an allowlisted thermal register.
    /// </summary>
    /// <param name="address">The register address or the low-byte register address.</param>
    /// <returns>The register width in bytes, or zero for an unsupported address.</returns>
    inline uint8_t GetThermalRegisterSize(uint8_t address)
    {
        switch (address)
        {
            case 0x05:
            case 0x1A:
            case 0x33:
                return 1;
            case 0x1C:
            case 0x1E:
            case 0x20:
            case 0x22:
            case 0x31:
                return 2;
            default:
                return 0;
        }
    }

    /// <summary>
    /// Checks the slot and the SPD hub thermal register address.
    /// </summary>
    /// <param name="packet">The request packet.</param>
    /// <returns>Whether the packet names a supported slot and thermal register.</returns>
    inline bool IsThermalReadRequest(const IPMI::Packet& packet)
    {
        return IsSlotRequest(packet) && GetThermalRegisterSize(packet.Request[1]) != 0;
    }

    /// <summary>
    /// Builds the BMC bridge packet for a verified board slot.
    /// </summary>
    /// <param name="slot">The slot index in board order.</param>
    /// <returns>The bridge packet with its bus selector and target address.</returns>
    inline IPMI::Packet CreateBridgePacket(uint8_t slot)
    {
        IPMI::Packet bridge = {};
        bridge.NetFn      = IPMI::ApplicationNetFn;
        bridge.Command    = 0x52; // Master Write-Read.
        bridge.Request[0] = slot < 2 ? 0x21 : 0x23; // BMC I2C bus 16 or 17 as a five-bit private-bus selector.
        bridge.Request[1] = (slot & 1) == 0 ? 0xA0 : 0xA4; // SPD address 0x50 or 0x52 in 8-bit form.
        return bridge;
    }

    /// <summary>
    /// Issues one BMC bridge transfer to the SPD hub.
    /// </summary>
    /// <param name="bridge">The BMC packet with its slot routing. Receives the BMC response.</param>
    /// <param name="exchange">The synchronous function used for the BMC transfer.</param>
    /// <param name="context">The transport state passed to the exchange function.</param>
    /// <param name="address">The SPD hub register address.</param>
    /// <param name="count">The number of bytes to read, or zero to write the page selection.</param>
    /// <param name="pageValue">The page value written when the read count is zero.</param>
    /// <returns>The result of the transfer or response length check.</returns>
    inline ReadResult TransferBridge(
        IPMI::Packet& bridge, PacketExchange exchange, void* context,
        uint8_t address, uint8_t count, uint8_t pageValue = 0)
    {
        bridge.RequestLength = count == 0 ? 5 : 4;
        bridge.Request[2]    = count;
        bridge.Request[3]    = address;
        bridge.Request[4]    = pageValue;

        if (!exchange(context, bridge))
        {
            return ReadResult::TransportFailure;
        }

        if (bridge.CompletionCode == 0 && bridge.ResponseLength != count)
        {
            return ReadResult::InvalidResponse;
        }

        return ReadResult::Success;
    }

    /// <summary>
    /// Reads one page from a verified SPD hub through the BMC bridge.
    /// </summary>
    /// <param name="packet">The validated request. Receives the completion code and verified page data.</param>
    /// <param name="exchange">The synchronous function used for each BMC transfer.</param>
    /// <param name="context">The transport state passed to the exchange function.</param>
    /// <returns>The result of the read or page restoration.</returns>
    inline ReadResult ReadPage(IPMI::Packet& packet, PacketExchange exchange, void* context)
    {
        const auto slot = packet.Request[0];
        const auto page = packet.Request[1];

        packet.CompletionCode = 0xFF;
        packet.ResponseLength = 0;
        memset(packet.Response, 0, sizeof(packet.Response));

        uint8_t result[SpdPageLength] = {};

        auto bridge = CreateBridgePacket(slot);

        // Use the selected hub for every read and page selection in this operation.
        const auto transfer = [&](uint8_t reg, uint8_t count, uint8_t pageValue = 0)
        {
            return TransferBridge(bridge, exchange, context, reg, count, pageValue);
        };

        // Read the two-byte hub identifier starting at register 0x00.
        auto status = transfer(0x00, 2);

        if (status != ReadResult::Success || bridge.CompletionCode != 0)
        {
            packet.CompletionCode = bridge.CompletionCode;
            return status;
        }

        if (bridge.Response[0] != 0x51 || bridge.Response[1] != 0x18)
        {
            return ReadResult::UnsupportedHub;
        }

        // Read MR11 to check the starting address mode and page.
        status = transfer(SpdLegacyModeRegister, 1);

        if (status != ReadResult::Success || bridge.CompletionCode != 0)
        {
            packet.CompletionCode = bridge.CompletionCode;
            return status;
        }

        // The known starting state is one-byte legacy addressing with NVM page zero selected.
        if (bridge.Response[0] != 0)
        {
            return ReadResult::Retry;
        }

        if (page != 0)
        {
            // Select the requested page.
            status = transfer(SpdLegacyModeRegister, 0, page);

            // Verify the page selection.
            if (status == ReadResult::Success && bridge.CompletionCode == 0)
            {
                // Read back MR11 after the page write succeeds.
                status = transfer(SpdLegacyModeRegister, 1);

                // Set the status to retry if the successful readback differs from the requested page.
                if (status == ReadResult::Success && bridge.CompletionCode == 0 && bridge.Response[0] != page)
                {
                    status = ReadResult::Retry;
                }
            }
        }

        // Verify the page after each chunk to detect a BMC task resetting the hub between requests.
        for (uint8_t offset = 0; offset < SpdPageLength && status == ReadResult::Success && bridge.CompletionCode == 0; offset += SpdChunkLength)
        {
            // Read a chunk at its offset from the current page's NVM base.
            status = transfer(static_cast<uint8_t>(SpdNvmPageBase + offset), SpdChunkLength);

            if (status != ReadResult::Success || bridge.CompletionCode != 0)
            {
                break;
            }

            memcpy(result + offset, bridge.Response, SpdChunkLength);

            // Read MR11 after copying the chunk into the page buffer.
            status = transfer(SpdLegacyModeRegister, 1);

            if (status == ReadResult::Success && bridge.CompletionCode == 0 && bridge.Response[0] != page)
            {
                status = ReadResult::Retry;
            }
        }

        packet.CompletionCode = bridge.CompletionCode;

        if (page != 0)
        {
            // Read MR11 to decide whether page zero needs to be restored.
            auto cleanupStatus = transfer(SpdLegacyModeRegister, 1);

            if (cleanupStatus != ReadResult::Success)
            {
                return cleanupStatus;
            }

            if (bridge.CompletionCode != 0)
            {
                return ReadResult::RestoreFailure;
            }

            if (bridge.Response[0] != 0 && bridge.Response[0] != page)
            {
                return ReadResult::Retry;
            }

            if (bridge.Response[0] == page)
            {
                // Write zero to MR11 to restore the starting address mode and page.
                cleanupStatus = transfer(SpdLegacyModeRegister, 0);

                if (cleanupStatus != ReadResult::Success)
                {
                    return cleanupStatus;
                }

                if (bridge.CompletionCode != 0)
                {
                    return ReadResult::RestoreFailure;
                }

                // Read back MR11 to verify that the register is zero.
                cleanupStatus = transfer(SpdLegacyModeRegister, 1);

                if (cleanupStatus != ReadResult::Success)
                {
                    return cleanupStatus;
                }

                if (bridge.CompletionCode != 0 || bridge.Response[0] != 0)
                {
                    return ReadResult::RestoreFailure;
                }
            }
        }

        // Copy the buffered page if the native read succeeds and the BMC completion code is zero.
        if (status == ReadResult::Success && packet.CompletionCode == 0)
        {
            memcpy(packet.Response, result, sizeof(result));
            packet.ResponseLength = sizeof(result);
        }

        return status;
    }

    /// <summary>
    /// Reads one allowlisted thermal register from a verified SPD hub.
    /// </summary>
    /// <param name="packet">The validated request. Receives the BMC completion code and any full register value.</param>
    /// <param name="exchange">The synchronous function used for each BMC transfer.</param>
    /// <param name="context">The transport state passed to the exchange function.</param>
    /// <param name="hubVerified">The cached device type check for the requested slot.</param>
    /// <returns>The result of the register read.</returns>
    inline ReadResult ReadThermalRegister(IPMI::Packet& packet, PacketExchange exchange, void* context, bool& hubVerified)
    {
        const auto slot    = packet.Request[0];
        const auto address = packet.Request[1];
        const auto size    = GetThermalRegisterSize(address);

        packet.CompletionCode = 0xFF;
        packet.ResponseLength = 0;
        memset(packet.Response, 0, sizeof(packet.Response));

        auto bridge = CreateBridgePacket(slot);

        // Use one-byte reads for hub identification and thermal registers.
        const auto readByte = [&](uint8_t registerAddress, uint8_t& value)
        {
            const auto status = TransferBridge(bridge, exchange, context, registerAddress, 1);

            packet.CompletionCode = bridge.CompletionCode;

            if (status == ReadResult::Success && packet.CompletionCode == 0)
            {
                value = bridge.Response[0];
            }
            else
            {
                // A failed register read requires a new device type check on the next request.
                hubVerified = false;
            }

            return status;
        };

        ReadResult status = ReadResult::Success;

        if (!hubVerified)
        {
            uint8_t hubType = 0;

            // Read MR0 (MSB_DEV_TYPE). 0x51 identifies an SPD device with hub functionality.
            status = readByte(0x00, hubType);

            if (status != ReadResult::Success || packet.CompletionCode != 0)
            {
                return status;
            }

            if (hubType != 0x51)
            {
                return ReadResult::UnsupportedHub;
            }

            uint8_t deviceType = 0;

            // Read MR1 (LSB_DEV_TYPE). 0x18 identifies an SPD device with a temperature sensor.
            status = readByte(0x01, deviceType);

            if (status != ReadResult::Success || packet.CompletionCode != 0)
            {
                return status;
            }

            if (deviceType != 0x18)
            {
                return ReadResult::UnsupportedHub;
            }

            hubVerified = true;
        }

        uint8_t value[2] = {};

        if (size == 2)
        {
            // Read the high byte at address + 1. The temperature limits use MR29, MR31, MR33 or MR35.
            // The current temperature uses MR50 (TS_SENSE_HIGH).
            status = readByte(static_cast<uint8_t>(address + 1), value[1]);

            if (status != ReadResult::Success || packet.CompletionCode != 0)
            {
                return status;
            }
        }

        // A byte request reads device capability (MR5), sensor configuration (MR26) or alarm status (MR51).
        // A limit request reads the low byte from MR28, MR30, MR32 or MR34.
        // A current temperature request reads MR49 (TS_SENSE_LOW).
        status = readByte(address, value[0]);

        // Reject a live sample if a conversion changed its high byte during the two register reads.
        if (address == 0x31 && status == ReadResult::Success && packet.CompletionCode == 0)
        {
            uint8_t high = 0;

            // Reread MR50 (TS_SENSE_HIGH) after MR49 to check whether the high byte changed.
            status = readByte(0x32, high);

            if (status == ReadResult::Success && packet.CompletionCode == 0 && high != value[1])
            {
                return ReadResult::Retry;
            }
        }

        // Copy the register value only after all required reads succeed.
        if (status == ReadResult::Success && packet.CompletionCode == 0)
        {
            memcpy(packet.Response, value, size);
            packet.ResponseLength = size;
        }

        return status;
    }
}
