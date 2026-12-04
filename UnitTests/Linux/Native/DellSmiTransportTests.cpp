// SPDX-License-Identifier: MPL-2.0

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "BlackSharp.Native.Linux/src/DellSmiTransport.h"

namespace
{
    /// <summary>
    /// Throws when a test expectation fails.
    /// </summary>
    /// <param name="condition">Whether the expectation is satisfied.</param>
    /// <param name="message">The failed expectation.</param>
    /// <exception cref="std::runtime_error">The condition is false.</exception>
    void expect(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    /// <summary>
    /// Identifies the synthetic response to a non-probe firmware command.
    /// </summary>
    enum class ResponseMode
    {
        /// <summary>
        /// Selects a successful result in EAX.
        /// </summary>
        Success,

        /// <summary>
        /// Selects an unchanged input register frame.
        /// </summary>
        Echo,

        /// <summary>
        /// Selects the firmware error value in AX.
        /// </summary>
        FirmwareError,

        /// <summary>
        /// Selects a set carry flag.
        /// </summary>
        Carry,

        /// <summary>
        /// Selects a change to the secondary argument register.
        /// </summary>
        SecondaryResult
    };

    /// <summary>
    /// Records simulated affinity, permission and firmware operations.
    /// </summary>
    struct TestAccess
    {
        /// <summary>
        /// Contains the recorded operation sequence.
        /// </summary>
        std::vector<std::string> Steps;

        /// <summary>
        /// Contains the submitted register frames.
        /// </summary>
        std::vector<DellSmi::Registers> Requests;

        /// <summary>
        /// Selects the diagnostic command that returns a valid signature, or zero for neither.
        /// </summary>
        std::uint32_t AcceptedProbe = DellSmi::ProbeCommandPrimary;

        /// <summary>
        /// Selects the response to non-probe commands.
        /// </summary>
        ResponseMode Response = ResponseMode::Success;

        /// <summary>
        /// Selects a simulated processor-binding failure with EINVAL.
        /// </summary>
        bool PinFailure = false;

        /// <summary>
        /// Selects a simulated port-access failure with EACCES.
        /// </summary>
        bool GrantFailure = false;

        /// <summary>
        /// Selects a simulated port-revocation failure with EPERM.
        /// </summary>
        bool RevokeFailure = false;

        /// <summary>
        /// Selects a simulated affinity-restoration failure with EBUSY.
        /// </summary>
        bool RestoreFailure = false;

        /// <summary>
        /// Indicates whether a matching diagnostic response has a set carry flag.
        /// </summary>
        bool ProbeCarry = false;

        /// <summary>
        /// Records processor binding and supplies its configured result.
        /// </summary>
        /// <param name="error">Receives the synthetic affinity error.</param>
        /// <returns>Whether the simulated binding succeeds.</returns>
        bool pin_processor_zero(int& error)
        {
            Steps.emplace_back("pin");
            error = PinFailure ? EINVAL : 0;

            return !PinFailure;
        }

        /// <summary>
        /// Records port access and supplies its configured result.
        /// </summary>
        /// <param name="error">Receives the synthetic permission error.</param>
        /// <returns>Whether the simulated port access succeeds.</returns>
        bool grant_ports(int& error)
        {
            Steps.emplace_back("grant");
            error = GrantFailure ? EACCES : 0;

            return !GrantFailure;
        }

        /// <summary>
        /// Records port revocation and supplies its configured result.
        /// </summary>
        /// <param name="error">Receives the synthetic permission error.</param>
        /// <returns>Whether the simulated revocation succeeds.</returns>
        bool revoke_ports(int& error)
        {
            Steps.emplace_back("revoke");
            error = RevokeFailure ? EPERM : 0;

            return !RevokeFailure;
        }

        /// <summary>
        /// Records affinity restoration and supplies its configured result.
        /// </summary>
        /// <param name="error">Receives the synthetic affinity error.</param>
        /// <returns>Whether the simulated restoration succeeds.</returns>
        bool restore_affinity(int& error)
        {
            Steps.emplace_back("restore");
            error = RestoreFailure ? EBUSY : 0;

            return !RestoreFailure;
        }

        /// <summary>
        /// Records the register frame and writes the configured firmware response.
        /// </summary>
        /// <param name="registers">The simulated input and output registers.</param>
        void invoke(DellSmi::Registers& registers)
        {
            Requests.push_back(registers);
            const auto command = registers.Eax;

            if (command == DellSmi::ProbeCommandPrimary || command == DellSmi::ProbeCommandAlternate)
            {
                Steps.emplace_back("probe");

                if (command == AcceptedProbe)
                {
                    registers.Eax = DellSmi::SignatureDiag;
                    registers.Edx = DellSmi::SignatureDell;
                    registers.Carry = ProbeCarry ? 1 : 0;
                }

                return;
            }

            Steps.emplace_back("command");

            switch (Response)
            {
                case ResponseMode::Success:
                    registers.Eax = 123;
                    break;
                case ResponseMode::Echo:
                    break;
                case ResponseMode::FirmwareError:
                    registers.Eax = DellSmi::ErrorResponse;
                    break;
                case ResponseMode::Carry:
                    registers.Carry = 1;
                    break;
                case ResponseMode::SecondaryResult:
                    ++registers.Ecx;
                    break;
            }
        }
    };

    /// <summary>
    /// Verifies primary signature caching, write arguments and cleanup order.
    /// </summary>
    void primary_probe_and_cached_reads()
    {
        // Arrange
        TestAccess access;
        auto platform = DellSmiTransport::PlatformState::Unknown;
        DellSmi::Registers response {};
        int error = 0;

        // Act
        const auto success = DellSmiTransport::execute(
            access, platform, DellSmi::SetFanLevel, 0x0201, 7, true, response, error);

        // Assert
        expect(success && error == 0, "The write and cleanup must succeed.");
        expect(platform == DellSmiTransport::PlatformState::Supported, "The diagnostic signature must be cached.");
        expect(access.Steps == std::vector<std::string> { "pin", "grant", "probe", "command", "revoke", "restore" },
            "The operation order must include signature validation and both cleanup operations.");
        expect(access.Requests.back().Ebx == 0x0201 && access.Requests.back().Ecx == 7,
            "Write arguments must reach EBX and ECX.");

        // Check the unused register arguments. Carry input in every submitted probe and command frame.
        for (const auto& request : access.Requests)
        {
            expect(request.Edx == 0 && request.Esi == 0 && request.Edi == 0 && request.Carry == 0,
                "Unused firmware register arguments and the carry input must be zero.");
        }

        expect(response.Eax == 123, "The response must contain the firmware result.");

        // Act
        access.Steps.clear();
        const auto read = DellSmiTransport::execute(
            access, platform, DellSmi::FanSpeedTolerance, 0x0201, 7, false, response, error);

        // Assert
        expect(read, "The read-only tolerance command must be accepted.");
        expect(access.Steps == std::vector<std::string> { "pin", "grant", "command", "revoke", "restore" },
            "A cached signature must omit additional probes.");
        expect(access.Requests.back().Ecx == 0, "Reads must submit zero in ECX.");
    }

    /// <summary>
    /// Verifies alternate signature acceptance and rejection of missing or carry-marked signatures.
    /// </summary>
    void alternate_and_unsupported_signatures()
    {
        // Arrange
        TestAccess access;
        access.AcceptedProbe = DellSmi::ProbeCommandAlternate;

        auto platform = DellSmiTransport::PlatformState::Unknown;

        DellSmi::Registers response {};
        int error = 0;

        // Act
        const auto alternate = DellSmiTransport::execute(
            access, platform, DellSmi::FanSpeed, 0, 0, false, response, error);

        // Assert
        expect(alternate && access.Requests.size() == 3, "The alternate signature must permit the requested command.");
        expect(access.Requests[1].Eax == DellSmi::ProbeCommandAlternate, "The second probe must use the alternate command.");

        // Check missing and carry-marked signatures through separate simulated access instances.
        for (bool carry : { false, true })
        {
            // Arrange
            TestAccess rejected;
            rejected.AcceptedProbe = carry ? DellSmi::ProbeCommandPrimary : 0;
            rejected.ProbeCarry = carry;
            platform = DellSmiTransport::PlatformState::Unknown;

            response.Eax = 999;

            // Act
            const auto accepted = DellSmiTransport::execute(
                rejected, platform, DellSmi::FanSpeed, 0, 0, false, response, error);

            // Assert
            expect(!accepted && error == ENOTSUP, "An invalid signature must reject the request.");
            expect(response.Eax == 999, "A rejected request must retain the supplied response.");
            expect(rejected.Steps == std::vector<std::string> { "pin", "grant", "probe", "probe", "revoke", "restore" },
                "Rejected signatures must still revoke ports and restore affinity.");

            // Act
            rejected.Steps.clear();
            DellSmiTransport::execute(rejected, platform, DellSmi::FanSpeed, 0, 0, false, response, error);

            // Assert
            expect(rejected.Steps.empty(), "An unsupported platform must omit subsequent privileged operations.");
        }
    }

    /// <summary>
    /// Verifies firmware errors, unchanged write responses and successful secondary-register results.
    /// </summary>
    void firmware_response_checks()
    {
        // Check each simulated firmware failure and its cleanup sequence.
        for (auto mode : { ResponseMode::Echo, ResponseMode::FirmwareError, ResponseMode::Carry })
        {
            // Arrange
            TestAccess access;
            access.Response = mode;

            auto platform = DellSmiTransport::PlatformState::Supported;

            DellSmi::Registers response {};
            response.Eax = 999;

            int error = 0;

            // Act
            const auto success = DellSmiTransport::execute(
                access, platform, DellSmi::SetFanLevel, 1, 0, true, response, error);

            // Assert
            expect(!success, "A firmware failure must reject the write.");
            expect(error == (mode == ResponseMode::Echo ? ENOTSUP : EPROTO), "The firmware error category must be retained.");
            expect(response.Eax == 999, "A failed write must retain the supplied response.");
            expect(access.Steps.back() == "restore", "Firmware failure cleanup must restore affinity.");
        }

        // Arrange
        TestAccess access;
        access.Response = ResponseMode::SecondaryResult;
        auto platform = DellSmiTransport::PlatformState::Supported;
        DellSmi::Registers response {};
        int error = 0;

        // Act
        const auto secondary = DellSmiTransport::execute(
            access, platform, DellSmi::SetFanLevel, 1, 0, true, response, error);

        // Assert
        expect(secondary && response.Ecx == 1, "A changed secondary register must count as a write response.");

        // Act
        access.Response = ResponseMode::Echo;
        const auto matchingRead = DellSmiTransport::execute(
            access, platform, DellSmi::FanSpeed, 0, 0, false, response, error);

        // Assert
        expect(matchingRead, "A numeric read equal to its command identifier must remain valid.");
    }

    /// <summary>
    /// Checks the errors returned by failed SMI setup and cleanup, including a firmware error followed by failed cleanup.
    /// </summary>
    void operating_system_failures()
    {
        // Arrange
        auto platform = DellSmiTransport::PlatformState::Supported;
        DellSmi::Registers response {};
        int error = 0;
        TestAccess pin;
        pin.PinFailure = true;

        // Act
        DellSmiTransport::execute(pin, platform, DellSmi::FanSpeed, 0, 0, false, response, error);

        // Assert
        expect(error == EINVAL && pin.Steps == std::vector<std::string> { "pin" }, "Failed binding must omit port access.");

        // Arrange
        TestAccess grant;
        grant.GrantFailure = true;

        // Act
        DellSmiTransport::execute(grant, platform, DellSmi::FanSpeed, 0, 0, false, response, error);

        // Assert
        expect(error == EACCES && grant.Steps == std::vector<std::string> { "pin", "grant", "restore" },
            "Failed port access must restore the saved affinity.");

        // Exercise the three cleanup-failure cases to check which error reaches the caller.
        for (int failure = 0; failure < 3; ++failure)
        {
            // Arrange
            TestAccess cleanup;
            cleanup.RevokeFailure = failure != 1;
            cleanup.RestoreFailure = failure != 0;
            cleanup.Response = failure == 2 ? ResponseMode::Carry : ResponseMode::Success;
            response.Eax = 999;

            // Act
            const auto success = DellSmiTransport::execute(
                cleanup, platform, DellSmi::FanSpeed, 0, 0, false, response, error);

            // Assert
            expect(!success && response.Eax == 999, "Cleanup failures must reject the transaction result.");
            expect(cleanup.Steps.back() == "restore", "Affinity restoration must run even when revocation fails.");
            int expectedError = EPROTO;

            if (failure == 0)
            {
                expectedError = EPERM;
            }
            else if (failure == 1)
            {
                expectedError = EBUSY;
            }

            expect(error == expectedError, "The first transaction or cleanup error must be retained.");
        }
    }

    /// <summary>
    /// Verifies command-direction and argument validation with zero access operations.
    /// </summary>
    void invalid_requests_are_rejected()
    {
        // Arrange
        TestAccess access;
        auto platform = DellSmiTransport::PlatformState::Unknown;
        DellSmi::Registers response {};
        int error = 0;

        // Act
        const auto writeTolerance = DellSmiTransport::execute(
            access, platform, DellSmi::FanSpeedTolerance, 0, 0, true, response, error);

        // Assert
        expect(!writeTolerance && error == EINVAL && access.Steps.empty(),
            "The tolerance command must be read-only.");

        // Act
        const auto oversizedArgument = DellSmiTransport::execute(
            access, platform, DellSmi::SetFanLevel, DellSmi::MaximumArgument + 1, 0, true, response, error);

        // Assert
        expect(!oversizedArgument && error == EINVAL && access.Steps.empty(),
            "An oversized argument must produce EINVAL and zero access operations.");
    }
}

/// <summary>
/// Runs the simulated Linux Dell SMI transport tests.
/// </summary>
/// <returns>Zero on success, or one when an expectation fails.</returns>
int main()
{
    try
    {
        primary_probe_and_cached_reads();
        alternate_and_unsupported_signatures();
        firmware_response_checks();
        operating_system_failures();
        invalid_requests_are_rejected();

        std::puts("Dell SMI transport tests passed.");

        return 0;
    }
    catch (const std::exception& exception)
    {
        std::fprintf(stderr, "%s\n", exception.what());

        return 1;
    }
}
