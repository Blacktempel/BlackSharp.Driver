// SPDX-License-Identifier: MPL-2.0

#include <SuperIO/SuperIOHelpers.h>

#include <Device.h>
#include <Core.h>
#include <HardwareAccessPorts.h>
#include <SuperIO/SuperIOConstants.h>
#include <include/ite8883_bridge.h>

namespace
{
    /// <summary>
    /// Determines whether a runtime access must honor the Nuvoton eSIO page-port ownership byte.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="flags">The active option or access flags.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool RuntimeAccessUsesNuvotonEsioPageMutex(const MainboardChipInfo& chip, uint16 flags)
    {
        return (flags & MainboardChipRegisterAccessFlagUseEsioPageMutex) != 0
            || (chip.Flags & MainboardChipFlagRuntimeUsesEsioPageMutex) != 0;
    }

    /// <summary>
    /// Determines whether a stored runtime port is nonzero and belongs to an allowlisted hardware window.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsStoredRuntimePortSafe(uint16 port)
    {
        return port != 0 && HardwareAccessPorts::IsSafeIoPortRange(port, 1);
    }

    /// <summary>
    /// Waits for the Nuvoton eSIO page port to become unowned, then forcibly releases a stale owner after timeout.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool WaitForNuvotonEsioPagePortRelease(const MainboardChipInfo& chip)
    {
        if (!IsStoredRuntimePortSafe(chip.RuntimeBankPort))
        {
            return false;
        }

        for (uint32 elapsed = 0; elapsed < NuvotonEsioPageWaitTimeoutMs; ++elapsed)
        {
            if (ReadPort8(chip.RuntimeBankPort) == NuvotonEsioPageReleased)
            {
                return true;
            }

            sleepMs(1);
        }

        // If another accessor did not release the PagePort within the timeout,
        // force the release value before continuing.
        WritePort8(chip.RuntimeBankPort, NuvotonEsioPageReleased);

        return true;
    }

    /// <summary>
    /// Performs an atomic Nuvoton eSIO page/index/data register read.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="bank">The bank used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ReadNuvotonEsioRuntimeRegister(const MainboardChipInfo& chip, uint8 bank, uint8 index, uint8& value)
    {
        if (IsInvalidRuntimeBase(chip.BaseAddress)
         || !IsStoredRuntimePortSafe(chip.RuntimeBankPort)
         || !IsStoredRuntimePortSafe(chip.RuntimeIndexPort)
         || !IsStoredRuntimePortSafe(chip.RuntimeDataPort))
        {
            return false;
        }

        if (!WaitForNuvotonEsioPagePortRelease(chip))
        {
            return false;
        }

        // Prevent interrupt interleaving while the global eSIO page and index selectors are programmed.
        const auto oldIrql = KfRaiseIrql(HIGH_LEVEL);

        WritePort8(chip.RuntimeBankPort, bank);
        WritePort8(chip.RuntimeIndexPort, index);

        value = ReadPort8(chip.RuntimeDataPort);

        WritePort8(chip.RuntimeBankPort, NuvotonEsioPageReleased);
        // Restore the caller's original interrupt level after releasing the page selector.
        KeLowerIrql(oldIrql);

        return true;
    }

    /// <summary>
    /// Performs an atomic Nuvoton eSIO page/index/data register write.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="bank">The bank used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool WriteNuvotonEsioRuntimeRegister(const MainboardChipInfo& chip, uint8 bank, uint8 index, uint8 value)
    {
        if (IsInvalidRuntimeBase(chip.BaseAddress)
         || !IsStoredRuntimePortSafe(chip.RuntimeBankPort)
         || !IsStoredRuntimePortSafe(chip.RuntimeIndexPort)
         || !IsStoredRuntimePortSafe(chip.RuntimeDataPort))
        {
            return false;
        }

        if (!WaitForNuvotonEsioPagePortRelease(chip))
        {
            return false;
        }

        // Prevent interrupt interleaving while the global eSIO page and index selectors are programmed.
        const auto oldIrql = KfRaiseIrql(HIGH_LEVEL);

        WritePort8(chip.RuntimeBankPort, bank);
        WritePort8(chip.RuntimeIndexPort, index);
        WritePort8(chip.RuntimeDataPort, value);
        WritePort8(chip.RuntimeBankPort, NuvotonEsioPageReleased);

        // Restore the caller's original interrupt level after releasing the page selector.
        KeLowerIrql(oldIrql);

        return true;
    }

    /// <summary>
    /// Reads the current runtime bank through the chip's dedicated or indexed bank selector.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="bank">The bank used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ReadRuntimeBank(const MainboardChipInfo& chip, uint8& bank)
    {
        if ((chip.Flags & MainboardChipFlagHasBankedRuntimeIo) == 0)
        {
            bank = 0;

            return true;
        }

        if (IsStoredRuntimePortSafe(chip.RuntimeBankPort) && chip.RuntimeBankPort != chip.RuntimeDataPort)
        {
            bank = ReadPort8(chip.RuntimeBankPort);

            return true;
        }

        if (chip.BankSelectRegister != 0)
        {
            return ReadRuntimeRegister(chip, chip.BankSelectRegister, bank);
        }

        return false;
    }

    /// <summary>
    /// Selects a runtime bank through the chip's dedicated or indexed bank selector.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="bank">The bank used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool WriteRuntimeBank(const MainboardChipInfo& chip, uint8 bank)
    {
        if ((chip.Flags & MainboardChipFlagHasBankedRuntimeIo) == 0)
        {
            return bank == 0;
        }

        if (IsStoredRuntimePortSafe(chip.RuntimeBankPort) && chip.RuntimeBankPort != chip.RuntimeDataPort)
        {
            WritePort8(chip.RuntimeBankPort, bank);

            return true;
        }

        if (chip.BankSelectRegister != 0)
        {
            return WriteRuntimeRegister(chip, chip.BankSelectRegister, bank);
        }

        return false;
    }

    /// <summary>
    /// Extracts the 16-bit hardware identifier retained in a chip record.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>The value produced by get stored chip id16.</returns>
    uint16 GetStoredChipID16(const MainboardChipInfo& chip)
    {
        return static_cast<uint16>((chip.RawChipID >> 16) & 0xFFFF);
    }

    /// <summary>
    /// Confirms a configuration-mode chip identity through registers 0x20 and 0x21.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ConfigChipIDMatchesRegisters20And21(const MainboardChipInfo& chip)
    {
        const auto expected = GetStoredChipID16(chip);

        const auto high     = ReadConfigByte(chip.ConfigIndexPort, NuvotonConfigRegisterDeviceIDHigh);
        const auto low      = ReadConfigByte(chip.ConfigIndexPort, SmscRegisterDeviceIDLow);

        const auto actual   = static_cast<uint16>((static_cast<uint16>(high) << 8) | low);

        return expected == 0 || expected == actual;
    }

    /// <summary>
    /// Confirms a configuration-mode chip identity through the SMSC legacy ID registers.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ConfigChipIDMatchesSmscRegisters(const MainboardChipInfo& chip)
    {
        const auto expected = GetStoredChipID16(chip);

        const auto high     = ReadConfigByte(chip.ConfigIndexPort, SmscLegacyRegisterChipHigh);
        const auto low      = ReadConfigByte(chip.ConfigIndexPort, SmscLegacyRegisterChipLow);

        const auto actual   = static_cast<uint16>((static_cast<uint16>(high) << 8) | low);

        return expected == 0 || expected == actual;
    }

    /// <summary>
    /// Attempts to enter ITE config mode.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="key">The key used by the operation.</param>
    /// <param name="useDouble87Entry">The use double87 entry used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryEnterIteConfigMode(const MainboardChipInfo& chip, uint16 key, bool useDouble87Entry)
    {
        if (useDouble87Entry)
        {
            EnterIteSuperIoConfigDouble87(chip.ConfigIndexPort);
        }
        else if (key == IteConfigKeyLegacy)
        {
            EnterIteSuperIoConfigLegacy(chip.ConfigIndexPort);
        }
        else
        {
            EnterIteSuperIoConfig(chip.ConfigIndexPort, key);
        }

        if (ConfigChipIDMatchesRegisters20And21(chip))
        {
            return true;
        }

        ExitIteSuperIoConfig(chip.ConfigIndexPort);

        return false;
    }

    /// <summary>
    /// Updates runtime register bits.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <param name="mask">The mask used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool SetRuntimeRegisterBits(MainboardChipInfo& chip, uint8 index, uint8 mask)
    {
        uint8 value = 0;

        if (!ReadRuntimeRegister(chip, index, value))
        {
            return false;
        }

        if ((value & mask) == mask)
        {
            return true;
        }

        WriteRuntimeRegister(chip, index, static_cast<uint8>(value | mask));

        sleepMs(250);

        return true;
    }

    /// <summary>
    /// Determines whether a Nuvoton generation requires enabling VBAT-backed monitoring registers.
    /// </summary>
    /// <param name="chipHigh">The chip high used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool NuvotonNeedsVbatEnable(uint8 chipHigh)
    {
        return ContainsValue(NuvotonVbatEnableChipIDs, chipHigh);
    }

    /// <summary>
    /// Determines whether a Nuvoton generation separately gates VBAT voltage measurement.
    /// </summary>
    /// <param name="chipHigh">The chip high used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool NuvotonNeedsVbatVoltageEnable(uint8 chipHigh)
    {
        return ContainsValue(NuvotonVbatVoltageEnableChipIDs, chipHigh);
    }

    /// <summary>
    /// Recognizes Fintek devices through the documented masked family ID and explicit compatibility table.
    /// </summary>
    /// <param name="chipID">The chip ID used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsFintekChipID(uint16 chipID)
    {
        if ((chipID & FintekCompatibleMaskedIDMask) == FintekCompatibleMaskedID)
        {
            return true;
        }

        return ContainsValue(FintekCompatibleChipIDs, chipID);
    }
}

/// <inheritdoc/>
uint8 ReadPort8(uint16 port)
{
    uint8 value;

    // Route every byte read through the central port allowlist and typed kernel accessor.
    Device::ReadIoPortUInt8(port, value);

    return value;
}

/// <inheritdoc/>
void WritePort8(uint16 port, uint8 value)
{
    // Route every byte write through the central port allowlist and typed kernel accessor.
    Device::WriteIoPortUInt8(port, value);
}

/// <inheritdoc/>
uint8 ReadConfigByte(uint16 indexPort, uint8 index)
{
    // Keep the two-port selector/data pair indivisible with respect to interrupts on the current processor.
    const auto oldIrql = KfRaiseIrql(HIGH_LEVEL);

    WritePort8(indexPort, index);
    const auto value = ReadPort8(static_cast<uint16>(indexPort + 1));

    KeLowerIrql(oldIrql);

    return value;
}

/// <inheritdoc/>
uint16 ReadSecondaryIteChipID(uint16 configIndexPort)
{
    if (configIndexPort != HardwareAccessPorts::SuperIoSecondaryIndexPort)
    {
        return 0;
    }

    // Read the two ID bytes from the current configuration state.
    const auto high = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDHigh);
    const auto low  = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDLow);

    return static_cast<uint16>((static_cast<uint16>(high) << 8) | low);
}

/// <inheritdoc/>
uint16 ReadConfiguredSecondaryIteChipID(uint16 configIndexPort)
{
    const auto id = ReadSecondaryIteChipID(configIndexPort);
    return IsOpenSecondaryIteMonitor(id) ? id : 0;
}

/// <inheritdoc/>
void WriteConfigByte(uint16 indexPort, uint8 index, uint8 value)
{
    // The outer Super I/O mutex handles other processors; elevated IRQL prevents local preemption between both writes.
    const auto oldIrql = KfRaiseIrql(HIGH_LEVEL);

    WritePort8(indexPort, index);
    WritePort8(static_cast<uint16>(indexPort + 1), value);

    KeLowerIrql(oldIrql);
}

/// <inheritdoc/>
void EnterIteSuperIoConfig(uint16 configIndexPort, uint16 key)
{
    // ITE's four-byte unlock mixes a chip key with port-dependent trailing bytes; preserve the documented order.
    WritePort8(configIndexPort, static_cast<uint8>(key >> 8));
    WritePort8(configIndexPort, static_cast<uint8>(key & 0xFF));

    WritePort8(configIndexPort, SuperIoConfigEnter55);

    WritePort8(
        configIndexPort,
        configIndexPort == HardwareAccessPorts::SuperIoPrimaryIndexPort
            ? SuperIoConfigEnter55
            : SuperIoConfigExit);
}

/// <inheritdoc/>
void EnterIteSuperIoConfigLegacy(uint16 configIndexPort)
{
    // Use the chip-specific unlock and release sequence so helper calls do not leave configuration state behind.
    if (configIndexPort < HardwareAccessPorts::SuperIoLegacyHighIndexPort)
    {
        WritePort8(configIndexPort, IteLegacyEntryLowPortStep1);
        WritePort8(configIndexPort, IteLegacyEntryLowPortStep2);
    }
    else
    {
        WritePort8(configIndexPort, IteLegacyEntryHighPortStep1);
        WritePort8(configIndexPort, IteLegacyEntryHighPortStep2);
    }

    if (configIndexPort == HardwareAccessPorts::SuperIoLegacyHighIndexPort)
    {
        WritePort8(HardwareAccessPorts::SuperIoLegacyHighIndexPort, SuperIoConfigExit);
    }
    else
    {
        WritePort8(configIndexPort, SuperIoConfigEnter55);
    }

    if (configIndexPort == HardwareAccessPorts::SuperIoSecondaryIndexPort)
    {
        WritePort8(HardwareAccessPorts::SuperIoSecondaryIndexPort, SuperIoConfigExit);
    }
    else
    {
        WritePort8(configIndexPort, SuperIoConfigEnter55);
    }
}

/// <inheritdoc/>
void EnterIteSuperIoConfigDouble87(uint16 configIndexPort)
{
    WritePort8(configIndexPort, IteConfigEnter87);
    WritePort8(configIndexPort, IteConfigEnter87);
}

/// <inheritdoc/>
void ExitStandardSuperIoConfig(uint16 configIndexPort)
{
    WritePort8(configIndexPort, SuperIoConfigExit);
}

/// <inheritdoc/>
void ExitIteSuperIoConfig(uint16 configIndexPort)
{
    WriteConfigByte(configIndexPort, IteConfigRegisterExit, IteConfigExitValue);
}

/// <inheritdoc/>
bool IsInvalidByte(uint8 value)
{
    return value == 0x00 || value == 0xFF;
}

/// <inheritdoc/>
bool IsInvalidRuntimeBase(uint16 base)
{
    return base == 0x0000
        || base == 0x00F8
        || base == 0x00FF
        || base == 0xFF00
        || base == 0xFFF8
        || base == 0xFFFF
        || !HardwareAccessPorts::IsSafeIoPortRange(base, 1);
}

/// <inheritdoc/>
uint16 ReadRuntimeBase(uint16 configIndexPort, uint8 highRegister)
{
    // Super I/O BARs are stored as adjacent big-endian bytes in configuration space.
    const auto high = ReadConfigByte(configIndexPort, highRegister);
    const auto low  = ReadConfigByte(configIndexPort, static_cast<uint8>(highRegister + 1));

    return static_cast<uint16>((static_cast<uint16>(high) << 8) | low);
}

/// <inheritdoc/>
uint16 ReadLogicalDeviceRuntimeBase(
    uint16 configIndexPort,
    uint8 logicalDeviceNumber,
    uint8 highRegister,
    uint8* oldLogicalDeviceNumber)
{
    // Logical-device selection is shared configuration state and must be restored after reading its BAR.
    const auto oldLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

    if (oldLogicalDeviceNumber != nullptr)
    {
        *oldLogicalDeviceNumber = oldLdn;
    }

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, logicalDeviceNumber);
    const auto base = ReadRuntimeBase(configIndexPort, highRegister);

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, oldLdn);

    return base;
}

/// <inheritdoc/>
uint8 ReadLogicalDeviceConfigByte(uint16 configIndexPort, uint8 logicalDeviceNumber, uint8 registerIndex)
{
    const auto oldLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, logicalDeviceNumber);
    const auto value = ReadConfigByte(configIndexPort, registerIndex);

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, oldLdn);

    return value;
}

/// <inheritdoc/>
void InitializeChipInfo(
    MainboardChipInfo& chip,
    MainboardChipVendor vendor,
    MainboardChipAccessKind accessKind,
    uint16 configIndexPort)
{
    // Start from a zeroed ABI record so every unset reserved field remains deterministic for user mode.
    RtlZeroMemory(&chip, sizeof(chip));

    chip.Size            = sizeof(MainboardChipInfo);
    chip.Version         = MAINBOARD_CHIP_INFO_VERSION;
    chip.Vendor          = vendor;
    chip.AccessKind      = accessKind;
    chip.ConfigIndexPort = configIndexPort;
    chip.ConfigDataPort  = static_cast<uint16>(configIndexPort + 1);
    chip.Flags           = MainboardChipFlagHasConfigPort;
}

/// <inheritdoc/>
void SetRuntimePortsIndexed(MainboardChipInfo& chip, uint16 base, uint16 indexOffset)
{
    // Recompute all transport flags from scratch so a reused record cannot retain a previous runtime layout.
    chip.Flags &= ~(MainboardChipFlagHasRuntimeIo
                | MainboardChipFlagHasBankedRuntimeIo
                | MainboardChipFlagRuntimeBaseInvalid
                | MainboardChipFlagRuntimeUsesDirectIo
                | MainboardChipFlagRuntimeUsesEsioPageMutex);

    chip.BaseAddress      = base;
    chip.RuntimeIndexPort = 0;
    chip.RuntimeDataPort  = 0;
    chip.RuntimeBankPort  = 0;

    // Widen before addition and validate both adjacent ports before narrowing back to uint16.
    const auto indexPort = static_cast<uint32>(base) + indexOffset;

    if (!IsInvalidRuntimeBase(base) && HardwareAccessPorts::IsSafeIoPortRange(indexPort, 2))
    {
        chip.RuntimeIndexPort = static_cast<uint16>(indexPort);
        chip.RuntimeDataPort  = static_cast<uint16>(indexPort + 1);

        chip.Flags |= MainboardChipFlagHasRuntimeIo;
    }
    else
    {
        chip.Flags |= MainboardChipFlagRuntimeBaseInvalid;
    }
}

/// <inheritdoc/>
void SetRuntimePortsDirect(MainboardChipInfo& chip, uint16 base, uint16 portCount)
{
    // Direct devices address registers as base + index. Validate the decoded window for this logical device.
    chip.Flags &= ~(MainboardChipFlagHasRuntimeIo
                | MainboardChipFlagHasBankedRuntimeIo
                | MainboardChipFlagRuntimeBaseInvalid
                | MainboardChipFlagRuntimeUsesDirectIo
                | MainboardChipFlagRuntimeUsesEsioPageMutex);

    chip.BaseAddress      = base;
    chip.RuntimeIndexPort = 0;
    chip.RuntimeDataPort  = 0;
    chip.RuntimeBankPort  = 0;

    if (!IsInvalidRuntimeBase(base) && HardwareAccessPorts::IsSafeIoPortRange(base, portCount))
    {
        chip.RuntimeDataPort = base;
        chip.Flags |= MainboardChipFlagHasRuntimeIo | MainboardChipFlagRuntimeUsesDirectIo;
    }
    else
    {
        chip.Flags |= MainboardChipFlagRuntimeBaseInvalid;
    }
}

/// <inheritdoc/>
void SetRuntimePortsBanked(MainboardChipInfo& chip, uint16 base)
{
    // This layout places bank, index, and data at three consecutive ports beginning at the decoded base.
    chip.Flags &= ~(MainboardChipFlagHasRuntimeIo
                | MainboardChipFlagHasBankedRuntimeIo
                | MainboardChipFlagRuntimeBaseInvalid
                | MainboardChipFlagRuntimeUsesDirectIo
                | MainboardChipFlagRuntimeUsesEsioPageMutex);

    chip.BaseAddress      = base;
    chip.RuntimeBankPort  = 0;
    chip.RuntimeIndexPort = 0;
    chip.RuntimeDataPort  = 0;

    if (!IsInvalidRuntimeBase(base) && HardwareAccessPorts::IsSafeIoPortRange(base, 3))
    {
        chip.RuntimeBankPort  = base;
        chip.RuntimeIndexPort = static_cast<uint16>(base + 1);
        chip.RuntimeDataPort  = static_cast<uint16>(base + 2);
        chip.Flags |= MainboardChipFlagHasRuntimeIo | MainboardChipFlagHasBankedRuntimeIo;
    }
    else
    {
        chip.Flags |= MainboardChipFlagRuntimeBaseInvalid;
    }
}

/// <inheritdoc/>
void SetRuntimePortsNuvotonEsio(MainboardChipInfo& chip, uint16 base)
{
    // NCT668x/NCT5887D use page, index, and data at base + 4 rather than the classic Nuvoton bank protocol.
    chip.Flags &= ~(MainboardChipFlagHasRuntimeIo
                | MainboardChipFlagHasBankedRuntimeIo
                | MainboardChipFlagRuntimeBaseInvalid
                | MainboardChipFlagRuntimeUsesDirectIo
                | MainboardChipFlagRuntimeUsesEsioPageMutex);

    chip.BaseAddress      = base;
    chip.RuntimeBankPort  = 0;
    chip.RuntimeIndexPort = 0;
    chip.RuntimeDataPort  = 0;

    const auto pagePort = static_cast<uint32>(base) + 4;

    if (!IsInvalidRuntimeBase(base) && HardwareAccessPorts::IsSafeIoPortRange(pagePort, 3))
    {
        chip.RuntimeBankPort  = static_cast<uint16>(pagePort); // PagePort / eSIO lock byte.
        chip.RuntimeIndexPort = static_cast<uint16>(pagePort + 1);
        chip.RuntimeDataPort  = static_cast<uint16>(pagePort + 2);

        chip.Flags |= MainboardChipFlagHasRuntimeIo
                    | MainboardChipFlagHasBankedRuntimeIo
                    | MainboardChipFlagRuntimeUsesEsioPageMutex;
    }
    else
    {
        chip.Flags |= MainboardChipFlagRuntimeBaseInvalid;
    }
}

/// <summary>
/// Polls until the ACPI EC has consumed the preceding command or data byte.
/// </summary>
/// <param name="commandStatusPort">The command status port used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool WaitForAcpiEmbeddedControllerInputReady(uint16 commandStatusPort)
{
    // Input-buffer-full means firmware has not consumed the preceding command or byte yet.
    for (uint32 i = 0; i < AcpiEcWaitRetries; ++i)
    {
        if ((ReadPort8(commandStatusPort) & AcpiEcStatusInputBufferFull) == 0)
        {
            return true;
        }
    }

    return false;
}

/// <summary>
/// Polls until the ACPI EC has produced a response byte.
/// </summary>
/// <param name="commandStatusPort">The command status port used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool WaitForAcpiEmbeddedControllerOutputReady(uint16 commandStatusPort)
{
    // Output-buffer-full means a response byte is ready at the data port.
    for (uint32 i = 0; i < AcpiEcWaitRetries; ++i)
    {
        if ((ReadPort8(commandStatusPort) & AcpiEcStatusOutputBufferFull) != 0)
        {
            return true;
        }
    }

    return false;
}

/// <summary>
/// Discards up to 16 stale ACPI EC response bytes, stopping when the output buffer is empty.
/// </summary>
/// <param name="commandStatusPort">The command status port used by the operation.</param>
/// <param name="dataPort">The data port used by the operation.</param>
void FlushAcpiEmbeddedControllerOutput(uint16 commandStatusPort, uint16 dataPort)
{
    // Discard stale response bytes before issuing a new command, but cap draining if status never clears.
    for (uint32 i = 0; i < AcpiEcOutputFlushLimit; ++i)
    {
        if ((ReadPort8(commandStatusPort) & AcpiEcStatusOutputBufferFull) == 0)
        {
            return;
        }

        ReadPort8(dataPort);
    }
}

/// <inheritdoc/>
bool ReadAcpiEmbeddedControllerRegister(uint16 commandStatusPort, uint16 dataPort, uint8 address, uint8& value)
{
    // Follow the ACPI EC handshake: command, address, then wait for the returned data byte.
    value = 0;

    if (ReadPort8(commandStatusPort) == AcpiEcUnavailable)
    {
        return false;
    }

    FlushAcpiEmbeddedControllerOutput(commandStatusPort, dataPort);

    if (!WaitForAcpiEmbeddedControllerInputReady(commandStatusPort))
    {
        return false;
    }

    // Never write the next phase while the EC still reports its input buffer full.
    WritePort8(commandStatusPort, AcpiEcCommandRead);

    if (!WaitForAcpiEmbeddedControllerInputReady(commandStatusPort))
    {
        return false;
    }

    WritePort8(dataPort, address);

    if (!WaitForAcpiEmbeddedControllerOutputReady(commandStatusPort))
    {
        return false;
    }

    value = ReadPort8(dataPort);

    return true;
}

/// <inheritdoc/>
bool WriteAcpiEmbeddedControllerRegister(uint16 commandStatusPort, uint16 dataPort, uint8 address, uint8 value)
{
    // A write is a three-phase command/address/value exchange, with input readiness checked between every phase.
    if (ReadPort8(commandStatusPort) == AcpiEcUnavailable)
    {
        return false;
    }

    FlushAcpiEmbeddedControllerOutput(commandStatusPort, dataPort);

    if (!WaitForAcpiEmbeddedControllerInputReady(commandStatusPort))
    {
        return false;
    }

    WritePort8(commandStatusPort, AcpiEcCommandWrite);

    if (!WaitForAcpiEmbeddedControllerInputReady(commandStatusPort))
    {
        return false;
    }

    WritePort8(dataPort, address);

    if (!WaitForAcpiEmbeddedControllerInputReady(commandStatusPort))
    {
        return false;
    }

    WritePort8(dataPort, value);

    return WaitForAcpiEmbeddedControllerInputReady(commandStatusPort);
}

/// <inheritdoc/>
NTSTATUS WriteAcpiEmbeddedControllerFanCommand(
    uint16 commandStatusPort, uint16 dataPort, blacksharp_ec_fan_profile profile, uint8 command, uint8 value)
{
    if (commandStatusPort != HardwareAccessPorts::AcpiEcPrimaryCommandStatusPort
     || dataPort != HardwareAccessPorts::AcpiEcPrimaryDataPort
     || !BlackSharpEcIsFanWriteAllowed(profile, command, value))
    {
        return STATUS_ACCESS_DENIED;
    }

    if (ReadPort8(commandStatusPort) == AcpiEcUnavailable)
    {
        return STATUS_IO_DEVICE_ERROR;
    }

    FlushAcpiEmbeddedControllerOutput(commandStatusPort, dataPort);

    if (!WaitForAcpiEmbeddedControllerInputReady(commandStatusPort))
    {
        return STATUS_IO_DEVICE_ERROR;
    }

    WritePort8(commandStatusPort, command);

    if (!WaitForAcpiEmbeddedControllerInputReady(commandStatusPort))
    {
        return STATUS_IO_DEVICE_ERROR;
    }

    // Write the fan command payload and wait for the EC input buffer to clear.
    WritePort8(dataPort, value);

    return WaitForAcpiEmbeddedControllerInputReady(commandStatusPort) ? STATUS_SUCCESS : STATUS_IO_DEVICE_ERROR;
}

/// <inheritdoc/>
bool ReadRuntimeRegister(const MainboardChipInfo& chip, uint8 index, uint8& value)
{
    // EC-backed chips use the status handshake; port-mapped chips use either direct or indexed runtime I/O.
    if (chip.AccessKind == MainboardChipAccessKind::AcpiEc)
    {
        if (!IsStoredRuntimePortSafe(chip.RuntimeIndexPort) || !IsStoredRuntimePortSafe(chip.RuntimeDataPort))
        {
            return false;
        }

        return ReadAcpiEmbeddedControllerRegister(chip.RuntimeIndexPort, chip.RuntimeDataPort, index, value);
    }

    if (IsInvalidRuntimeBase(chip.BaseAddress))
    {
        return false;
    }

    // Prevent a local interrupt from splitting an indexed selector/data pair; the outer mutex covers other CPUs.
    const auto oldIrql = KfRaiseIrql(HIGH_LEVEL);

    if ((chip.Flags & MainboardChipFlagRuntimeUsesDirectIo) != 0)
    {
        const auto runtimePort = static_cast<uint32>(chip.BaseAddress) + index;

        if (!HardwareAccessPorts::IsSafeIoPortRange(runtimePort, 1))
        {
            KeLowerIrql(oldIrql);

            return false;
        }

        value = ReadPort8(static_cast<uint16>(runtimePort));
    }
    else
    {
        if (!IsStoredRuntimePortSafe(chip.RuntimeIndexPort) || !IsStoredRuntimePortSafe(chip.RuntimeDataPort))
        {
            KeLowerIrql(oldIrql);

            return false;
        }

        WritePort8(chip.RuntimeIndexPort, index);
        value = ReadPort8(chip.RuntimeDataPort);
    }

    KeLowerIrql(oldIrql);

    return true;
}

/// <inheritdoc/>
bool WriteRuntimeRegister(const MainboardChipInfo& chip, uint8 index, uint8 value)
{
    // Mirror the read transport selection and retain the same port-range validation before issuing writes.
    if (chip.AccessKind == MainboardChipAccessKind::AcpiEc)
    {
        if (!IsStoredRuntimePortSafe(chip.RuntimeIndexPort) || !IsStoredRuntimePortSafe(chip.RuntimeDataPort))
        {
            return false;
        }

        return WriteAcpiEmbeddedControllerRegister(chip.RuntimeIndexPort, chip.RuntimeDataPort, index, value);
    }

    if (IsInvalidRuntimeBase(chip.BaseAddress))
    {
        return false;
    }

    const auto oldIrql = KfRaiseIrql(HIGH_LEVEL);

    if ((chip.Flags & MainboardChipFlagRuntimeUsesDirectIo) != 0)
    {
        const auto runtimePort = static_cast<uint32>(chip.BaseAddress) + index;

        if (!HardwareAccessPorts::IsSafeIoPortRange(runtimePort, 1))
        {
            KeLowerIrql(oldIrql);

            return false;
        }

        WritePort8(static_cast<uint16>(runtimePort), value);
    }
    else
    {
        if (!IsStoredRuntimePortSafe(chip.RuntimeIndexPort) || !IsStoredRuntimePortSafe(chip.RuntimeDataPort))
        {
            KeLowerIrql(oldIrql);

            return false;
        }

        WritePort8(chip.RuntimeIndexPort, index);
        WritePort8(chip.RuntimeDataPort , value);
    }

    KeLowerIrql(oldIrql);

    return true;
}

/// <inheritdoc/>
bool ReadRuntimeRegisterWithOptionalBank(const MainboardChipInfo& chip, uint8 bank, uint8 index, uint16 flags, uint8& value)
{
    // In indexed ACPI EC mode, the bank byte supplies the standard read command's register address.
    if (chip.AccessKind == MainboardChipAccessKind::AcpiEc
     && (flags & MainboardChipRegisterAccessFlagUseIndexByte) != 0)
    {
        return index == AcpiEcCommandRead
            && ReadAcpiEmbeddedControllerRegister(chip.RuntimeIndexPort, chip.RuntimeDataPort, bank, value);
    }

    if (RuntimeAccessUsesNuvotonEsioPageMutex(chip, flags))
    {
        return ReadNuvotonEsioRuntimeRegister(chip, bank, index, value);
    }

    const auto useBank = (flags & MainboardChipRegisterAccessFlagUseBank) != 0;
    uint8      oldBank = 0;

    if (useBank)
    {
        // Preserve the current bank because sensor providers may interleave unrelated banked reads over time.
        if (!ReadRuntimeBank(chip, oldBank))
        {
            return false;
        }

        if (!WriteRuntimeBank(chip, bank))
        {
            WriteRuntimeBank(chip, oldBank);

            return false;
        }
    }

    // Perform the target access while the requested bank remains selected, then restore even when the read fails.
    const auto ok = ReadRuntimeRegister(chip, index, value);

    return !useBank
        ? ok
        : WriteRuntimeBank(chip, oldBank) && ok;
}

/// <inheritdoc/>
bool WriteRuntimeRegisterWithOptionalBank(const MainboardChipInfo& chip, uint8 bank, uint8 index, uint8 value, uint16 flags)
{
    // ACPI indexed vendor reads have no corresponding safe write contract and are explicitly rejected.
    if (chip.AccessKind == MainboardChipAccessKind::AcpiEc
     && (flags & MainboardChipRegisterAccessFlagUseIndexByte) != 0)
    {
        UNREFERENCED_PARAMETER(bank);
        UNREFERENCED_PARAMETER(index);
        UNREFERENCED_PARAMETER(value);

        return false;
    }

    if (RuntimeAccessUsesNuvotonEsioPageMutex(chip, flags))
    {
        return WriteNuvotonEsioRuntimeRegister(chip, bank, index, value);
    }

    const auto useBank = (flags & MainboardChipRegisterAccessFlagUseBank) != 0;
    uint8      oldBank = 0;

    if (useBank)
    {
        if (!ReadRuntimeBank(chip, oldBank) || !WriteRuntimeBank(chip, bank))
        {
            return false;
        }
    }

    const auto ok = WriteRuntimeRegister(chip, index, value);

    if (useBank)
    {
        WriteRuntimeBank(chip, oldBank);
    }

    return ok;
}

/// <inheritdoc/>
bool EnterChipConfigMode(const MainboardChipInfo& chip, bool& exitRequired)
{
    const auto configuredIteChipID = ReadConfiguredSecondaryIteChipID(chip.ConfigIndexPort);

    if (configuredIteChipID != 0)
    {
        // Match the stored ITE record against the chip ID visible in the open configuration mode.
        exitRequired = false;
        return chip.Vendor == MainboardChipVendor::Ite && GetStoredChipID16(chip) == configuredIteChipID;
    }

    exitRequired = chip.Vendor != MainboardChipVendor::National;

    // Use the vendor-specific entry sequence. Keyed protocols verify the live chip ID.
    switch (chip.Vendor)
    {
        case MainboardChipVendor::National:
            return true;
        case MainboardChipVendor::Smsc:
        {
            WritePort8(chip.ConfigIndexPort, SuperIoConfigEnter55);

            if (ConfigChipIDMatchesSmscRegisters(chip) || ConfigChipIDMatchesRegisters20And21(chip))
            {
                return true;
            }

            // A false-positive port must be closed immediately before another probe uses it.
            ExitStandardSuperIoConfig(chip.ConfigIndexPort);
            return false;
        }
        case MainboardChipVendor::Ite:
        {
            return TryEnterIteConfigMode(chip, IteConfigKeyLegacy, false)
                || TryEnterIteConfigMode(chip, IteConfigKeyZero, true)
                || TryEnterIteConfigMode(chip, IteConfigKey8761, false)
                || TryEnterIteConfigMode(chip, IteConfigKey8228, false);
        }
        case MainboardChipVendor::Aspeed:
        {
            WritePort8(chip.ConfigIndexPort, AspeedConfigEnter);
            WritePort8(chip.ConfigIndexPort, AspeedConfigEnter);

            if (ConfigChipIDMatchesRegisters20And21(chip))
            {
                return true;
            }

            ExitStandardSuperIoConfig(chip.ConfigIndexPort);
            return false;
        }
        case MainboardChipVendor::NuvotonWinbond:
        case MainboardChipVendor::Fintek:
        case MainboardChipVendor::Via:
        case MainboardChipVendor::AsusEmbeddedController:
        {
            WritePort8(chip.ConfigIndexPort, IteConfigEnter87);
            WritePort8(chip.ConfigIndexPort, IteConfigEnter87);

            if (ConfigChipIDMatchesRegisters20And21(chip))
            {
                return true;
            }

            ExitStandardSuperIoConfig(chip.ConfigIndexPort);
            return false;
        }
        default:
            return false;
    }
}

/// <inheritdoc/>
void ExitChipConfigMode(const MainboardChipInfo& chip)
{
    // Match ITE's register-based exit with its entry family; most other vendors use the standard 0xAA key.
    switch (chip.Vendor)
    {
        case MainboardChipVendor::National:
            return;
        case MainboardChipVendor::Ite:
        {
            ExitIteSuperIoConfig(chip.ConfigIndexPort);
            return;
        }
        default:
        {
            ExitStandardSuperIoConfig(chip.ConfigIndexPort);
            return;
        }
    }
}

/// <inheritdoc/>
bool EnsureSuperIoLogicalDeviceEnabled(uint16 configIndexPort, uint8 logicalDeviceNumber)
{
    // Select the target LDN temporarily and change activation only when firmware left it fully disabled.
    const auto oldLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, logicalDeviceNumber);

    const auto enable  = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceActivate);
    const auto changed = enable == 0;

    if (changed)
    {
        WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceActivate, SuperIoLogicalDeviceActivateEnabled);
    }

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, oldLdn);

    return changed;
}

/// <inheritdoc/>
bool IsNuvotonHardwareMonitorIoSpaceLockChip(uint16 chipID)
{
    return ContainsValue(NuvotonHardwareMonitorIoSpaceLockChipIDs, chipID);
}

/// <inheritdoc/>
bool EnsureNuvotonHardwareMonitorIoSpaceUnlocked(uint16 configIndexPort, uint16 chipID)
{
    if (!IsNuvotonHardwareMonitorIoSpaceLockChip(chipID))
    {
        return false;
    }

    const auto options = ReadConfigByte(configIndexPort, NuvotonHardwareMonitorIoSpaceLockRegister);

    if ((options & NuvotonHardwareMonitorIoSpaceLockMask) == 0)
    {
        return true;
    }

    // Preserve every option except the documented I/O-space lock bit, then verify hardware accepted the change.
    WriteConfigByte(
        configIndexPort,
        NuvotonHardwareMonitorIoSpaceLockRegister,
        static_cast<uint8>(options & ~NuvotonHardwareMonitorIoSpaceLockMask));

    return (ReadConfigByte(configIndexPort, NuvotonHardwareMonitorIoSpaceLockRegister) & NuvotonHardwareMonitorIoSpaceLockMask) == 0;
}

/// <inheritdoc/>
bool InitializeNuvotonRuntime(MainboardChipInfo& chip, uint8 chipHigh)
{
    // Some Nuvoton families require VBAT monitoring bits to be enabled before voltage registers return valid data.
    if (!NuvotonNeedsVbatEnable(chipHigh))
    {
        return false;
    }

    uint8 oldBank = 0;

    if (!ReadRuntimeRegister(chip, NuvotonBankSelectRegister, oldBank))
    {
        return false;
    }

    // Save and restore bank selection around initialization so later readers inherit the firmware/provider bank.
    WriteRuntimeRegister(chip, NuvotonBankSelectRegister, NuvotonVbatBank);

    auto initialized = SetRuntimeRegisterBits(chip, NuvotonVbatEnableRegister, NuvotonVbatEnableMask);

    if (NuvotonNeedsVbatVoltageEnable(chipHigh))
    {
        initialized = SetRuntimeRegisterBits(chip, NuvotonVbatVoltageEnableRegister, NuvotonVbatVoltageEnableMask) || initialized;
    }

    WriteRuntimeRegister(chip, NuvotonBankSelectRegister, oldBank);

    if (initialized)
    {
        chip.Flags |= MainboardChipFlagRuntimeInitialized;
    }

    return initialized;
}

/// <inheritdoc/>
bool IsKnownNationalDevice(uint8 deviceID)
{
    return deviceID == NationalDeviceNpcd379
        || deviceID == NationalDeviceIteIt8500
        || deviceID == NationalDevicePc87308
        || deviceID == NationalDevicePc87307
        || deviceID == NationalDevicePc97307
        || deviceID == NationalDevicePc87317
        || deviceID == NationalDevicePc87317Alternate
        || deviceID == NationalDevicePc87309
        || deviceID == NationalDevicePc87360
        || deviceID == NationalDevicePc87351
        || deviceID == NationalDevicePc87364
        || deviceID == NationalDevicePc87365
        || deviceID == NationalDevicePc87363
        || deviceID == NationalDevicePc87366
        || deviceID == NationalDevicePc87392
        || deviceID == NationalDevicePc87591
        || deviceID == NationalDevicePc87417
        || deviceID == NationalDevicePc87372
        || deviceID == NationalDevicePc87427
        || deviceID == NationalDevicePc87373
        || deviceID == NationalDevicePc87382;
}

/// <inheritdoc/>
bool IsNationalPc87360FamilyDevice(uint8 deviceID)
{
    return deviceID == NationalDevicePc87360
        || deviceID == NationalDevicePc87363
        || deviceID == NationalDevicePc87364
        || deviceID == NationalDevicePc87365
        || deviceID == NationalDevicePc87366;
}

/// <inheritdoc/>
bool IsKnownSmscStandardDevice(uint8 deviceID)
{
    return ContainsValue(SmscStandardDeviceIDs, deviceID);
}

/// <inheritdoc/>
bool IsSmscSchMailboxDevice(uint8 deviceID)
{
    return deviceID == SmscDeviceSch5627
        || deviceID == SmscDeviceSch5636;
}

/// <inheritdoc/>
uint8 GetSmscRuntimeLogicalDevice(uint8 deviceID)
{
    if (ContainsValue(SmscDirectFanMonitorDeviceIDs, deviceID))
    {
        return SmscLogicalDeviceFanMonitor;
    }

    if (ContainsValue(SmscB397MonitorDeviceIDs, deviceID))
    {
        return SmscLogicalDeviceB397HardwareMonitor;
    }

    return SmscLogicalDeviceHardwareMonitor;
}

/// <inheritdoc/>
bool IsKnownNuvotonCompatibleChipHigh(uint8 chipHigh)
{
    return ContainsValue(NuvotonCompatibleChipIDs, chipHigh);
}

/// <inheritdoc/>
bool UsesNuvotonAlternateRuntimeBaseRegister(uint8 chipHigh)
{
    return ContainsValue(NuvotonAlternateRuntimeBaseChipIDs, chipHigh);
}

/// <inheritdoc/>
bool IsLikelyIteChip(uint16 chipID)
{
    if (chipID >= IteChipIDRangeStart && chipID <= IteChipIDRangeEnd)
    {
        return true;
    }

    return ContainsValue(KnownIteChipIDs, chipID);
}

/// <inheritdoc/>
MainboardChipVendor GetNuvotonCompatibleChipVendor(uint16 chipID, uint8 chipHigh)
{
    if (ContainsValue(NuvotonIteCompatibleChipIDs, chipID))
    {
        return MainboardChipVendor::Ite;
    }

    if (IsFintekChipID(chipID))
    {
        return MainboardChipVendor::Fintek;
    }

    if (chipHigh == NuvotonViaCompatibleChipHigh)
    {
        return MainboardChipVendor::Via;
    }

    if (chipHigh == NuvotonAsusCompatibleChipHigh || chipHigh == NuvotonAsusCompatibleAlternateChipHigh)
    {
        return MainboardChipVendor::AsusEmbeddedController;
    }

    return MainboardChipVendor::NuvotonWinbond;
}

/// <inheritdoc/>
uint8 GetNuvotonHardwareMonitorLogicalDevice(uint16 chipID, uint8 chipHigh)
{
    UNREFERENCED_PARAMETER(chipID);
    UNREFERENCED_PARAMETER(chipHigh);

    return NuvotonHardwareMonitorLogicalDevice;
}

/// <inheritdoc/>
uint8 GetIteHardwareMonitorLogicalDevice(uint16 chipID)
{
    UNREFERENCED_PARAMETER(chipID);

    return IteHardwareMonitorLogicalDevice;
}
