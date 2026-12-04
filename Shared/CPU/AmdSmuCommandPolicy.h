// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

namespace AmdSmuCommandPolicy
{
    /// <summary>
    /// Identifies the supported Matisse/Vermeer root complex.
    /// </summary>
    constexpr uint16_t MatisseVermeerHostBridgeDeviceID = 0x1480;

    /// <summary>
    /// Identifies the Matisse/Vermeer RSMU message register.
    /// </summary>
    constexpr uint32_t RsmuMessageRegister  = 0x03B10524;

    /// <summary>
    /// Identifies the Matisse/Vermeer RSMU response register.
    /// </summary>
    constexpr uint32_t RsmuResponseRegister = 0x03B10570;

    /// <summary>
    /// Identifies the first Matisse/Vermeer RSMU argument register.
    /// </summary>
    constexpr uint32_t RsmuArgumentRegister = 0x03B10A40;

    /// <summary>
    /// Identifies the RSMU command that returns the firmware version.
    /// </summary>
    constexpr uint32_t GetFirmwareVersion = 0x02;

    /// <summary>
    /// Identifies the RSMU command that returns the PM table version.
    /// </summary>
    constexpr uint32_t GetPmTableVersion  = 0x08;

    /// <summary>
    /// The number of argument and result registers in an SMU mailbox.
    /// </summary>
    constexpr uint32_t AmdSmuMailboxArgumentRegisterCount = 6;

    /// <summary>
    /// The register addresses identifying an SMU mailbox.
    /// </summary>
    struct MailboxRegisterSet
    {
        /// <summary>
        /// The command register address.
        /// </summary>
        uint32_t MessageRegister;

        /// <summary>
        /// The completion register address.
        /// </summary>
        uint32_t ResponseRegister;

        /// <summary>
        /// The first argument register address.
        /// </summary>
        uint32_t ArgumentRegister;
    };

    /// <summary>
    /// The Summit Ridge and Pinnacle Ridge mailbox register set.
    /// </summary>
    constexpr MailboxRegisterSet EarlyDesktopMailbox = { 0x03B1051C, 0x03B10568, 0x03B10590 };

    /// <summary>
    /// The RSMU mailbox register set.
    /// </summary>
    constexpr MailboxRegisterSet RsmuMailbox = { RsmuMessageRegister, RsmuResponseRegister, RsmuArgumentRegister };

    /// <summary>
    /// The Raven Ridge, Picasso, Dali and Renoir mailbox register set.
    /// </summary>
    constexpr MailboxRegisterSet EarlyApuMailbox = { 0x03B10A20, 0x03B10A80, 0x03B10A88 };

    /// <summary>
    /// The command identifiers accepted on the supported direct SMU mailboxes.
    /// </summary>
    constexpr uint32_t RawCommandIDs[] =
    {
        3, 4, 5, 6, GetPmTableVersion, 10, 11, 12, 13, 14, 15, 20, 35, 54, 58, 61, 66, 67,
        71, 84, 89, 91, 92, 95, 98, 101, 102, 104, 108, 109, 110, 111, 112, 119, 123,
    };

    /// <summary>
    /// Combines the decoded CPU family and model into a profile key.
    /// </summary>
    /// <param name="family">The decoded CPU family.</param>
    /// <param name="model">The decoded eight-bit CPU model.</param>
    /// <returns>The family in the high bits and the model in the low byte.</returns>
    constexpr uint32_t FamilyModel(uint32_t family, uint32_t model)
    {
        return (family << 8) | model;
    }

    /// <summary>
    /// Looks up the direct SMU mailbox register set for an exact CPU family and model.
    /// </summary>
    /// <param name="family">The decoded CPU family.</param>
    /// <param name="model">The decoded eight-bit CPU model.</param>
    /// <returns>The register set, or null if the CPU has no direct mailbox profile.</returns>
    constexpr const MailboxRegisterSet* GetRawMailboxRegisterSet(uint32_t family, uint32_t model)
    {
        switch (FamilyModel(family, model))
        {
            case FamilyModel(0x17, 0x01):
            case FamilyModel(0x17, 0x08):
                return &EarlyDesktopMailbox;
            case FamilyModel(0x17, 0x31):
            case FamilyModel(0x17, 0x71):
            case FamilyModel(0x19, 0x20):
            case FamilyModel(0x19, 0x21):
            case FamilyModel(0x19, 0x61):
            case FamilyModel(0x1A, 0x44):
                return &RsmuMailbox;
            case FamilyModel(0x17, 0x11):
            case FamilyModel(0x17, 0x18):
            case FamilyModel(0x17, 0x20):
            case FamilyModel(0x17, 0x60):
                return &EarlyApuMailbox;
            default:
                return nullptr;
        }
    }

    /// <summary>
    /// Checks a direct command's CPU mailbox registers, argument counts and command identifier.
    /// </summary>
    /// <typeparam name="Packet">The type carrying the SMU command and mailbox fields.</typeparam>
    /// <param name="family">The decoded CPU family.</param>
    /// <param name="model">The decoded CPU model.</param>
    /// <param name="packet">The requested SMU command and mailbox layout.</param>
    /// <returns>True if the request matches the CPU's mailbox and direct command policy.</returns>
    template <typename Packet>
    constexpr bool IsRawCommandAllowed(uint32_t family, uint32_t model, const Packet& packet)
    {
        const auto* registers = GetRawMailboxRegisterSet(family, model);

        if (registers == nullptr
         || packet.MessageRegister  != registers->MessageRegister
         || packet.ResponseRegister != registers->ResponseRegister
         || packet.ArgumentRegister != registers->ArgumentRegister
         || packet.ArgumentCount    > AmdSmuMailboxArgumentRegisterCount
         || packet.ResultCount      > AmdSmuMailboxArgumentRegisterCount)
        {
            return false;
        }

        if (packet.Message == GetFirmwareVersion)
        {
            const auto signature = FamilyModel(family, model);

            return (signature == FamilyModel(0x17, 0x71)
                ||  signature == FamilyModel(0x19, 0x20)
                ||  signature == FamilyModel(0x19, 0x21))
                && packet.ArgumentCount == 0
                && packet.ResultCount   == 1;
        }

        // Compare the requested command identifier with each entry in the direct command allowlist.
        for (const auto commandID : RawCommandIDs)
        {
            if (packet.Message == commandID)
            {
                return true;
            }
        }

        return false;
    }

    /// <summary>
    /// Checks the additional PCI device restriction for the RSMU firmware version query.
    /// </summary>
    /// <param name="message">The validated direct SMU command identifier.</param>
    /// <param name="deviceID">The AMD host bridge's PCI device identifier.</param>
    /// <returns>True for a permitted host bridge.</returns>
    constexpr bool IsRawCommandHostBridgeAllowed(uint32_t message, uint16_t deviceID)
    {
        return message != GetFirmwareVersion || deviceID == MatisseVermeerHostBridgeDeviceID;
    }

    /// <summary>
    /// Describes a fixed PM table command sequence and its only permitted arguments.
    /// </summary>
    struct PmtCommandProfile
    {
        /// <summary>
        /// Stores the optional command that enables PM table access.
        /// </summary>
        uint32_t Enable;

        /// <summary>
        /// Stores the command that reads the PM table layout version.
        /// </summary>
        uint32_t Version;

        /// <summary>
        /// Stores the command that copies the PM table from the SMU to system memory.
        /// </summary>
        uint32_t Transfer;

        /// <summary>
        /// Stores the table selector passed to the transfer command.
        /// </summary>
        uint32_t TransferArgument;

        /// <summary>
        /// Stores the optional command that selects the PM table.
        /// </summary>
        uint32_t Set;

        /// <summary>
        /// Stores the table selector passed to the set command.
        /// </summary>
        uint32_t SetArgument;

        /// <summary>
        /// Stores the command that reads the firmware-selected table address.
        /// </summary>
        uint32_t Address;

        /// <summary>
        /// Stores the table selector passed to the address command.
        /// </summary>
        uint32_t AddressArgument;
    };

    /// <summary>
    /// Defines the first-generation Zen desktop PMT sequence.
    /// </summary>
    constexpr PmtCommandProfile EarlyZenPmt = { 14, 13, 10, 0, 11, 0, 12, 0 };

    /// <summary>
    /// Defines the PMT sequence for early Zen APUs.
    /// </summary>
    constexpr PmtCommandProfile EarlyApuPmt = { 0, 12, 61, 3, 10, 3, 11, 3 };

    /// <summary>
    /// Defines the PMT sequence for the Matisse/Vermeer-era RSMU profiles.
    /// </summary>
    constexpr PmtCommandProfile RsmuPmt = { 0, GetPmTableVersion, 5, 0, 0, 0, 6, 0 };

    /// <summary>
    /// Defines the later APU PMT sequence selecting table 3.
    /// </summary>
    constexpr PmtCommandProfile ApuTransferTable3Pmt = { 0, 6, 101, 3, 0, 0, 102, 0 };

    /// <summary>
    /// Defines the later APU PMT sequence selecting table 0.
    /// </summary>
    constexpr PmtCommandProfile ApuTransferTable0Pmt = { 0, 6, 101, 0, 0, 0, 102, 0 };

    /// <summary>
    /// Defines the PMT sequence used by newer desktop-family processors.
    /// </summary>
    constexpr PmtCommandProfile NewerDesktopPmt = { 0, 5, 3, 0, 0, 0, 4, 0 };

    /// <summary>
    /// Looks up the PM table command profile for an exact CPU family and model.
    /// </summary>
    /// <param name="family">The decoded CPU family.</param>
    /// <param name="model">The decoded CPU model.</param>
    /// <returns>The matching command profile, or null for an unlisted CPU.</returns>
    constexpr const PmtCommandProfile* GetPmtCommandProfile(uint32_t family, uint32_t model)
    {
        switch (FamilyModel(family, model))
        {
            case FamilyModel(0x17, 0x00):
            case FamilyModel(0x17, 0x01):
            case FamilyModel(0x17, 0x08):
                return &EarlyZenPmt;
            case FamilyModel(0x17, 0x10):
            case FamilyModel(0x17, 0x11):
            case FamilyModel(0x17, 0x18):
            case FamilyModel(0x17, 0x20):
                return &EarlyApuPmt;
            case FamilyModel(0x17, 0x30):
            case FamilyModel(0x17, 0x31):
            case FamilyModel(0x17, 0x70):
            case FamilyModel(0x17, 0x71):
            case FamilyModel(0x19, 0x00):
            case FamilyModel(0x19, 0x01):
            case FamilyModel(0x19, 0x08):
            case FamilyModel(0x19, 0x09):
            case FamilyModel(0x19, 0x20):
            case FamilyModel(0x19, 0x21):
                return &RsmuPmt;
            case FamilyModel(0x17, 0x60):
            case FamilyModel(0x17, 0x68):
            case FamilyModel(0x17, 0x90):
                return &ApuTransferTable3Pmt;
            case FamilyModel(0x17, 0xA0):
            case FamilyModel(0x19, 0x40):
            case FamilyModel(0x19, 0x41):
            case FamilyModel(0x19, 0x44):
            case FamilyModel(0x19, 0x50):
            case FamilyModel(0x19, 0x51):
            case FamilyModel(0x19, 0x58):
            case FamilyModel(0x19, 0x70):
            case FamilyModel(0x19, 0x74):
            case FamilyModel(0x19, 0x75):
            case FamilyModel(0x19, 0x78):
            case FamilyModel(0x1A, 0x20):
            case FamilyModel(0x1A, 0x21):
            case FamilyModel(0x1A, 0x24):
                return &ApuTransferTable0Pmt;
            case FamilyModel(0x19, 0x10):
            case FamilyModel(0x19, 0x11):
            case FamilyModel(0x19, 0x18):
            case FamilyModel(0x19, 0x19):
            case FamilyModel(0x19, 0x60):
            case FamilyModel(0x19, 0x61):
            case FamilyModel(0x19, 0xA0):
            case FamilyModel(0x19, 0xA1):
            case FamilyModel(0x1A, 0x40):
            case FamilyModel(0x1A, 0x41):
            case FamilyModel(0x1A, 0x44):
                return &NewerDesktopPmt;
            default:
                return nullptr;
        }
    }

    /// <summary>
    /// Compares the PM table command and argument fields with the selected CPU profile.
    /// </summary>
    /// <typeparam name="Packet">The type carrying the PM table command and argument fields.</typeparam>
    /// <param name="family">The decoded CPU family.</param>
    /// <param name="model">The decoded CPU model.</param>
    /// <param name="packet">The requested PM table command sequence.</param>
    /// <returns>True if a profile exists and every command and argument field matches.</returns>
    template <typename Packet>
    constexpr bool IsPmtProfileAllowed(uint32_t family, uint32_t model, const Packet& packet)
    {
        const auto* profile = GetPmtCommandProfile(family, model);

        return profile != nullptr
            && packet.EnableMessage    == profile->Enable
            && packet.VersionMessage   == profile->Version
            && packet.TransferMessage  == profile->Transfer
            && packet.TransferArgument == profile->TransferArgument
            && packet.SetMessage       == profile->Set
            && packet.SetArgument      == profile->SetArgument
            && packet.AddressMessage   == profile->Address
            && packet.AddressArgument  == profile->AddressArgument;
    }
}
