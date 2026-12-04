// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>
#include <stddef.h>

namespace IPMI
{
    /// <summary>
    /// Identifies the monitoring-packet ABI.
    /// </summary>
    constexpr uint32_t PacketVersion = 1;

    /// <summary>
    /// Defines the 32-byte capacity for command parameters and individual SDR fragments.
    /// </summary>
    constexpr uint32_t MaximumRequestLength = 32;

    /// <summary>
    /// Allows one complete standard full sensor record when reservations are unsupported.
    /// </summary>
    constexpr uint32_t MaximumSDRReadLength = 64;

    /// <summary>
    /// Defines the 256-byte response-data capacity, excluding framing and completion bytes.
    /// </summary>
    constexpr uint32_t MaximumResponseLength = 256;

    /// <summary>
    /// Selects sensor and event commands.
    /// </summary>
    constexpr uint8_t SensorNetFn = 0x04;

    /// <summary>
    /// Selects application commands.
    /// </summary>
    constexpr uint8_t ApplicationNetFn = 0x06;

    /// <summary>
    /// Selects SDR repository commands.
    /// </summary>
    constexpr uint8_t StorageNetFn = 0x0A;

    /// <summary>
    /// Reads the BMC identity and firmware revision.
    /// </summary>
    constexpr uint8_t GetDeviceID = 0x01;

    /// <summary>
    /// Reads the SDR repository metadata.
    /// </summary>
    constexpr uint8_t GetRepositoryInfo = 0x20;

    /// <summary>
    /// Reserves a consistent sequence of partial SDR reads.
    /// </summary>
    constexpr uint8_t ReserveRepository = 0x22;

    /// <summary>
    /// Reads one SDR fragment.
    /// </summary>
    constexpr uint8_t GetSDR = 0x23;

    /// <summary>
    /// Reads a sensor value and its availability flags.
    /// </summary>
    constexpr uint8_t GetSensorReading = 0x2D;

    /// <summary>
    /// Carries allowlisted BMC monitoring requests and responses.
    /// </summary>
    struct Packet
    {
        /// <summary>
        /// Carries the complete packet size.
        /// </summary>
        uint32_t Size;

        /// <summary>
        /// Carries the ABI version.
        /// </summary>
        uint32_t Version;

        /// <summary>
        /// Selects a firmware-described KCS interface or Linux IPMI device.
        /// </summary>
        uint32_t Index;

        /// <summary>
        /// Carries the input parameter count.
        /// </summary>
        uint32_t RequestLength;

        /// <summary>
        /// Receives the payload count.
        /// </summary>
        uint32_t ResponseLength;

        /// <summary>
        /// Selects the request network function.
        /// </summary>
        uint8_t NetFn;

        /// <summary>
        /// Selects the BMC logical unit.
        /// </summary>
        uint8_t Lun;

        /// <summary>
        /// Selects the monitoring command.
        /// </summary>
        uint8_t Command;

        /// <summary>
        /// Receives the BMC completion code independently of transport errors.
        /// </summary>
        uint8_t CompletionCode;

        /// <summary>
        /// Carries command parameters.
        /// </summary>
        uint8_t Request[MaximumRequestLength];

        /// <summary>
        /// Receives the BMC response payload.
        /// </summary>
        uint8_t Response[MaximumResponseLength];
    };

    static_assert(sizeof(Packet) == 312, "Unexpected IPMI packet size.");
    static_assert(offsetof(Packet, Request) == 24, "Unexpected IPMI request offset.");
    static_assert(offsetof(Packet, Response) == 56, "Unexpected IPMI response offset.");

    /// <summary>
    /// Accepts only identity, inventory and sensor reads with their specified parameter lengths.
    /// </summary>
    /// <param name="packet">The monitoring request to validate.</param>
    /// <returns>Whether the request belongs to the supported monitoring command set.</returns>
    inline bool IsMonitoringRequest(const Packet& packet)
    {
        // Validate the shared ABI before interpreting command-specific bytes in the fixed request buffer.
        if (packet.Size != sizeof(Packet) || packet.Version != PacketVersion || packet.Index >= 16 || packet.Lun > 3)
        {
            return false;
        }

        if (packet.NetFn == ApplicationNetFn && packet.Command == GetDeviceID)
        {
            return packet.Lun == 0 && packet.RequestLength == 0;
        }

        if (packet.NetFn == StorageNetFn && packet.Lun == 0)
        {
            // Permit repository metadata, reservations and SDR fragments for inventory collection.
            if (packet.Command == GetRepositoryInfo || packet.Command == ReserveRepository)
            {
                return packet.RequestLength == 0;
            }

            return packet.Command == GetSDR && packet.RequestLength == 6
                && packet.Request[5] > 0 && packet.Request[5] <= MaximumSDRReadLength;
        }

        return packet.NetFn == SensorNetFn && packet.Command == GetSensorReading
            && packet.RequestLength == 1 && packet.Request[0] != 0xFF;
    }
}
