// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include "IPMIPackets.h"

/// <summary>
/// Implements IPMI 2.0 section 9 framing independently of operating-system register access.
/// </summary>
namespace IPMIKcsProtocol
{
    /// <summary>
    /// Marks a readable output byte.
    /// </summary>
    constexpr uint8_t OutputFull = 0x01;

    /// <summary>
    /// Marks a pending input byte.
    /// </summary>
    constexpr uint8_t InputFull = 0x02;

    /// <summary>
    /// Selects the two interface-state bits.
    /// </summary>
    constexpr uint8_t StateMask = 0xC0;

    /// <summary>
    /// Identifies the idle state.
    /// </summary>
    constexpr uint8_t Idle = 0x00;

    /// <summary>
    /// Identifies response transfer.
    /// </summary>
    constexpr uint8_t Read = 0x40;

    /// <summary>
    /// Identifies request transfer.
    /// </summary>
    constexpr uint8_t Write = 0x80;

    /// <summary>
    /// Aborts a failed transaction.
    /// </summary>
    constexpr uint8_t Abort = 0x60;

    /// <summary>
    /// Begins request transfer.
    /// </summary>
    constexpr uint8_t WriteStart = 0x61;

    /// <summary>
    /// Announces the final request byte.
    /// </summary>
    constexpr uint8_t WriteEnd = 0x62;

    /// <summary>
    /// Acknowledges a response byte.
    /// </summary>
    constexpr uint8_t ReadByte = 0x68;

    /// <summary>
    /// Distinguishes transport errors from IPMI completion codes.
    /// </summary>
    enum class Result
    {
        /// <summary>
        /// Indicates a complete, correlated response.
        /// </summary>
        Success,

        /// <summary>
        /// Indicates an interface already in use.
        /// </summary>
        Busy,

        /// <summary>
        /// Indicates expiry of the transaction deadline.
        /// </summary>
        Timeout,

        /// <summary>
        /// Indicates unexpected framing or response identity.
        /// </summary>
        ProtocolError,

        /// <summary>
        /// Indicates an oversized response.
        /// </summary>
        ResponseTooLong
    };

    /// <summary>
    /// Waits for the input buffer to become available within the caller's deadline.
    /// </summary>
    /// <typeparam name="Registers">The KCS register-access implementation.</typeparam>
    /// <param name="registers">The active KCS register interface.</param>
    /// <param name="status">Receives the latest KCS status byte.</param>
    /// <returns>Whether the input buffer became available.</returns>
    template<class Registers>
    bool WaitInput(Registers& registers, uint8_t& status)
    {
        // Poll until the BMC consumes the previous input byte; Wait enforces the transaction deadline.
        for (;;)
        {
            status = registers.Status();

            if ((status & InputFull) == 0)
            {
                return true;
            }

            if (!registers.Wait())
            {
                return false;
            }
        }
    }

    /// <summary>
    /// Recovers a failed exchange owned by this caller through the KCS abort handshake.
    /// </summary>
    /// <typeparam name="Registers">The KCS register-access implementation.</typeparam>
    /// <param name="registers">The active KCS register interface.</param>
    template<class Registers>
    void Recover(Registers& registers)
    {
        uint8_t status = 0;
        // Recovery gets its own short deadline because the original exchange may already have timed out.
        registers.BeginRecovery();

        if (!WaitInput(registers, status))
        {
            return;
        }

        registers.Command(Abort);

        if (!WaitInput(registers, status))
        {
            return;
        }

        if ((status & OutputFull) != 0)
        {
            registers.Data();
        }

        // The abort sequence requests an error/status byte before acknowledging the return to idle.
        registers.Data(0);

        if (!WaitInput(registers, status) || (status & StateMask) != Read)
        {
            return;
        }

        // Wait for the abort response byte within the separate recovery deadline.
        while ((status & OutputFull) == 0)
        {
            if (!registers.Wait())
            {
                return;
            }

            status = registers.Status();
        }

        registers.Data();
        registers.Data(ReadByte);

        if (WaitInput(registers, status) && (status & StateMask) == Idle && (status & OutputFull) != 0)
        {
            registers.Data();
        }
    }

    /// <summary>
    /// Transfers a complete request and verifies the response network function, LUN and command.
    /// </summary>
    /// <typeparam name="Registers">The KCS register-access implementation.</typeparam>
    /// <param name="registers">The active KCS register interface.</param>
    /// <param name="packet">The validated request and its response destination.</param>
    /// <returns>The transport and framing result.</returns>
    template<class Registers>
    Result Exchange(Registers& registers, IPMI::Packet& packet)
    {
        uint8_t status = registers.Status();

        // Leave a busy interface under its current owner's control.
        if ((status & (StateMask | InputFull)) != Idle)
        {
            return Result::Busy;
        }

        if ((status & OutputFull) != 0)
        {
            // An idle interface may still expose the dummy byte from its previous completed exchange.
            registers.Data();
        }

        registers.Command(WriteStart);
        const auto requestLength = packet.RequestLength + 2;

        // Send NetFn/LUN, command and parameters one byte at a time using the KCS write handshake.
        for (uint32_t index = 0; index < requestLength; ++index)
        {
            if (!WaitInput(registers, status))
            {
                Recover(registers);
                return Result::Timeout;
            }

            if ((status & StateMask) != Write)
            {
                Recover(registers);
                return Result::ProtocolError;
            }

            if ((status & OutputFull) != 0)
            {
                registers.Data();
            }

            if (index + 1 == requestLength)
            {
                // Mark the final data byte with WRITE_END, including requests with just NetFn/LUN and command.
                registers.Command(WriteEnd);

                if (!WaitInput(registers, status) || (status & StateMask) != Write)
                {
                    Recover(registers);
                    return Result::ProtocolError;
                }

                if ((status & OutputFull) != 0)
                {
                    registers.Data();
                }
            }

            const auto value = index == 0 ? static_cast<uint8_t>((packet.NetFn << 2) | packet.Lun)
                             : index == 1 ? packet.Command : packet.Request[index - 2];
            registers.Data(value);
        }

        uint8_t response[IPMI::MaximumResponseLength + 3] = {};
        uint32_t count = 0;

        // Collect and acknowledge response bytes until the BMC supplies its final idle-state dummy byte.
        for (;;)
        {
            if (!WaitInput(registers, status))
            {
                Recover(registers);
                return Result::Timeout;
            }

            const auto state = status & StateMask;

            if (state != Read && state != Idle)
            {
                Recover(registers);
                return Result::ProtocolError;
            }

            if ((status & OutputFull) == 0)
            {
                if (!registers.Wait())
                {
                    Recover(registers);
                    return Result::Timeout;
                }

                continue;
            }

            const auto value = registers.Data();

            if (state == Idle)
            {
                // The idle-state dummy byte marks the end of the KCS response.
                break;
            }

            if (count == sizeof(response))
            {
                Recover(registers);
                return Result::ResponseTooLong;
            }

            response[count++] = value;
            registers.Data(ReadByte);
        }

        // Match the completed frame to this request before returning its payload.
        if (count < 3 || response[0] != static_cast<uint8_t>(((packet.NetFn | 1) << 2) | packet.Lun)
         || response[1] != packet.Command)
        {
            return Result::ProtocolError;
        }

        packet.CompletionCode = response[2];
        packet.ResponseLength = count - 3;

        // Copy command data into the response payload; framing and completion are stored separately.
        for (uint32_t index = 0; index < packet.ResponseLength; ++index)
        {
            packet.Response[index] = response[index + 3];
        }

        return Result::Success;
    }
}
