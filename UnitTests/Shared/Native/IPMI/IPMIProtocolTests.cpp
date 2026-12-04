// SPDX-License-Identifier: MPL-2.0

#include "IPMIKcsTestRegisters.h"
#include "Shared/IPMI/IPMIFirmware.h"
#include <cstdio>

namespace
{
    /// <summary>
    /// Creates an allowlisted Get Device ID packet.
    /// </summary>
    /// <returns>A packet with the standard device-identification request fields.</returns>
    IPMI::Packet CreateRequest()
    {
        IPMI::Packet packet {};
        packet.Size    = sizeof(packet);
        packet.Version = IPMI::PacketVersion;
        packet.NetFn   = IPMI::ApplicationNetFn;
        packet.Command = IPMI::GetDeviceID;

        return packet;
    }

    /// <summary>
    /// Checks KCS exchanges for valid framing, completion errors, a busy interface, or a timeout.
    /// </summary>
    /// <returns>Whether the simulated exchanges produce the expected protocol results.</returns>
    bool CheckProtocol()
    {
        // Arrange
        auto packet = CreateRequest();
        IPMIKcsTestRegisters registers;

        // Act
        const auto result = IPMIKcsProtocol::Exchange(registers, packet);

        // Assert
        if (result != IPMIKcsProtocol::Result::Success || packet.ResponseLength != 1
         || packet.Response[0] != 0x42 || packet.CompletionCode != 0
         || registers.Request != std::vector<uint8_t> { 0x18, 1 })
        {
            return false;
        }

        // Arrange
        IPMIKcsTestRegisters busy;
        busy.State = IPMIKcsProtocol::Write;

        packet = CreateRequest();

        // Act and assert: a busy interface retains its current owner's transaction.
        if (IPMIKcsProtocol::Exchange(busy, packet) != IPMIKcsProtocol::Result::Busy
         || !busy.Commands.empty() || busy.RecoveryStarted)
        {
            return false;
        }

        // Arrange
        IPMIKcsTestRegisters stuck;
        stuck.StuckInput = true;

        packet = CreateRequest();

        // Act and assert
        if (IPMIKcsProtocol::Exchange(stuck, packet) != IPMIKcsProtocol::Result::Timeout || !stuck.RecoveryStarted)
        {
            return false;
        }

        // Arrange
        IPMIKcsTestRegisters wrongCommand;
        wrongCommand.Response[1] = 2;

        packet = CreateRequest();

        // Act and assert
        if (IPMIKcsProtocol::Exchange(wrongCommand, packet) != IPMIKcsProtocol::Result::ProtocolError)
        {
            return false;
        }

        // Arrange
        IPMIKcsTestRegisters completionError;
        completionError.Response = { 0x1C, 1, 0xC1 };

        packet = CreateRequest();

        // Act and assert: BMC errors are complete responses, not transport failures.
        if (IPMIKcsProtocol::Exchange(completionError, packet) != IPMIKcsProtocol::Result::Success
         || packet.CompletionCode != 0xC1 || packet.ResponseLength != 0)
        {
            return false;
        }

        // Arrange
        IPMIKcsTestRegisters oversized;
        oversized.Response.resize(300, 0);

        packet = CreateRequest();

        // Act and assert
        if (IPMIKcsProtocol::Exchange(oversized, packet) != IPMIKcsProtocol::Result::ResponseTooLong
         || !oversized.RecoveryStarted)
        {
            return false;
        }

        // Arrange
        IPMIKcsTestRegisters missingDummy;
        missingDummy.SuppressFinalOutput = true;

        packet = CreateRequest();

        // Act and assert
        return IPMIKcsProtocol::Exchange(missingDummy, packet) == IPMIKcsProtocol::Result::Timeout;
    }

    /// <summary>
    /// Checks that SMBIOS KCS records decode to the correct address and register spacing.
    /// </summary>
    /// <returns>True if valid descriptors decode correctly and malformed records are rejected.</returns>
    bool CheckFirmware()
    {
        // Arrange
        std::vector<uint8_t> table(20, 0);
        table[0] = 38;
        table[1] = 18;
        table[4] = 1;
        table[8] = 0xA3;
        table[9] = 0x0C;

        IPMIFirmware::Interface descriptor {};

        // Act and assert
        if (!IPMIFirmware::FindKcs(table.data(), static_cast<uint32_t>(table.size()), 0, descriptor)
         || descriptor.Address != 0xCA2 || descriptor.Spacing != 1 || !descriptor.IoSpace)
        {
            return false;
        }

        // Arrange
        table[16] = 0x50;

        // Act and assert
        if (!IPMIFirmware::FindKcs(table.data(), static_cast<uint32_t>(table.size()), 0, descriptor)
         || descriptor.Address != 0xCA3 || descriptor.Spacing != 4)
        {
            return false;
        }

        // Arrange
        table[16] = 0xC0;

        // Act and assert
        if (IPMIFirmware::FindKcs(table.data(), static_cast<uint32_t>(table.size()), 0, descriptor))
        {
            return false;
        }

        // Arrange
        table[16] = 0x80;
        table[ 8] = 0;
        table[ 9] = 0;
        table[11] = 0x10;

        // Act and assert
        if (!IPMIFirmware::FindKcs(table.data(), static_cast<uint32_t>(table.size()), 0, descriptor)
         || descriptor.IoSpace || descriptor.Address != 0x10000000 || descriptor.Spacing != 16)
        {
            return false;
        }

        // Arrange
        table[1] = 2;

        // Act and assert
        return !IPMIFirmware::FindKcs(table.data(), static_cast<uint32_t>(table.size()), 0, descriptor);
    }

    /// <summary>
    /// Verifies the native monitoring allowlist's command, length and LUN validation.
    /// </summary>
    /// <returns>Whether each request is accepted or rejected as expected.</returns>
    bool CheckPolicy()
    {
        // Arrange
        auto packet = CreateRequest();

        // Act and assert
        if (!IPMI::IsMonitoringRequest(packet))
        {
            return false;
        }

        // Arrange
        packet.Command = 2;

        // Act and assert
        if (IPMI::IsMonitoringRequest(packet))
        {
            return false;
        }

        // Arrange
        packet.NetFn = IPMI::StorageNetFn;
        packet.Command = IPMI::GetSDR;
        packet.RequestLength = 6;
        packet.Request[5] = 65;

        // Act and assert
        if (IPMI::IsMonitoringRequest(packet))
        {
            return false;
        }

        // Arrange
        packet.Request[5] = 64;

        // Act and assert
        if (!IPMI::IsMonitoringRequest(packet))
        {
            return false;
        }

        // Arrange
        packet.Lun = 4;

        // Act and assert
        return !IPMI::IsMonitoringRequest(packet);
    }
}

/// <summary>
/// Runs the shared IPMI protocol, firmware-discovery and request-policy checks.
/// </summary>
/// <returns>Whether every shared IPMI check passed.</returns>
bool run_ipmi_protocol_tests()
{
    if (!CheckProtocol() || !CheckFirmware() || !CheckPolicy())
    {
        std::fprintf(stderr, "IPMI protocol, firmware or policy test failed.\n");
        return false;
    }

    return true;
}

#ifdef BLACKSHARP_IPMI_TEST_MAIN
/// <summary>
/// Runs the shared IPMI checks as a standalone test executable.
/// </summary>
/// <returns>Zero when every IPMI check passes, or one on failure.</returns>
int main()
{
    return run_ipmi_protocol_tests() ? 0 : 1;
}
#endif
