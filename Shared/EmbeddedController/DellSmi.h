// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stddef.h>
#include <stdint.h>

/// <summary>
/// Defines Dell SMI commands, register layout and firmware response checks.
/// </summary>
namespace DellSmi
{
    /// <summary>
    /// Selects the Dell SMI command port.
    /// </summary>
    constexpr uint16_t CommandPort = 0x00B2;

    /// <summary>
    /// Selects the second output port in the Dell SMI transaction sequence.
    /// </summary>
    constexpr uint16_t DelayPort = 0x0084;

    /// <summary>
    /// Limits command identifiers to the firmware's sixteen-bit field.
    /// </summary>
    constexpr uint32_t MaximumCommand = 0xFFFF;

    /// <summary>
    /// Limits the primary argument to the firmware's sixteen-bit field.
    /// </summary>
    constexpr uint32_t MaximumArgument = 0xFFFF;

    /// <summary>
    /// Limits the secondary argument to the firmware's sixteen-bit field.
    /// </summary>
    constexpr uint32_t MaximumExtraValue = 0xFFFF;

    /// <summary>
    /// Identifies the query for a fan's current speed level.
    /// </summary>
    constexpr uint32_t FanLevel = 0x00A3;

    /// <summary>
    /// Identifies the command that sets a fan's speed level.
    /// </summary>
    constexpr uint32_t SetFanLevel = 0x01A3;

    /// <summary>
    /// Identifies the fan rotational-speed query.
    /// </summary>
    constexpr uint32_t FanSpeed = 0x02A3;

    /// <summary>
    /// Identifies the fan-type query.
    /// </summary>
    constexpr uint32_t FanType = 0x03A3;

    /// <summary>
    /// Identifies the nominal-speed query for a fan and speed level.
    /// </summary>
    constexpr uint32_t FanNominalSpeed = 0x04A3;

    /// <summary>
    /// Identifies the speed-tolerance query for a fan and speed level.
    /// </summary>
    constexpr uint32_t FanSpeedTolerance = 0x05A3;

    /// <summary>
    /// Identifies the temperature-value query.
    /// </summary>
    constexpr uint32_t TemperatureValue = 0x10A3;

    /// <summary>
    /// Identifies the temperature-sensor-type query.
    /// </summary>
    constexpr uint32_t TemperatureType = 0x11A3;

    /// <summary>
    /// Identifies the AC-adapter-rating query.
    /// </summary>
    constexpr uint32_t AcAdapterRating = 0x24A3;

    /// <summary>
    /// Identifies the primary command for disabling firmware fan regulation.
    /// </summary>
    constexpr uint32_t DisableAutomatic = 0x30A3;

    /// <summary>
    /// Identifies the primary command for enabling firmware fan regulation.
    /// </summary>
    constexpr uint32_t EnableAutomatic = 0x31A3;

    /// <summary>
    /// Identifies the alternate command for disabling firmware fan regulation.
    /// </summary>
    constexpr uint32_t DisableAutomaticAlternate = 0x34A3;

    /// <summary>
    /// Identifies the alternate command for enabling firmware fan regulation.
    /// </summary>
    constexpr uint32_t EnableAutomaticAlternate = 0x35A3;

    /// <summary>
    /// Identifies the fan-target-availability query.
    /// </summary>
    constexpr uint32_t FanTargetAvailability = 0xF0A3;

    /// <summary>
    /// Identifies the primary Dell diagnostic-signature query.
    /// </summary>
    constexpr uint32_t ProbeCommandPrimary = 0xFEA3;

    /// <summary>
    /// Identifies the alternate Dell diagnostic-signature query.
    /// </summary>
    constexpr uint32_t ProbeCommandAlternate = 0xFFA3;

    /// <summary>
    /// Identifies the DIAG response in EAX.
    /// </summary>
    constexpr uint32_t SignatureDiag = 0x44494147;

    /// <summary>
    /// Identifies the DELL response in EDX.
    /// </summary>
    constexpr uint32_t SignatureDell = 0x44454C4C;

    /// <summary>
    /// Identifies the firmware error response in AX.
    /// </summary>
    constexpr uint16_t ErrorResponse = 0xFFFF;

    /// <summary>
    /// Stores the SMI register arguments, results and returned carry flag.
    /// </summary>
    struct Registers
    {
        /// <summary>
        /// Supplies the command and receives the primary result.
        /// </summary>
        uint32_t Eax;

        /// <summary>
        /// Supplies the primary argument and receives the EBX result.
        /// </summary>
        uint32_t Ebx;

        /// <summary>
        /// Supplies the secondary argument and receives the ECX result.
        /// </summary>
        uint32_t Ecx;

        /// <summary>
        /// Supplies the EDX argument and receives the EDX result.
        /// </summary>
        uint32_t Edx;

        /// <summary>
        /// Supplies and receives the ESI register.
        /// </summary>
        uint32_t Esi;

        /// <summary>
        /// Supplies and receives the EDI register.
        /// </summary>
        uint32_t Edi;

        /// <summary>
        /// Receives one when the firmware returns a set carry flag.
        /// </summary>
        uint32_t Carry;
    };

    static_assert(offsetof(Registers, Carry) == 24, "The SMI carry offset must match the assembler routine.");
    static_assert(sizeof(Registers) == 28, "The SMI register layout must match the assembler routine.");

    /// <summary>
    /// Classifies the firmware's response to an SMI transaction.
    /// </summary>
    enum class ResponseStatus : uint8_t
    {
        /// <summary>
        /// Indicates that the checked response fields contain no error.
        /// </summary>
        Success,

        /// <summary>
        /// Indicates a set carry flag or an error value in AX.
        /// </summary>
        FirmwareError,

        /// <summary>
        /// Indicates that a write returned unchanged general-purpose registers.
        /// </summary>
        UnsupportedCommand,
    };

    /// <summary>
    /// Checks whether the command is allowlisted for the requested access direction.
    /// </summary>
    /// <param name="command">The SMI command identifier.</param>
    /// <param name="isWrite">Whether the request performs a write.</param>
    /// <returns>Whether the command is allowed for that direction.</returns>
    constexpr bool IsSupportedCommand(uint32_t command, bool isWrite)
    {
        switch (command)
        {
            case FanLevel:
            case FanSpeed:
            case FanType:
            case FanNominalSpeed:
            case FanSpeedTolerance:
            case TemperatureValue:
            case TemperatureType:
            case AcAdapterRating:
            case FanTargetAvailability:
            case ProbeCommandPrimary:
            case ProbeCommandAlternate:
                return !isWrite;
            case SetFanLevel:
            case DisableAutomatic:
            case EnableAutomatic:
            case DisableAutomaticAlternate:
            case EnableAutomaticAlternate:
                return isWrite;
            default:
                return false;
        }
    }

    /// <summary>
    /// Checks the diagnostic response and its carry flag for the Dell signature pair.
    /// </summary>
    /// <param name="registers">The returned firmware register values.</param>
    /// <returns>Whether the response contains the DIAG and DELL signatures and a clear carry flag.</returns>
    constexpr bool HasSignature(const Registers& registers)
    {
        return registers.Carry == 0
            && registers.Eax == SignatureDiag
            && registers.Edx == SignatureDell;
    }

    /// <summary>
    /// Classifies carry errors, error values in AX and unchanged write responses.
    /// </summary>
    /// <param name="request">The submitted register values.</param>
    /// <param name="isWrite">Whether the request performs a write.</param>
    /// <param name="response">The returned firmware register values.</param>
    /// <returns>The result of the firmware response checks.</returns>
    constexpr ResponseStatus GetResponseStatus(const Registers& request, bool isWrite, const Registers& response)
    {
        if (response.Carry != 0 || static_cast<uint16_t>(response.Eax) == ErrorResponse)
        {
            return ResponseStatus::FirmwareError;
        }

        if (isWrite
         && response.Eax == request.Eax
         && response.Ebx == request.Ebx
         && response.Ecx == request.Ecx
         && response.Edx == request.Edx
         && response.Esi == request.Esi
         && response.Edi == request.Edi)
        {
            return ResponseStatus::UnsupportedCommand;
        }

        return ResponseStatus::Success;
    }
}
