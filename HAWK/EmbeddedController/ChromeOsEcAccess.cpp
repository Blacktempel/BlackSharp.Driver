// SPDX-License-Identifier: MPL-2.0

#include <EmbeddedController/ChromeOsEcAccess.h>

#include <Core.h>
#include <Driver/Device.h>
#include <Driver/HardwareAccessSynchronization.h>
#include <IOCTL.h>

namespace
{
    /// <summary>
    /// Receives the result of an EC host command.
    /// </summary>
    constexpr uint16 HostDataPort              = 0x0200;

    /// <summary>
    /// Starts a protocol-v3 EC host command and reports its busy status.
    /// </summary>
    constexpr uint16 HostCommandPort           = 0x0204;

    /// <summary>
    /// Starts the direct LPC protocol-v3 packet window.
    /// </summary>
    constexpr uint16 HostPacketPort            = 0x0800;

    /// <summary>
    /// Selects the Microchip EMI address and transfer width.
    /// </summary>
    constexpr uint16 MecAddressPort            = 0x0802;

    /// <summary>
    /// Starts the four-byte Microchip EMI data window.
    /// </summary>
    constexpr uint16 MecDataPort               = 0x0804;

    /// <summary>
    /// Starts the standard direct LPC memory map.
    /// </summary>
    constexpr uint16 StandardMemoryMapPort     = 0x0900;

    /// <summary>
    /// Starts the alternative Framework AMD memory map.
    /// </summary>
    constexpr uint16 FrameworkAmdMemoryMapPort = 0x0E00;

    /// <summary>
    /// Locates the memory map in Microchip EMI address space.
    /// </summary>
    constexpr uint16 MecMemoryMapAddress       = 0x0100;

    /// <summary>
    /// Selects ChromeOS EC host-command protocol version three.
    /// </summary>
    constexpr uint8  ProtocolVersion           = 3;

    /// <summary>
    /// Requests a protocol-v3 transaction on the command port.
    /// </summary>
    constexpr uint8  ProtocolCommand           = 0xDA;

    /// <summary>
    /// Indicates protocol-v3 host-command support in the memory-map flags.
    /// </summary>
    constexpr uint8  HostCommandVersionFlag    = 0x02;

    /// <summary>
    /// Masks the host-command busy bits.
    /// </summary>
    constexpr uint8  HostCommandBusyMask       = 0x06;

    /// <summary>
    /// Gets the name of one ChromeOS EC temperature sensor.
    /// </summary>
    constexpr uint16 TemperatureInfoCommand    = 0x0070;

    /// <summary>
    /// Defines the number of memory-map temperature entries accepted by sensor-name queries.
    /// </summary>
    constexpr uint32 TemperatureCount          = ChromeOsEcTemperatureSensorCount;

    /// <summary>
    /// Defines the 33-byte capacity for a 32-byte temperature-sensor name and its type byte.
    /// </summary>
    constexpr uint32 MaximumResponseLength     = ChromeOsEcTemperatureSensorNameLength + 1;

    /// <summary>
    /// Keeps the discovered EC transport and memory-map location within one serialized request.
    /// </summary>
    struct Transport
    {
        /// <summary>
        /// Indicates whether the Microchip EMI transport is in use.
        /// </summary>
        bool   IsMec;

        /// <summary>
        /// Stores the selected direct I/O or EMI memory-map base.
        /// </summary>
        uint16 MemoryMapBase;
    };

    /// <summary>
    /// Selects a four-byte Microchip EMI window.
    /// </summary>
    /// <param name="address">The EC address to select.</param>
    /// <returns>The port-write status.</returns>
    NTSTATUS SelectMecWindow(uint16 address)
    {
        // The selector addresses a four-byte EMI window; the low bits select its data-port lane.
        const auto selector = static_cast<uint16>(address & ~uint16(3));

        return Device::WriteIoPortUInt16(MecAddressPort, selector);
    }

    /// <summary>
    /// Transfers the requested bytes through successive four-byte Microchip EMI windows.
    /// </summary>
    /// <param name="address">The first EC address.</param>
    /// <param name="data">The bytes to read or write.</param>
    /// <param name="length">The number of bytes to transfer.</param>
    /// <param name="write">Whether to write the supplied bytes.</param>
    /// <returns>The first failed port operation, or success.</returns>
    NTSTATUS TransferMec(uint16 address, uint8* data, uint32 length, bool write)
    {
        for (uint32 offset = 0; offset < length;)
        {
            const auto current = static_cast<uint16>(address + offset);
            const auto lane    = static_cast<uint16>(current & 3);

            // Reselect the window whenever the transfer crosses a four-byte boundary.
            auto status = SelectMecWindow(current);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            // The first byte may start in the middle of a window; subsequent bytes use adjacent lanes.
            for (uint32 laneOffset = lane; laneOffset < 4 && offset < length; ++laneOffset, ++offset)
            {
                const auto port = static_cast<uint16>(MecDataPort + laneOffset);

                if (write)
                {
                    status = Device::WriteIoPortUInt8(port, data[offset]);
                }
                else
                {
                    status = Device::ReadIoPortUInt8(port, data[offset]);
                }

                if (!NT_SUCCESS(status))
                {
                    return status;
                }
            }
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Transfers a protocol-v3 host packet through the selected transport.
    /// </summary>
    /// <param name="transport">The detected EC transport.</param>
    /// <param name="offset">The packet-window offset.</param>
    /// <param name="data">The bytes to read or write.</param>
    /// <param name="length">The number of bytes to transfer.</param>
    /// <param name="write">Whether to write the supplied bytes.</param>
    /// <returns>The first failed port operation, or success.</returns>
    NTSTATUS TransferPacket(const Transport& transport, uint16 offset, uint8* data, uint32 length, bool write)
    {
        if (transport.IsMec)
        {
            // EMI uses the packet offset as an EC address rather than a direct I/O-port offset.
            return TransferMec(offset, data, length, write);
        }

        // Direct LPC exposes the packet as consecutive byte-wide I/O ports.
        for (uint32 index = 0; index < length; ++index)
        {
            const auto port = static_cast<uint16>(HostPacketPort + offset + index);

            if (write)
            {
                const auto status = Device::WriteIoPortUInt8(port, data[index]);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }
            }
            else
            {
                const auto status = Device::ReadIoPortUInt8(port, data[index]);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }
            }
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Reads the ChromeOS EC memory-map signature at one direct I/O base.
    /// </summary>
    /// <param name="base">The candidate memory-map port.</param>
    /// <param name="found">Receives whether the EC signature was found.</param>
    /// <returns>The port-read status.</returns>
    NTSTATUS HasMemoryMapSignature(uint16 base, bool& found)
    {
        found = false;

        // The two signature bytes live at fixed offsets in each candidate memory map.
        uint8 first = 0;
        auto status = Device::ReadIoPortUInt8(static_cast<uint16>(base + 0x20), first);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (first != 'E')
        {
            // A nonmatching first byte needs no second port read and is not an I/O failure.
            return STATUS_SUCCESS;
        }

        uint8 second = 0;
        status = Device::ReadIoPortUInt8(static_cast<uint16>(base + 0x21), second);

        if (NT_SUCCESS(status))
        {
            found = first == 'E' && second == 'C';
        }

        return status;
    }

    /// <summary>
    /// Detects the direct or MEC transport before any host command is issued.
    /// </summary>
    /// <param name="transport">Receives the selected transport and memory-map base.</param>
    /// <returns>The detection status.</returns>
    NTSTATUS DetectTransport(Transport& transport)
    {
        // Both legacy host ports reading 0xFF indicates that no accessible EC is present.
        uint8 hostCommand = 0;
        auto status = Device::ReadIoPortUInt8(HostCommandPort, hostCommand);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint8 hostData = 0;
        status = Device::ReadIoPortUInt8(HostDataPort, hostData);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((hostCommand & hostData) == 0xFF)
        {
            return STATUS_NOT_SUPPORTED;
        }

        transport = {};

        // Try the alternate direct map first, then the standard LPC map.
        bool found = false;
        status = HasMemoryMapSignature(FrameworkAmdMemoryMapPort, found);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (found)
        {
            transport.MemoryMapBase = FrameworkAmdMemoryMapPort;
        }
        else
        {
            status = HasMemoryMapSignature(StandardMemoryMapPort, found);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (found)
            {
                transport.MemoryMapBase = StandardMemoryMapPort;
            }
        }

        if (!found)
        {
            // An EC behind Microchip EMI has its signature in EC address space, not at a direct port.
            uint8 signature[2] = {};

            status = TransferMec(static_cast<uint16>(MecMemoryMapAddress + 0x20), signature, sizeof(signature), false);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (signature[0] != 'E' || signature[1] != 'C')
            {
                return STATUS_NOT_SUPPORTED;
            }

            transport.IsMec         = true;
            transport.MemoryMapBase = MecMemoryMapAddress;
        }

        uint8 flags = 0;

        // A valid signature alone is insufficient: packet commands require protocol-v3 support.
        if (transport.IsMec)
        {
            status = TransferMec(static_cast<uint16>(transport.MemoryMapBase + 0x27), &flags, 1, false);
        }
        else
        {
            status = Device::ReadIoPortUInt8(static_cast<uint16>(transport.MemoryMapBase + 0x27), flags);
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        return (flags & HostCommandVersionFlag) != 0 ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Copies the fixed temperature/fan prefix of the EC memory map.
    /// </summary>
    /// <param name="transport">The detected EC transport.</param>
    /// <param name="data">Receives the sensor memory-map bytes.</param>
    /// <returns>The first failed port operation, or success.</returns>
    NTSTATUS ReadSensorMemoryMap(const Transport& transport, uint8 data[ChromeOsEcSensorMemoryMapLength])
    {
        if (transport.IsMec)
        {
            // EMI must select each four-byte address window while copying the fixed map prefix.
            return TransferMec(transport.MemoryMapBase, data, ChromeOsEcSensorMemoryMapLength, false);
        }

        // The direct LPC map is byte-addressable through consecutive I/O ports.
        for (uint32 index = 0; index < ChromeOsEcSensorMemoryMapLength; ++index)
        {
            const auto status = Device::ReadIoPortUInt8(static_cast<uint16>(transport.MemoryMapBase + index), data[index]);

            if (!NT_SUCCESS(status))
            {
                return status;
            }
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Waits at most one second for the EC to finish a host command.
    /// </summary>
    /// <returns>The port-read or timeout status.</returns>
    NTSTATUS WaitForResponse()
    {
        // Poll the command-status bits instead of treating a readable port as a completed request.
        for (uint32 attempt = 0; attempt < 1000; ++attempt)
        {
            uint8 hostCommand = 0;
            const auto status = Device::ReadIoPortUInt8(HostCommandPort, hostCommand);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if ((hostCommand & HostCommandBusyMask) == 0)
            {
                return STATUS_SUCCESS;
            }

            // Yield for one millisecond before checking the EC command status again.
            sleepUs(1000);
        }

        return STATUS_IO_TIMEOUT;
    }

    /// <summary>
    /// Sends only EC_CMD_TEMP_SENSOR_GET_INFO; arbitrary firmware commands are not exposed to user mode.
    /// </summary>
    /// <param name="transport">The detected EC transport.</param>
    /// <param name="index">The temperature-sensor index, which must be less than TemperatureCount.</param>
    /// <param name="data">Receives the fixed-length sensor name.</param>
    /// <returns>The command, transfer, or protocol status.</returns>
    NTSTATUS ReadTemperatureName(const Transport& transport, uint32 index, uint8 data[ChromeOsEcTemperatureSensorNameLength])
    {
        // The EC memory map defines the supported sensor-index range; reject others before I/O.
        if (index >= TemperatureCount)
        {
            return STATUS_INVALID_PARAMETER;
        }

        // The request checksum covers the fixed header and the one-byte sensor index.
        uint8 request[8] = { ProtocolVersion, 0, static_cast<uint8>(TemperatureInfoCommand), 0, 0, 0, 1, 0 };
        uint8 requestData[1] = { static_cast<uint8>(index) };
        uint8 sum = requestData[0];

        for (uint32 position = 0; position < sizeof(request); ++position)
        {
            sum = static_cast<uint8>(sum + request[position]);
        }

        request[1] = static_cast<uint8>(0 - sum);

        // The payload precedes the header so the EC cannot observe a complete request prematurely.
        auto status = TransferPacket(transport, sizeof(request), requestData, sizeof(requestData), true);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = TransferPacket(transport, 0, request, sizeof(request), true);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Ring the host-command doorbell only after the complete packet has been written.
        status = Device::WriteIoPortUInt8(HostCommandPort, ProtocolCommand);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto waitStatus = WaitForResponse();

        if (!NT_SUCCESS(waitStatus))
        {
            return waitStatus;
        }

        // The EC places its command result on the data port after the busy bits clear.
        uint8 hostData = 0;
        status = Device::ReadIoPortUInt8(HostDataPort, hostData);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (hostData != 0)
        {
            return STATUS_IO_DEVICE_ERROR;
        }

        uint8 responseHeader[8] = {};

        status = TransferPacket(transport, 0, responseHeader, sizeof(responseHeader), false);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // The response header carries a little-endian payload length; validate it and all reserved fields
        // before reading the payload into the 33-byte stack buffer.
        const auto responseLength = static_cast<uint16>(responseHeader[4] | (responseHeader[5] << 8));

        if (responseHeader[0] != ProtocolVersion
         || responseHeader[2] != 0
         || responseHeader[3] != 0
         || responseHeader[6] != 0
         || responseHeader[7] != 0
         || responseLength < ChromeOsEcTemperatureSensorNameLength
         || responseLength > MaximumResponseLength)
        {
            return STATUS_DEVICE_PROTOCOL_ERROR;
        }

        uint8 responseData[MaximumResponseLength] = {};

        status = TransferPacket(transport, sizeof(responseHeader), responseData, responseLength, false);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // A complete response must have a zero modulo-256 checksum before its name is returned to the caller.
        sum = 0;

        for (uint32 position = 0; position < sizeof(responseHeader); ++position)
        {
            sum = static_cast<uint8>(sum + responseHeader[position]);
        }

        for (uint32 position = 0; position < responseLength; ++position)
        {
            sum = static_cast<uint8>(sum + responseData[position]);
        }

        if (sum != 0)
        {
            return STATUS_CRC_ERROR;
        }

        // Copy only the fixed-width name; the optional final type byte is not part of this IOCTL result.
        RtlCopyMemory(data, responseData, ChromeOsEcTemperatureSensorNameLength);

        return STATUS_SUCCESS;
    }
}

namespace ChromeOsEcAccess
{
    /// <inheritdoc/>
    NTSTATUS HandleRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        information = 0;

        // Validate the shared input/output packet before dereferencing it or touching any EC ports.
        if (buffer == nullptr
         || inputLength < sizeof(ChromeOsEcReadPacket)
         || outputLength < sizeof(ChromeOsEcReadPacket))
        {
            return STATUS_BUFFER_TOO_SMALL;
        }

        auto packet = static_cast<ChromeOsEcReadPacket*>(buffer);

        if (packet->Size != sizeof(ChromeOsEcReadPacket)
         || packet->Version != EMBEDDED_CONTROLLER_ACCESS_VERSION
         || (packet->Operation != ChromeOsEcReadOperation::SensorMemoryMap
          && packet->Operation != ChromeOsEcReadOperation::TemperatureSensorName)
         || (packet->Operation == ChromeOsEcReadOperation::SensorMemoryMap && packet->SensorIndex != 0)
         || (packet->Operation == ChromeOsEcReadOperation::TemperatureSensorName && packet->SensorIndex >= TemperatureCount))
        {
            return STATUS_INVALID_PARAMETER;
        }

        // Detection, EMI window selection and host commands share mutable hardware state.
        HardwareAccessSynchronization::Guard guard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!guard.IsAcquired())
        {
            return guard.Status();
        }

        Transport transport = {};
        const auto status = DetectTransport(transport);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Clear the result area so a short sensor value cannot expose bytes from the input packet.
        RtlZeroMemory(packet->Data, sizeof(packet->Data));

        if (packet->Operation == ChromeOsEcReadOperation::SensorMemoryMap)
        {
            const auto readStatus = ReadSensorMemoryMap(transport, packet->Data);

            if (!NT_SUCCESS(readStatus))
            {
                return readStatus;
            }
        }
        else
        {
            const auto nameStatus = ReadTemperatureName(transport, packet->SensorIndex, packet->Data);

            if (!NT_SUCCESS(nameStatus))
            {
                return nameStatus;
            }
        }

        // Only a complete successful read reports the fixed IOCTL packet size to the caller.
        information = sizeof(ChromeOsEcReadPacket);

        return STATUS_SUCCESS;
    }
}
