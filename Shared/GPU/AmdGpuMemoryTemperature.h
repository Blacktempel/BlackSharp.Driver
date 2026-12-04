// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Shares the allowlisted AMD telemetry layouts and SMU handshake between Windows and Linux.
/// </summary>
namespace AmdGpuMemoryTemperature
{
    /// <summary>
    /// Locates the combined PCI vendor and device identifiers.
    /// </summary>
    constexpr uint32_t PciVendorIDOffset = 0x00;

    /// <summary>
    /// Locates the PCI command register.
    /// </summary>
    constexpr uint32_t PciCommandOffset = 0x04;

    /// <summary>
    /// Indicates that the adapter decodes memory-space accesses.
    /// </summary>
    constexpr uint16_t PciCommandMemory = 0x02;

    /// <summary>
    /// Locates the PCI class and revision register.
    /// </summary>
    constexpr uint32_t PciClassOffset = 0x08;

    /// <summary>
    /// Identifies a display controller's PCI base class.
    /// </summary>
    constexpr uint8_t PciDisplayBaseClass = 0x03;

    /// <summary>
    /// Locates the adapter's VRAM aperture BAR.
    /// </summary>
    constexpr uint32_t PciVramBarOffset = 0x10;

    /// <summary>
    /// Locates the adapter register BAR containing the SMU mailbox.
    /// </summary>
    constexpr uint32_t PciRegisterBarOffset = 0x24;

    /// <summary>
    /// Indicates an I/O-space PCI BAR.
    /// </summary>
    constexpr uint32_t PciBarIoSpace = 0x01;

    /// <summary>
    /// Selects the memory BAR width bits.
    /// </summary>
    constexpr uint32_t PciBarTypeMask = 0x06;

    /// <summary>
    /// Identifies a 32-bit memory BAR.
    /// </summary>
    constexpr uint32_t PciBarType32 = 0x00;

    /// <summary>
    /// Identifies a 64-bit memory BAR.
    /// </summary>
    constexpr uint32_t PciBarType64 = 0x04;

    /// <summary>
    /// Locates the SMU mailbox window in the register BAR.
    /// </summary>
    constexpr uint32_t MailboxMappingBase = 0x58000;

    /// <summary>
    /// Defines the 4096-byte mapping containing both mailbox register triplets.
    /// </summary>
    constexpr uint32_t MailboxMappingSize = 0x1000;

    /// <summary>
    /// Locates the aperture metadata window in the register BAR.
    /// </summary>
    constexpr uint32_t ApertureMappingBase = 0x0D000;

    /// <summary>
    /// Defines the 8192-byte mapping containing the supported aperture registers.
    /// </summary>
    constexpr uint32_t ApertureMappingSize = 0x2000;

    /// <summary>
    /// Defines the 8192-byte telemetry-table mapping within the VRAM BAR.
    /// </summary>
    constexpr uint32_t TableMappingSize = 0x2000;

    /// <summary>
    /// Limits the number of raw temperatures returned by either backend.
    /// </summary>
    constexpr uint32_t SensorCount = 24;

    /// <summary>
    /// Defines the maximum of 10,000 polling attempts per mailbox handshake phase.
    /// </summary>
    constexpr uint32_t MailboxPollCount = 10000;

    /// <summary>
    /// Defines the microsecond delay between mailbox polls.
    /// </summary>
    constexpr uint32_t MailboxPollDelayMicroseconds = 10;

    /// <summary>
    /// Locates the primary and alternate mailbox response registers.
    /// </summary>
    constexpr uint32_t ResponseRegisters[] = { 0x58A08, 0x58A20 };

    /// <summary>
    /// Locates the primary and alternate mailbox argument registers.
    /// </summary>
    constexpr uint32_t ArgumentRegisters[] = { 0x58A68, 0x58A80 };

    /// <summary>
    /// Locates the primary and alternate mailbox message registers.
    /// </summary>
    constexpr uint32_t MessageRegisters[] = { 0x58A48, 0x58A88 };

    /// <summary>
    /// Locates the combined legacy aperture boundary register.
    /// </summary>
    constexpr uint32_t ApertureLegacy = 0x0D798;

    /// <summary>
    /// Locates the aperture start for families six/seven and eight.
    /// </summary>
    constexpr uint32_t ApertureStarts[] = { 0x0E54C, 0x0E4D4 };

    /// <summary>
    /// Locates the aperture end for families six/seven and eight.
    /// </summary>
    constexpr uint32_t ApertureEnds[] = { 0x0E550, 0x0E4D8 };

    /// <summary>
    /// Describes one exact, supported firmware table layout.
    /// </summary>
    struct TableLayout
    {
        /// <summary>
        /// Identifies the telemetry layout family.
        /// </summary>
        uint32_t Family;

        /// <summary>
        /// Counts the populated raw temperature fields.
        /// </summary>
        uint32_t Count;

        /// <summary>
        /// Locates the first temperature within the table.
        /// </summary>
        uint32_t FirstOffset;

        /// <summary>
        /// Defines the distance between adjacent temperature fields.
        /// </summary>
        uint32_t Stride;
    };

    /// <summary>
    /// Distinguishes successful, timed-out, and firmware-rejected SMU commands.
    /// </summary>
    enum class MessageResult
    {
        /// <summary>
        /// The firmware completed the requested command.
        /// </summary>
        Success,

        /// <summary>
        /// The mailbox did not become ready or complete before the poll limit.
        /// </summary>
        Timeout,

        /// <summary>
        /// The firmware rejected the requested command.
        /// </summary>
        ProtocolError,
    };

    /// <summary>
    /// Recognizes the legacy devices using the supported telemetry protocol.
    /// </summary>
    /// <param name="deviceID">The PCI device identifier.</param>
    /// <returns>Whether the device uses a legacy table-version message.</returns>
    inline bool IsLegacyDevice(uint16_t deviceID)
    {
        return deviceID == 0x66A0 || deviceID == 0x66B0 || deviceID == 0x6860
            || deviceID == 0x6870 || deviceID == 0x69A0 || deviceID == 0x69B0;
    }

    /// <summary>
    /// Restricts MMIO access to the same supported AMD devices on both platforms.
    /// </summary>
    /// <param name="deviceID">The PCI device identifier.</param>
    /// <returns>Whether the telemetry protocol is supported for the device.</returns>
    inline bool IsSupportedDevice(uint16_t deviceID)
    {
        return IsLegacyDevice(deviceID) || (deviceID >= 0x7300 && deviceID <= 0x75FF);
    }

    /// <summary>
    /// Selects the device-specific table-version message.
    /// </summary>
    /// <param name="deviceID">The validated PCI device identifier.</param>
    /// <returns>The allowlisted SMU message number.</returns>
    inline uint32_t GetTableVersionMessage(uint16_t deviceID)
    {
        return deviceID == 0x6860 || deviceID == 0x6870 ? 37 : IsLegacyDevice(deviceID) ? 25 : 20;
    }

    /// <summary>
    /// Maps a table's major version to its known layout family.
    /// </summary>
    /// <param name="tableVersion">The firmware-reported version.</param>
    /// <returns>The family, or zero for an unknown major version.</returns>
    inline uint32_t GetTableFamily(uint32_t tableVersion)
    {
        switch (tableVersion >> 16)
        {
            case 0x29: return 4;
            case 0x3A: return 6;
            case 0x4E: return 7;
            case 0x66: return 8;
            default:   return 0;
        }
    }

    /// <summary>
    /// Accepts exact known table revisions with validated field offsets.
    /// </summary>
    /// <param name="version">The firmware-reported table version.</param>
    /// <param name="layout">Receives the validated layout, or an empty layout on failure.</param>
    /// <returns>Whether the table revision is recognized and all temperature fields fit within the 8192-byte mapping.</returns>
    inline bool TryGetLayout(uint32_t version, TableLayout& layout)
    {
        layout = {};

        const auto family = GetTableFamily(version);

        if (version == 0x290009)
        {
            layout = { family, 16, 20, 4 };
        }
        else if (version >= 0x3A0008 && version <= 0x3A0011)
        {
            layout = { family, 16, version <= 0x3A000C ? 40u : 44u, 4 };
        }
        else if (version >= 0x4E0000 && version <= 0x4E000C)
        {
            layout = { family, (version & 0xFFu) < 9 ? 12u : 24u, 84, 8 };
        }
        else if (version == 0x660001 || version == 0x660003 || version == 0x660004
              || version == 0x660005 || version == 0x660006)
        {
            layout = { family, 16, version <= 0x660003 ? 84u : version == 0x660004 ? 80u : 68u, 8 };
        }

        return layout.Count != 0 && layout.Count <= SensorCount
            && layout.FirstOffset + (layout.Count - 1) * layout.Stride + sizeof(uint32_t) <= TableMappingSize;
    }

    /// <summary>
    /// Checks that the complete table fits within the aperture, then translates its address to a BAR-relative offset.
    /// </summary>
    /// <param name="start">The decoded aperture start.</param>
    /// <param name="end">The decoded exclusive aperture end.</param>
    /// <param name="address">The firmware-reported table address.</param>
    /// <param name="offset">Receives the validated offset within VRAM BAR0.</param>
    /// <returns>Whether the complete table mapping fits within the address range.</returns>
    inline bool TryGetTableOffset(uint64_t start, uint64_t end, uint64_t address, uint64_t& offset)
    {
        offset = 0;

        if (start == 0 || end <= start || address < start || address >= end || end - address < TableMappingSize)
        {
            return false;
        }

        offset = address - start;

        return true;
    }

    /// <summary>
    /// Executes the SMU mailbox handshake using platform register operations and the configured polling limit.
    /// </summary>
    /// <typeparam name="TRead">The ordered register reader.</typeparam>
    /// <typeparam name="TWrite">The ordered register writer.</typeparam>
    /// <typeparam name="TDelay">The microsecond delay operation.</typeparam>
    /// <param name="read">Reads an absolute GPU register offset.</param>
    /// <param name="write">Writes an absolute GPU register offset.</param>
    /// <param name="delay">Delays for the supplied number of microseconds.</param>
    /// <param name="alternate">Selects the alternate mailbox.</param>
    /// <param name="message">The allowlisted command supplied by the backend.</param>
    /// <param name="hasArgument">Whether the argument contains command input.</param>
    /// <param name="argument">Supplies optional command input and receives the firmware response argument.</param>
    /// <returns>The handshake outcome; platform wrappers translate it to their native error codes.</returns>
    template <typename TRead, typename TWrite, typename TDelay>
    MessageResult SendMessage(const TRead& read, const TWrite& write, const TDelay& delay,
        bool alternate, uint32_t message, bool hasArgument, uint32_t& argument)
    {
        const auto index = alternate ? 1u : 0u;
        uint32_t response = 0;

        for (uint32_t poll = 0; poll < MailboxPollCount; ++poll)
        {
            response = read(ResponseRegisters[index]);

            if (response != 0)
            {
                break;
            }

            delay(MailboxPollDelayMicroseconds);
        }

        if (response == 0)
        {
            return MessageResult::Timeout;
        }

        if (response == 0xFFFFFFFFu)
        {
            return MessageResult::ProtocolError;
        }

        // Clear the preceding completion before publishing arguments and ringing the command doorbell.
        write(ResponseRegisters[index], 0);

        if (hasArgument)
        {
            write(ArgumentRegisters[index], argument);
        }

        write(MessageRegisters[index], message);

        response = 0;

        for (uint32_t poll = 0; poll < MailboxPollCount; ++poll)
        {
            response = read(ResponseRegisters[index]);

            if (response != 0)
            {
                break;
            }

            delay(MailboxPollDelayMicroseconds);
        }

        if (response == 0)
        {
            return MessageResult::Timeout;
        }

        argument = read(ArgumentRegisters[index]);

        return response == 1 ? MessageResult::Success : MessageResult::ProtocolError;
    }
}
