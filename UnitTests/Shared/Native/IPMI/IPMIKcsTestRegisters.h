// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "Shared/IPMI/IPMIKcsProtocol.h"
#include <vector>

/// <summary>
/// Simulates both sides of the KCS framing handshake in memory.
/// </summary>
class IPMIKcsTestRegisters
{
public:
    /// <summary>
    /// Stores the response header, completion code and payload.
    /// </summary>
    std::vector<uint8_t> Response { 0x1C, 1, 0, 0x42 };

    /// <summary>
    /// Captures request bytes written to the BMC.
    /// </summary>
    std::vector<uint8_t> Request;

    /// <summary>
    /// Captures KCS framing commands.
    /// </summary>
    std::vector<uint8_t> Commands;

    /// <summary>
    /// Stores the simulated interface state.
    /// </summary>
    uint8_t State = IPMIKcsProtocol::Idle;

    /// <summary>
    /// Marks a readable data byte.
    /// </summary>
    bool OutputAvailable = false;

    /// <summary>
    /// Makes the input buffer stop accepting data after write start.
    /// </summary>
    bool StuckInput = false;

    /// <summary>
    /// Suppresses the output-full flag for the final dummy byte.
    /// </summary>
    bool SuppressFinalOutput = false;

    /// <summary>
    /// Records that the abort handshake was started.
    /// </summary>
    bool RecoveryStarted = false;

    /// <summary>
    /// Records the final-request-byte marker.
    /// </summary>
    bool End = false;

    /// <summary>
    /// Tracks the abort handshake independently of a normal response.
    /// </summary>
    bool Recovering = false;

    /// <summary>
    /// Stores the response byte index.
    /// </summary>
    unsigned Position = 0;

    /// <summary>
    /// Counts wait calls toward the simulated deadline on the tenth attempt.
    /// </summary>
    unsigned WaitCount = 0;

    /// <summary>
    /// Returns the current state and buffer flags.
    /// </summary>
    /// <returns>The simulated KCS status register.</returns>
    uint8_t Status()
    {
        return State | (OutputAvailable ? IPMIKcsProtocol::OutputFull : 0)
             | (StuckInput && !Commands.empty() ? IPMIKcsProtocol::InputFull : 0);
    }

    /// <summary>
    /// Returns the next data byte and clears the output flag.
    /// </summary>
    /// <returns>The current response byte when reading a normal response, or zero otherwise.</returns>
    uint8_t Data()
    {
        OutputAvailable = false;
        return State == IPMIKcsProtocol::Read && !Recovering ? Response[Position] : 0;
    }

    /// <summary>
    /// Updates the simulated KCS state for a data-register write.
    /// </summary>
    /// <param name="value">The request byte or read acknowledgement written by the protocol.</param>
    void Data(uint8_t value)
    {
        if (Recovering)
        {
            // Model the abort status read and acknowledgement separately from the normal response.
            State = value == IPMIKcsProtocol::ReadByte ? IPMIKcsProtocol::Idle : IPMIKcsProtocol::Read;

            OutputAvailable = true;
            return;
        }

        if (State == IPMIKcsProtocol::Write)
        {
            Request.push_back(value);

            if (End)
            {
                State = IPMIKcsProtocol::Read;
                OutputAvailable = true;
            }
        }
        else if (State == IPMIKcsProtocol::Read && value == IPMIKcsProtocol::ReadByte)
        {
            // Advance to the next byte and switch to idle at the end of the response.
            ++Position;

            State = Position == Response.size() ? IPMIKcsProtocol::Idle : IPMIKcsProtocol::Read;

            OutputAvailable = State != IPMIKcsProtocol::Idle || !SuppressFinalOutput;
        }
    }

    /// <summary>
    /// Records a framing command and updates the simulated handshake state.
    /// </summary>
    /// <param name="value">The KCS framing command written by the protocol.</param>
    void Command(uint8_t value)
    {
        Commands.push_back(value);

        if (value == IPMIKcsProtocol::WriteStart)
        {
            State = IPMIKcsProtocol::Write;
            OutputAvailable = true;
        }
        else if (value == IPMIKcsProtocol::WriteEnd)
        {
            End = true;
        }
        else if (value == IPMIKcsProtocol::Abort)
        {
            Recovering = true;

            State = IPMIKcsProtocol::Write;
            OutputAvailable = true;
        }
    }

    /// <summary>
    /// Counts wait calls and reports whether fewer than ten have occurred.
    /// </summary>
    /// <returns>Whether the incremented wait count is below ten.</returns>
    bool Wait()
    {
        return ++WaitCount < 10;
    }

    /// <summary>
    /// Marks recovery as started and resets the wait count.
    /// </summary>
    void BeginRecovery()
    {
        RecoveryStarted = true;
        WaitCount = 0;
    }
};
