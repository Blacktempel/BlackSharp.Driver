// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <cerrno>
#include <cstdint>

#include "../../Shared/EmbeddedController/DellSmi.h"

namespace DellSmiTransport
{
    /// <summary>
    /// Records the result of the Dell diagnostic signature probes.
    /// </summary>
    enum class PlatformState
    {
        /// <summary>
        /// Indicates that the firmware signature has not been queried.
        /// </summary>
        Unknown,

        /// <summary>
        /// Indicates that a diagnostic probe returned the Dell signature.
        /// </summary>
        Supported,

        /// <summary>
        /// Indicates that both diagnostic probes failed signature validation.
        /// </summary>
        Unsupported
    };

    /// <summary>
    /// Revokes port access and restores the saved processor affinity.
    /// </summary>
    /// <typeparam name="Access">Supplies port-permission and affinity operations.</typeparam>
    /// <param name="access">The current processor and port-access owner.</param>
    /// <param name="portsGranted">Whether port access was granted for this transaction.</param>
    /// <param name="error">Retains the transaction error or receives the first cleanup error.</param>
    /// <returns>Whether the transaction and required cleanup operations succeeded.</returns>
    template<typename Access>
    bool finish(Access& access, bool portsGranted, int& error)
    {
        int cleanupError = 0;

        if (portsGranted && !access.revoke_ports(cleanupError) && error == 0)
        {
            error = cleanupError != 0 ? cleanupError : EIO;
        }

        cleanupError = 0;

        if (!access.restore_affinity(cleanupError) && error == 0)
        {
            error = cleanupError != 0 ? cleanupError : EIO;
        }

        return error == 0;
    }

    /// <summary>
    /// Validates the Dell signature and executes a command on the selected processor.
    /// </summary>
    /// <typeparam name="Access">Supplies processor binding, port permissions and firmware execution.</typeparam>
    /// <param name="access">The processor and port-access owner.</param>
    /// <param name="platform">Caches the diagnostic signature result.</param>
    /// <param name="command">The allowlisted Dell SMI command.</param>
    /// <param name="argument">The value supplied in EBX.</param>
    /// <param name="extraValue">The ECX value supplied for a write.</param>
    /// <param name="isWrite">Whether the request writes to firmware.</param>
    /// <param name="response">Receives the firmware registers when the transaction and cleanup succeed.</param>
    /// <param name="error">Receives a validation, firmware, affinity or permission error.</param>
    /// <returns>Whether the command and cleanup completed successfully.</returns>
    template<typename Access>
    bool execute(
        Access& access,
        PlatformState& platform,
        std::uint32_t command,
        std::uint32_t argument,
        std::uint32_t extraValue,
        bool isWrite,
        DellSmi::Registers& response,
        int& error)
    {
        error = 0;

        if (command > DellSmi::MaximumCommand
         || argument > DellSmi::MaximumArgument
         || extraValue > DellSmi::MaximumExtraValue
         || !DellSmi::IsSupportedCommand(command, isWrite))
        {
            error = EINVAL;

            return false;
        }

        if (platform == PlatformState::Unsupported)
        {
            error = ENOTSUP;

            return false;
        }

        if (!access.pin_processor_zero(error))
        {
            if (error == 0)
            {
                error = EIO;
            }

            return false;
        }

        if (!access.grant_ports(error))
        {
            if (error == 0)
            {
                error = EIO;
            }

            return finish(access, false, error);
        }

        if (platform == PlatformState::Unknown)
        {
            platform = PlatformState::Unsupported;

            constexpr std::uint32_t probes[] =
            {
                DellSmi::ProbeCommandPrimary,
                DellSmi::ProbeCommandAlternate
            };

            // Submit each diagnostic command and accept the first validated Dell signature.
            for (const auto probeCommand : probes)
            {
                DellSmi::Registers probe {};
                probe.Eax = probeCommand;

                const auto request = probe;
                access.invoke(probe);

                if (DellSmi::GetResponseStatus(request, false, probe) == DellSmi::ResponseStatus::Success
                 && DellSmi::HasSignature(probe))
                {
                    platform = PlatformState::Supported;

                    break;
                }
            }

            if (platform == PlatformState::Unsupported)
            {
                error = ENOTSUP;

                return finish(access, true, error);
            }
        }

        DellSmi::Registers registers {};
        registers.Eax = command;
        registers.Ebx = argument;
        registers.Ecx = isWrite ? extraValue : 0;

        const auto request = registers;
        access.invoke(registers);

        switch (DellSmi::GetResponseStatus(request, isWrite, registers))
        {
            case DellSmi::ResponseStatus::FirmwareError:
                error = EPROTO;
                break;
            case DellSmi::ResponseStatus::UnsupportedCommand:
                error = ENOTSUP;
                break;
            default:
                break;
        }

        if (!finish(access, true, error))
        {
            return false;
        }

        response = registers;

        return true;
    }
}
