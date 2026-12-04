// SPDX-License-Identifier: MPL-2.0

#include <cstdio>

#include "Shared/EmbeddedController/DellSmi.h"

namespace
{
    /// <summary>
    /// Reports a failed test condition.
    /// </summary>
    /// <param name="condition">The checked condition.</param>
    /// <param name="message">The failure description.</param>
    /// <returns>The checked condition.</returns>
    bool Expect(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "%s\n", message);
        }

        return condition;
    }

    /// <summary>
    /// Verifies the read and write directions of the allowlisted commands.
    /// </summary>
    /// <returns>Whether all access-direction checks passed.</returns>
    bool TestCommandDirections()
    {
        // Arrange
        constexpr uint32_t ReadCommands[] =
        {
            DellSmi::FanLevel, DellSmi::FanSpeed, DellSmi::FanType,
            DellSmi::FanNominalSpeed, DellSmi::FanSpeedTolerance,
            DellSmi::TemperatureValue, DellSmi::TemperatureType,
            DellSmi::AcAdapterRating, DellSmi::FanTargetAvailability,
            DellSmi::ProbeCommandPrimary, DellSmi::ProbeCommandAlternate,
        };
        constexpr uint32_t WriteCommands[] =
        {
            DellSmi::SetFanLevel,
            DellSmi::DisableAutomatic, DellSmi::EnableAutomatic,
            DellSmi::DisableAutomaticAlternate, DellSmi::EnableAutomaticAlternate,
        };
        bool passed = true;

        // Check read acceptance and write rejection for each query command.
        for (const auto command : ReadCommands)
        {
            // Act
            const auto readable = DellSmi::IsSupportedCommand(command, false);
            const auto writable = DellSmi::IsSupportedCommand(command, true);

            // Assert
            passed = Expect(readable && !writable, "A query command has an incorrect access direction.") && passed;
        }

        // Check write acceptance and read rejection for each control command.
        for (const auto command : WriteCommands)
        {
            // Act
            const auto readable = DellSmi::IsSupportedCommand(command, false);
            const auto writable = DellSmi::IsSupportedCommand(command, true);

            // Assert
            passed = Expect(!readable && writable, "A control command has an incorrect access direction.") && passed;
        }

        // Act
        const auto unknownRead = DellSmi::IsSupportedCommand(0xFFFF, false);
        const auto unknownWrite = DellSmi::IsSupportedCommand(0xFFFF, true);

        // Assert
        return Expect(!unknownRead && !unknownWrite, "An unlisted command was accepted.") && passed;
    }

    /// <summary>
    /// Verifies signature-register matching and carry-error rejection.
    /// </summary>
    /// <returns>Whether all signature checks passed.</returns>
    bool TestSignature()
    {
        // Arrange
        DellSmi::Registers response = {};
        response.Eax = DellSmi::SignatureDiag;
        response.Edx = DellSmi::SignatureDell;

        // Act
        const auto valid = DellSmi::HasSignature(response);
        response.Carry = 1;
        const auto carryError = DellSmi::HasSignature(response);

        response.Carry = 0;
        response.Edx = 0;
        const auto wrongDell = DellSmi::HasSignature(response);

        response.Edx = DellSmi::SignatureDell;
        response.Eax = 0;
        const auto wrongDiag = DellSmi::HasSignature(response);

        // Assert
        return Expect(valid && !carryError && !wrongDell && !wrongDiag, "Signature validation accepted an invalid register frame.");
    }

    /// <summary>
    /// Verifies that Dell SMI classifies read replies, changed write responses, and firmware errors correctly.
    /// </summary>
    /// <returns>Whether all response classifications matched.</returns>
    bool TestResponses()
    {
        // Arrange
        DellSmi::Registers request = {};
        request.Eax = DellSmi::SetFanLevel;
        request.Ebx = 0x0200;
        auto response = request;

        // Act
        const auto unchanged = DellSmi::GetResponseStatus(request, true, response);
        response.Ebx++;
        const auto changedArgument = DellSmi::GetResponseStatus(request, true, response);

        response = request;
        response.Eax = 0;
        const auto changedResult = DellSmi::GetResponseStatus(request, true, response);

        response.Carry = 1;
        const auto carryError = DellSmi::GetResponseStatus(request, true, response);

        response.Carry = 0;
        response.Eax = DellSmi::ErrorResponse;
        const auto errorResult = DellSmi::GetResponseStatus(request, false, response);
        const auto matchingRead = DellSmi::GetResponseStatus(request, false, request);

        // Assert
        return Expect(unchanged == DellSmi::ResponseStatus::UnsupportedCommand, "An unchanged write was accepted.")
            && Expect(changedArgument == DellSmi::ResponseStatus::Success, "A changed EBX result was rejected.")
            && Expect(changedResult == DellSmi::ResponseStatus::Success, "A changed EAX result was rejected.")
            && Expect(carryError == DellSmi::ResponseStatus::FirmwareError, "A carry error was accepted.")
            && Expect(errorResult == DellSmi::ResponseStatus::FirmwareError, "An AX error was accepted.")
            && Expect(matchingRead == DellSmi::ResponseStatus::Success, "A read matching the command value was rejected.");
    }
}

/// <summary>
/// Runs the Dell command-policy, signature and response tests.
/// </summary>
/// <returns>Zero when every check passed; otherwise, one.</returns>
int main()
{
    bool passed = TestCommandDirections();
    passed = TestSignature() && passed;
    passed = TestResponses() && passed;

    return passed ? 0 : 1;
}
