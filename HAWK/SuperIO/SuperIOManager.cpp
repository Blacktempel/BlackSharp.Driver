// SPDX-License-Identifier: MPL-2.0

#include <SuperIO/SuperIOManager.h>

#include <Device.h>
#include <Core.h>
#include <Core/SmbiosTable.h>
#include <Driver/HardwareAccessSynchronization.h>
#include <HardwareAccessPorts.h>
#include <Firmware/EcCommandFirmware.h>
#include <SuperIO/SuperIOConstants.h>
#include <SuperIO/SuperIOHelpers.h>
#include <include/ite8883_bridge.h>

namespace
{
    /// <summary>
    /// Enables the NCT6701D hardware-monitor logical device after validating its programmed I/O base.
    /// </summary>
    /// <param name="configIndexPort">The configuration index port of the validated chip.</param>
    /// <returns>Whether a valid runtime base was found and the activation bit is set.</returns>
    bool TryEnableNct6701DHardwareMonitor(uint16 configIndexPort)
    {
        const auto oldLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);
        WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, NuvotonHardwareMonitorLogicalDevice);

        // The monitor decodes an aligned eight-port I/O window outside the legacy low ports.
        const auto isValidBase = [](uint16 base)
        {
            return base >= 0x100 && (base & 7) == 0
                && !IsInvalidRuntimeBase(base) && HardwareAccessPorts::IsSafeIoPortRange(base, 8);
        };

        auto baseRegister = SuperIoRegisterRuntimeBaseHigh;
        auto base         = ReadRuntimeBase(configIndexPort, baseRegister);

        if (!isValidBase(base))
        {
            baseRegister = NuvotonAlternateRuntimeBaseHigh;
            base         = ReadRuntimeBase(configIndexPort, baseRegister);
        }

        bool enabled = false;

        // Confirm the firmware-programmed BAR before enabling its I/O window.
        if (isValidBase(base) && ReadRuntimeBase(configIndexPort, baseRegister) == base)
        {
            auto activation = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceActivate);

            if (activation != 0xFF && (activation & SuperIoLogicalDeviceActivateEnabled) == 0)
            {
                WriteConfigByte(
                    configIndexPort,
                    SuperIoRegisterLogicalDeviceActivate,
                    static_cast<uint8>(activation | SuperIoLogicalDeviceActivateEnabled));

                activation = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceActivate);
            }

            enabled = activation != 0xFF && (activation & SuperIoLogicalDeviceActivateEnabled) != 0;
        }

        WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, oldLdn);

        return enabled;
    }

    /// <summary>
    /// Reads the raw SMBIOS table and matches its baseboard to an EC fan command profile.
    /// </summary>
    /// <returns>The matched fan profile, or the unsupported profile if it cannot be identified.</returns>
    blacksharp_ec_fan_profile LoadEcFanProfile()
    {
        SmbiosTable table;

        return EcCommandFirmware::ResolveFanProfile(table.Data(), table.Length());
    }

    /// <summary>
    /// Fixed-capacity table of validated mainboard-chip transports published to callers.
    /// </summary>
    MainboardChipInfo g_Chips[SUPERIO_MAX_CHIP_COUNT];

    /// <summary>
    /// Number of populated entries in the shared chip table.
    /// </summary>
    uint32            g_ChipCount                     = 0;

    /// <summary>
    /// Stores the non-zero generation encoded into every published chip handle.
    /// </summary>
    uint32            g_ChipGeneration                = 1;

    /// <summary>
    /// Defines the number of low handle bits reserved for a chip slot.
    /// </summary>
    constexpr uint32 MainboardChipHandleIndexBitCount = 5;

    /// <summary>
    /// Defines the mask used to recover a chip slot from an opaque handle.
    /// </summary>
    constexpr uint32 MainboardChipHandleIndexMask     = (1u << MainboardChipHandleIndexBitCount) - 1;

    /// <summary>
    /// Defines the largest generation representable in an opaque chip handle.
    /// </summary>
    constexpr uint32 MainboardChipHandleGenerationMask = 0xFFFFFFFFu >> MainboardChipHandleIndexBitCount;

    static_assert(
        SUPERIO_MAX_CHIP_COUNT <= (1u << MainboardChipHandleIndexBitCount),
        "The chip handle does not reserve enough bits for the Super I/O inventory.");

    /// <summary>
    /// Complete set of register-access option flags understood by this driver version.
    /// </summary>
    constexpr uint16 MainboardChipRegisterAccessKnownFlags = MainboardChipRegisterAccessFlagUseBank
                                                           | MainboardChipRegisterAccessFlagUseEsioPageMutex
                                                           | MainboardChipRegisterAccessFlagUseIndexByte;

    /// <summary>
    /// Complete set of configuration-read option flags understood by this driver version.
    /// </summary>
    constexpr uint16 MainboardChipConfigurationReadKnownFlags = MainboardChipConfigurationReadFlagUseLogicalDevice;

    /// <summary>
    /// Complete set of transport-registration option flags understood by this driver version.
    /// </summary>
    constexpr uint32 MainboardChipRegistrationKnownFlags = MainboardChipFlagHasConfigPort
                                                         | MainboardChipFlagHasRuntimeIo
                                                         | MainboardChipFlagHasBankedRuntimeIo
                                                         | MainboardChipFlagRuntimeUsesEsioPageMutex
                                                         | MainboardChipFlagRuntimeUsesDirectIo;

    /// <summary>
    /// Lowest I/O base permitted for a registered Super I/O runtime window.
    /// </summary>
    constexpr uint16 MinimumRegisteredRuntimeBase = 0x0100;

    /// <summary>
    /// Number of GPIO data ports used on IT8712F, IT8716F, IT8718F and IT8726F.
    /// </summary>
    constexpr uint16 IteFivePortGpioCount = 5;

    /// <summary>
    /// Number of GPIO data ports used on IT8720F, IT8721F and IT8772E.
    /// </summary>
    constexpr uint16 IteEightPortGpioCount = 8;

    /// <summary>
    /// Restricts user-registered Super I/O configuration access to the standard primary and secondary pairs.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAllowedSuperIoConfigPort(uint16 configIndexPort)
    {
        return configIndexPort == HardwareAccessPorts::SuperIoPrimaryIndexPort
            || configIndexPort == HardwareAccessPorts::SuperIoSecondaryIndexPort;
    }

    /// <summary>
    /// Accepts only configuration-entry protocols implemented by the driver.
    /// </summary>
    /// <param name="mode">The mode used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedConfigurationMode(MainboardChipConfigurationMode mode)
    {
        return mode == MainboardChipConfigurationMode::WinbondNuvotonFintek
            || mode == MainboardChipConfigurationMode::IteLegacy
            || mode == MainboardChipConfigurationMode::Smsc;
    }

    /// <summary>
    /// Enters configuration mode.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="mode">The mode used by the operation.</param>
    void EnterConfigurationMode(uint16 configIndexPort, MainboardChipConfigurationMode mode)
    {
        // Each vendor family uses a different, explicit unlock sequence.
        switch (mode)
        {
            case MainboardChipConfigurationMode::WinbondNuvotonFintek:
            {
                WritePort8(configIndexPort, IteConfigEnter87);
                WritePort8(configIndexPort, IteConfigEnter87);
                return;
            }
            case MainboardChipConfigurationMode::IteLegacy:
            {
                EnterIteSuperIoConfigLegacy(configIndexPort);
                return;
            }
            case MainboardChipConfigurationMode::Smsc:
            {
                WritePort8(configIndexPort, SuperIoConfigEnter55);
                return;
            }
            default:
                return;
        }
    }

    /// <summary>
    /// Exits configuration mode.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="mode">The mode used by the operation.</param>
    void ExitConfigurationMode(uint16 configIndexPort, MainboardChipConfigurationMode mode)
    {
        // Pair every active mode with its matching exit protocol.
        switch (mode)
        {
            case MainboardChipConfigurationMode::IteLegacy:
            {
                ExitIteSuperIoConfig(configIndexPort);
                return;
            }
            case MainboardChipConfigurationMode::WinbondNuvotonFintek:
            case MainboardChipConfigurationMode::Smsc:
            {
                ExitStandardSuperIoConfig(configIndexPort);
                return;
            }
            default:
                return;
        }
    }

    /// <summary>
    /// Restricts dynamic registration to vendors whose configuration semantics are understood.
    /// </summary>
    /// <param name="vendor">The vendor used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsRegisterableSuperIoVendor(MainboardChipVendor vendor)
    {
        switch (vendor)
        {
            case MainboardChipVendor::National:
            case MainboardChipVendor::Smsc:
            case MainboardChipVendor::NuvotonWinbond:
            case MainboardChipVendor::Ite:
            case MainboardChipVendor::Fintek:
            case MainboardChipVendor::Via:
            case MainboardChipVendor::AsusEmbeddedController:
            case MainboardChipVendor::Aspeed:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Accepts only Super I/O transports backed by validated configuration and indexed-I/O windows.
    /// </summary>
    /// <param name="accessKind">The access kind used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsRegisterableSuperIoAccessKind(MainboardChipAccessKind accessKind)
    {
        return accessKind == MainboardChipAccessKind::SuperIoConfigOnly
            || accessKind == MainboardChipAccessKind::SuperIoIndexedIo
            || accessKind == MainboardChipAccessKind::SuperIoBankedIndexedIo;
    }

    /// <summary>
    /// Compares the complete runtime layout of two chip records.
    /// </summary>
    /// <param name="left">The first chip record.</param>
    /// <param name="right">The second chip record.</param>
    /// <returns>Whether both records describe the same runtime transport.</returns>
    bool HasSameRuntimeTransport(const MainboardChipInfo& left, const MainboardChipInfo& right)
    {
        return left.AccessKind             == right.AccessKind
            && left.BaseAddress            == right.BaseAddress
            && left.LogicalDeviceNumber    == right.LogicalDeviceNumber
            && left.RuntimeAddressRegister == right.RuntimeAddressRegister
            && left.RuntimeIndexPort       == right.RuntimeIndexPort
            && left.RuntimeDataPort        == right.RuntimeDataPort
            && left.RuntimeBankPort        == right.RuntimeBankPort
            && left.BankSelectRegister     == right.BankSelectRegister
            && (left.Flags & MainboardChipRegistrationKnownFlags) == (right.Flags & MainboardChipRegistrationKnownFlags);
    }

    /// <summary>
    /// Returns the byte count of the GPIO data ports used by supported ITE chips.
    /// </summary>
    /// <param name="chipID">The live 16-bit ITE chip ID.</param>
    /// <returns>The GPIO byte count, or zero for an unsupported chip.</returns>
    uint16 GetIteGpioPortCount(uint16 chipID)
    {
        switch (chipID)
        {
            case IteIt8712FChipID:
            case IteIt8716FChipID:
            case IteIt8718FChipID:
            case IteIt8726FChipID:
                return IteFivePortGpioCount;
            case IteIt8720FChipID:
            case IteIt8721FChipID:
            case IteIt8772EChipID:
                return IteEightPortGpioCount;
            default:
                return 0;
        }
    }

    /// <summary>
    /// Returns the direct-port extent for the chip's detected logical device.
    /// </summary>
    /// <param name="chip">The detected chip and logical device.</param>
    /// <returns>The hardware-specific port count, or zero for unsupported layouts.</returns>
    uint16 GetDirectRuntimePortCount(const MainboardChipInfo& chip)
    {
        switch (chip.Vendor)
        {
            case MainboardChipVendor::Ite:
                return chip.LogicalDeviceNumber == IteGpioLogicalDevice
                     ? GetIteGpioPortCount(static_cast<uint16>(chip.RawChipID >> 16))
                     : 0;
            case MainboardChipVendor::National:
                return NationalPc873xxRuntimePortCount;
            case MainboardChipVendor::Smsc:
                return chip.LogicalDeviceNumber == SmscLogicalDeviceFanMonitor ? SmscFanMonitorRuntimePortCount : 0;
            default:
                return 0;
        }
    }

    /// <summary>
    /// Configures the SMSC runtime ports for the detected logical device.
    /// </summary>
    /// <param name="chip">The detected SMSC chip and logical device.</param>
    /// <param name="base">The live base address of that device.</param>
    void SetSmscRuntimePorts(MainboardChipInfo& chip, uint16 base)
    {
        if (chip.LogicalDeviceNumber == SmscLogicalDeviceFanMonitor)
        {
            SetRuntimePortsDirect(chip, base, SmscFanMonitorRuntimePortCount);
        }
        else
        {
            const auto indexOffset = chip.LogicalDeviceNumber == SmscLogicalDeviceB397HardwareMonitor
                                   ? uint16{0}
                                   : SuperIoRuntimeDataPortOffset;

            SetRuntimePortsIndexed(chip, base, indexOffset);
        }
    }

    /// <summary>
    /// Detects an already published chip by identity and its effective configuration or runtime transport.
    /// </summary>
    /// <param name="existing">The existing used by the operation.</param>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsDuplicateChip(const MainboardChipInfo& existing, const MainboardChipInfo& chip)
    {
        if (existing.Vendor != chip.Vendor || existing.RawChipID != chip.RawChipID)
        {
            return false;
        }

        const auto sameLogicalDevice = existing.ConfigIndexPort == chip.ConfigIndexPort
                                    && existing.LogicalDeviceNumber == chip.LogicalDeviceNumber;

        const auto sameRuntimeBase = !IsInvalidRuntimeBase(chip.BaseAddress)
                                  && existing.BaseAddress == chip.BaseAddress;

        return sameLogicalDevice || sameRuntimeBase || IsInvalidRuntimeBase(chip.BaseAddress);
    }

    /// <summary>
    /// Selects the Dell BIOS EC port encoded by the chip's registered access kind.
    /// </summary>
    /// <param name="registerIndex">The register index used by the operation.</param>
    /// <returns>The value produced by get Dell BIOS embedded controller port.</returns>
    uint16 GetDellBiosEmbeddedControllerPort(uint8 registerIndex)
    {
        return static_cast<uint16>(HardwareAccessPorts::DellBiosMailboxIndexPort + registerIndex);
    }

    /// <summary>
    /// Reads one allowlisted Dell BIOS EC byte through the validated SMI interface.
    /// </summary>
    /// <param name="registerIndex">The register index used by the operation.</param>
    /// <returns>The value produced by read Dell BIOS embedded controller register.</returns>
    uint8 ReadDellBiosEmbeddedControllerRegister(uint8 registerIndex)
    {
        return ReadPort8(GetDellBiosEmbeddedControllerPort(registerIndex));
    }

    /// <summary>
    /// Writes one allowlisted Dell BIOS EC byte through the validated SMI interface.
    /// </summary>
    /// <param name="registerIndex">The register index used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    void WriteDellBiosEmbeddedControllerRegister(uint8 registerIndex, uint8 value)
    {
        WritePort8(GetDellBiosEmbeddedControllerPort(registerIndex), value);
    }

    /// <summary>
    /// Waits for for Dell BIOS embedded controller ready.
    /// </summary>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool WaitForDellBiosEmbeddedControllerReady()
    {
        for (uint32 i = 0; i < DellBiosEmbeddedControllerWaitRetries; ++i)
        {
            if (ReadDellBiosEmbeddedControllerRegister(DellBiosEmbeddedControllerStatusRegister) == 0)
            {
                return true;
            }
        }

        return false;
    }

    /// <summary>
    /// Queries whether a Dell BIOS EC fan index is implemented.
    /// </summary>
    /// <param name="fanIndex">The fan index used by the operation.</param>
    /// <returns>The value produced by read Dell BIOS embedded controller fan availability.</returns>
    uint8 ReadDellBiosEmbeddedControllerFanAvailability(uint8 fanIndex)
    {
        if (!WaitForDellBiosEmbeddedControllerReady())
        {
            return DellBiosEmbeddedControllerUnavailable;
        }

        WriteDellBiosEmbeddedControllerRegister(DellBiosEmbeddedControllerArgument0Register, DellBiosEmbeddedControllerCommandFanAvailable);
        WriteDellBiosEmbeddedControllerRegister(DellBiosEmbeddedControllerArgument1Register, fanIndex);
        WriteDellBiosEmbeddedControllerRegister(DellBiosEmbeddedControllerCommandRegister  , DellBiosEmbeddedControllerCommandExecute);

        if (!WaitForDellBiosEmbeddedControllerReady())
        {
            return DellBiosEmbeddedControllerUnavailable;
        }

        return ReadDellBiosEmbeddedControllerRegister(DellBiosEmbeddedControllerArgument0Register);
    }

    /// <summary>
    /// Finds the first Dell BIOS EC fan index accepted by firmware.
    /// </summary>
    /// <param name="fanIndex">The fan index used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ProbeDellBiosEmbeddedControllerFan(uint8 fanIndex)
    {
        const auto availability = ReadDellBiosEmbeddedControllerFanAvailability(fanIndex);

        return availability != 0
            && availability != DellBiosEmbeddedControllerUnavailable;
    }

    /// <summary>
    /// Identifies Super I/O register transports with a configured runtime window.
    /// </summary>
    /// <param name="chip">The detected chip record.</param>
    /// <returns>Whether the chip uses a Super I/O runtime transport.</returns>
    bool UsesSuperIoRuntimeTransport(const MainboardChipInfo& chip)
    {
        return chip.AccessKind == MainboardChipAccessKind::SuperIoIndexedIo
            || chip.AccessKind == MainboardChipAccessKind::SuperIoBankedIndexedIo;
    }

    /// <summary>
    /// Validates register-access flags and direct Super I/O offsets for the selected transport.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool AreRegisterAccessFlagsAllowed(const MainboardChipRegisterAccessPacket& packet, const MainboardChipInfo& chip)
    {
        const auto useBank          = (packet.Flags & MainboardChipRegisterAccessFlagUseBank         ) != 0;
        const auto useEsioPageMutex = (packet.Flags & MainboardChipRegisterAccessFlagUseEsioPageMutex) != 0;
        const auto useIndexByte     = (packet.Flags & MainboardChipRegisterAccessFlagUseIndexByte    ) != 0;

        if (packet.Space == MainboardChipRegisterSpace::Configuration)
        {
            return packet.Flags == MainboardChipRegisterAccessFlagNone
                && packet.Bank == 0;
        }

        if (UsesSuperIoRuntimeTransport(chip)
         && (chip.Flags & MainboardChipFlagRuntimeUsesDirectIo) != 0
         && packet.RegisterIndex >= GetDirectRuntimePortCount(chip))
        {
            return false;
        }

        if (useIndexByte)
        {
            return packet.Operation     == MainboardChipRegisterOperation::Read
                && chip.AccessKind      == MainboardChipAccessKind::AcpiEc
                && packet.RegisterIndex == AcpiEcCommandRead
                && !useEsioPageMutex;
        }

        if (useEsioPageMutex
         && (chip.Flags & MainboardChipFlagRuntimeUsesEsioPageMutex) == 0)
        {
            return false;
        }

        return !useBank
            || (chip.Flags & MainboardChipFlagHasBankedRuntimeIo) != 0;
    }

    /// <summary>
    /// Allows writes to detected indexed transports and allowlisted ITE GPIO data ports.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsRuntimeWriteAllowed(const MainboardChipInfo& chip)
    {
        return UsesSuperIoRuntimeTransport(chip)
            && (chip.Vendor != MainboardChipVendor::Smsc || chip.LogicalDeviceNumber != SmscLogicalDeviceB397HardwareMonitor)
            && ((chip.Flags & MainboardChipFlagRuntimeUsesDirectIo) == 0
             || (chip.Vendor == MainboardChipVendor::Ite && GetDirectRuntimePortCount(chip) != 0));
    }

    /// <summary>
    /// Accepts only the standard primary or secondary ACPI embedded-controller command/data pair.
    /// </summary>
    /// <param name="commandStatusPort">The command status port used by the operation.</param>
    /// <param name="dataPort">The data port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedAcpiEmbeddedControllerPortPair(uint16 commandStatusPort, uint16 dataPort)
    {
        return (commandStatusPort == HardwareAccessPorts::AcpiEcPrimaryCommandStatusPort
             && dataPort == HardwareAccessPorts::AcpiEcPrimaryDataPort)
            || (commandStatusPort == HardwareAccessPorts::AcpiEcSecondaryCommandStatusPort
             && dataPort == HardwareAccessPorts::AcpiEcSecondaryDataPort);
    }

    /// <summary>
    /// Advances the inventory generation while reserving zero as an invalid generation.
    /// </summary>
    void AdvanceChipGeneration()
    {
        g_ChipGeneration = (g_ChipGeneration + 1) & MainboardChipHandleGenerationMask;

        if (g_ChipGeneration == 0)
        {
            g_ChipGeneration = 1;
        }
    }

    /// <summary>
    /// Creates the opaque handle published for a chip slot in the current inventory generation.
    /// </summary>
    uint32 CreateChipHandle(uint32 index)
    {
        return (g_ChipGeneration << MainboardChipHandleIndexBitCount) | index;
    }

    /// <summary>
    /// Resolves an opaque handle only when both its generation and slot still identify the published chip.
    /// </summary>
    bool TryResolveChipHandle(uint32 handle, uint32& index)
    {
        const auto generation = handle >> MainboardChipHandleIndexBitCount;
        const auto candidate  = handle & MainboardChipHandleIndexMask;

        if (generation == 0
         || generation != g_ChipGeneration
         || candidate >= g_ChipCount
         || g_Chips[candidate].ChipHandle != handle)
        {
            return false;
        }

        index = candidate;

        return true;
    }
}

/// <inheritdoc/>
SuperIOManager* g_SuperIOManager = nullptr;

/// <inheritdoc/>
SuperIOManager::SuperIOManager()
    : _ECFanProfile(LoadEcFanProfile())
{
}

/// <inheritdoc/>
uint32 SuperIOManager::DetectChips()
{
    // Discovery rewrites shared index/data ports, so hold the Super I/O lock for the complete multi-port probe.
    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return 0;
    }

    // Advance first so every handle from the previous snapshot becomes unusable before rebuilding the inventory.
    AdvanceChipGeneration();

    // Rebuild from an empty fixed-capacity snapshot; stale detections must not survive a rescan.
    RtlZeroMemory(g_Chips, sizeof(g_Chips));

    g_ChipCount = 0;

    for (uint32 i = 0; i < constArraySize(SuperIoConfigPorts); ++i)
    {
        // Probe only standardized configuration ports rather than touching arbitrary motherboard I/O ranges.
        ProbeConfigPort(SuperIoConfigPorts[i]);
    }

    HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

    if (embeddedControllerGuard.IsAcquired())
    {
        // Firmware and ACPI EC transports share command/data ports and therefore use their own outer lock.
        TryDellBiosEmbeddedController();
        TryAcpiEmbeddedController();
    }

    return g_ChipCount;
}

/// <inheritdoc/>
NTSTATUS SuperIOManager::GetChipInfosSnapshot(void* buffer, uint32 outputLength, uint64& information) const
{
    // Lock the inventory while calculating and copying the fixed ABI array so count and entries stay consistent.
    information = 0;

    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    const uint32 requiredSize = g_ChipCount * sizeof(MainboardChipInfo);

    if (outputLength == 0)
    {
        // Support the standard DeviceIoControl size-probe pattern without requiring a dummy output pointer.
        if (buffer != nullptr)
        {
            return STATUS_INVALID_PARAMETER;
        }

        information = requiredSize;

        return requiredSize == 0
             ? STATUS_SUCCESS
             : STATUS_BUFFER_OVERFLOW;
    }

    if (requiredSize == 0)
    {
        return STATUS_SUCCESS;
    }

    if (outputLength < requiredSize)
    {
        information = requiredSize;

        return STATUS_BUFFER_TOO_SMALL;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // The complete required size was validated above, so expose only whole MainboardChipInfo records.
    RtlCopyMemory(buffer, g_Chips, requiredSize);

    information = requiredSize;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SuperIOManager::ReadConfiguration(MainboardChipConfigurationReadPacket& packet)
{
    // Validate the packet layout, configuration protocol and option flags.
    if (packet.Size < sizeof(MainboardChipConfigurationReadPacket)
     || packet.Version != MAINBOARD_CHIP_CONFIGURATION_VERSION
     || !IsAllowedSuperIoConfigPort(packet.ConfigIndexPort)
     || !IsSupportedConfigurationMode(packet.Mode)
     || (packet.Flags & ~MainboardChipConfigurationReadKnownFlags) != 0
     || packet.Reserved0 != 0
     || packet.Reserved1 != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    const auto configuredSecondaryIte = ReadConfiguredSecondaryIteChipID(packet.ConfigIndexPort) != 0;

    if (configuredSecondaryIte && packet.Mode != MainboardChipConfigurationMode::IteLegacy)
    {
        return STATUS_NOT_SUPPORTED;
    }

    if (!configuredSecondaryIte)
    {
        EnterConfigurationMode(packet.ConfigIndexPort, packet.Mode);
    }

    const auto useLogicalDevice = (packet.Flags & MainboardChipConfigurationReadFlagUseLogicalDevice) != 0;

    uint8 oldLogicalDevice = 0;

    if (useLogicalDevice)
    {
        // Save the current LDN and select the requested logical device.
        oldLogicalDevice = ReadConfigByte(packet.ConfigIndexPort, SuperIoRegisterLogicalDeviceSelect);

        WriteConfigByte(packet.ConfigIndexPort, SuperIoRegisterLogicalDeviceSelect, packet.LogicalDeviceNumber);
    }

    packet.Value = ReadConfigByte(packet.ConfigIndexPort, packet.RegisterIndex);

    if (useLogicalDevice)
    {
        WriteConfigByte(packet.ConfigIndexPort, SuperIoRegisterLogicalDeviceSelect, oldLogicalDevice);
    }

    if (!configuredSecondaryIte)
    {
        ExitConfigurationMode(packet.ConfigIndexPort, packet.Mode);
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SuperIOManager::ControlConfiguration(MainboardChipConfigurationControlPacket& packet)
{
    const auto enableMonitor = packet.Operation == MainboardChipConfigurationControlOperation::EnableNct6701DHardwareMonitor;

    // Accept only the two fixed control operations. Activation requires the exact NCT6701D identity.
    if (packet.Size < sizeof(MainboardChipConfigurationControlPacket)
     || packet.Version != MAINBOARD_CHIP_CONFIGURATION_VERSION
     || !IsAllowedSuperIoConfigPort(packet.ConfigIndexPort)
     || packet.Mode != MainboardChipConfigurationMode::WinbondNuvotonFintek
     || (!enableMonitor && packet.Operation != MainboardChipConfigurationControlOperation::DisableNuvotonHardwareMonitorIoSpaceLock)
     || (enableMonitor && packet.ExpectedChipID != NuvotonNct6701DChipID)
     || packet.ExpectedChipID == 0
     || packet.ExpectedChipID == 0xFFFF
     || packet.Reserved != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    if (ReadConfiguredSecondaryIteChipID(packet.ConfigIndexPort) != 0)
    {
        return STATUS_NOT_SUPPORTED;
    }

    EnterConfigurationMode(packet.ConfigIndexPort, packet.Mode);

    const auto chipHigh = ReadConfigByte(packet.ConfigIndexPort, NuvotonConfigRegisterDeviceIDHigh);
    const auto chipLow  = ReadConfigByte(packet.ConfigIndexPort, NuvotonConfigRegisterDeviceIDLow);
    const auto chipID   = static_cast<uint16>((static_cast<uint16>(chipHigh) << 8) | chipLow);

    // Require a live Nuvoton identity matching the requested chip ID.
    const auto validChip = chipID == packet.ExpectedChipID
                        && GetNuvotonCompatibleChipVendor(chipID, chipHigh) == MainboardChipVendor::NuvotonWinbond;

    bool success = false;

    if (validChip)
    {
        success = enableMonitor
            ? TryEnableNct6701DHardwareMonitor(packet.ConfigIndexPort)
            : EnsureNuvotonHardwareMonitorIoSpaceUnlocked(packet.ConfigIndexPort, chipID);
    }

    ExitConfigurationMode(packet.ConfigIndexPort, packet.Mode);

    return success
         ? STATUS_SUCCESS
         : STATUS_ACCESS_DENIED;
}

/// <inheritdoc/>
NTSTATUS SuperIOManager::RegisterTransport(MainboardChipTransportRegistrationPacket& packet)
{
    // Accept the ABI request only when it can be matched to a live, kernel-derived transport.
    if (packet.Size < sizeof(MainboardChipTransportRegistrationPacket)
     || packet.Version != MAINBOARD_CHIP_TRANSPORT_VERSION
     || packet.Reserved != 0
     || packet.Chip.Size < sizeof(MainboardChipInfo)
     || packet.Chip.Version != MAINBOARD_CHIP_INFO_VERSION
     || packet.Chip.ChipHandle != 0
     || (packet.Chip.Flags & ~MainboardChipRegistrationKnownFlags) != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    MainboardChipInfo chip;

    if (!TryBuildRegisteredTransport(packet.Chip, chip))
    {
        return STATUS_ACCESS_DENIED;
    }

    uint32 index = 0;

    // Reuse a handle only when the live layout still agrees with its published transport.
    if (TryFindMatchingChip(chip, index))
    {
        const auto& existing = g_Chips[index];

        // A second configuration port may report the same chip and exact runtime window.
        const auto usesRuntimeWindow = packet.Chip.AccessKind != MainboardChipAccessKind::SuperIoConfigOnly;

        if (!HasSameRuntimeTransport(existing, chip)
         || (!usesRuntimeWindow && existing.ConfigIndexPort != chip.ConfigIndexPort))
        {
            return STATUS_DEVICE_NOT_READY;
        }
    }
    else if (!AddChip(chip, &index))
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    packet.ChipIndex = g_Chips[index].ChipHandle;
    packet.Chip      = g_Chips[index];

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SuperIOManager::AccessRegister(MainboardChipRegisterAccessPacket& packet)
{
    // Validate the generic packet before resolving its generation-bound chip handle to a concrete transport.
    if (packet.Size < sizeof(MainboardChipRegisterAccessPacket)
     || packet.Version != MAINBOARD_CHIP_REGISTER_ACCESS_VERSION)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (packet.Operation != MainboardChipRegisterOperation::Read
     && packet.Operation != MainboardChipRegisterOperation::Write)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (packet.Space != MainboardChipRegisterSpace::Runtime
     && packet.Space != MainboardChipRegisterSpace::Configuration)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if ((packet.Flags & ~MainboardChipRegisterAccessKnownFlags) != 0
     || packet.Reserved != 0
     || (packet.Operation == MainboardChipRegisterOperation::Write && packet.Value > 0xFF))
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Configuration writes could move I/O windows or disable devices; only fixed kernel discovery code may do them.
    if (packet.Space == MainboardChipRegisterSpace::Configuration
     && packet.Operation == MainboardChipRegisterOperation::Write)
    {
        return STATUS_ACCESS_DENIED;
    }

    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    uint32 chipIndex = 0;

    if (!TryResolveChipHandle(packet.ChipIndex, chipIndex))
    {
        return STATUS_NOT_FOUND;
    }

    const auto& chip = g_Chips[chipIndex];

    if (packet.Operation == MainboardChipRegisterOperation::Write
     && !IsRuntimeWriteAllowed(chip))
    {
        return STATUS_ACCESS_DENIED;
    }

    if (!AreRegisterAccessFlagsAllowed(packet, chip))
    {
        return STATUS_INVALID_PARAMETER;
    }

    // EC-backed transports need both inventory serialization and command/data serialization in this fixed order.
    const auto usesEmbeddedController = chip.AccessKind == MainboardChipAccessKind::AcpiEc
                                     || chip.AccessKind == MainboardChipAccessKind::BiosInterface;

    HardwareAccessSynchronization::Guard embeddedControllerGuard(
        usesEmbeddedController
      ? HardwareAccessSynchronization::Resource::EmbeddedController
      : HardwareAccessSynchronization::Resource::None);

    if (!embeddedControllerGuard.IsAcquired())
    {
        return embeddedControllerGuard.Status();
    }

    if (packet.Operation == MainboardChipRegisterOperation::Read)
    {
        // Transport helpers own selector, bank, and restoration details; this layer only marshals the scalar value.
        uint8 value = 0;

        if (!ReadRegister(chipIndex, packet.Space, packet.Bank, packet.RegisterIndex, packet.Flags, value))
        {
            return STATUS_UNSUCCESSFUL;
        }

        packet.Value = value;
    }
    else
    {
        if (!WriteRegister(chipIndex, packet.Space, packet.Bank, packet.RegisterIndex, packet.Flags, static_cast<uint8>(packet.Value & 0xFF)))
        {
            return STATUS_UNSUCCESSFUL;
        }
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SuperIOManager::AccessEmbeddedControllerCommand(EmbeddedControllerCommandPacket& packet)
{
    // Check the packet header, operation and write index.
    if (packet.Size < sizeof(EmbeddedControllerCommandPacket)
     || packet.Version != EMBEDDED_CONTROLLER_ACCESS_VERSION
     || packet.Reserved != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (packet.Operation != EmbeddedControllerCommandOperation::Read
     && packet.Operation != EmbeddedControllerCommandOperation::Write)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (packet.Operation == EmbeddedControllerCommandOperation::Write
     && packet.Index != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    const auto write = packet.Operation == EmbeddedControllerCommandOperation::Write;

    if (!write && packet.Command != AcpiEcCommandRead)
    {
        return STATUS_NOT_SUPPORTED;
    }

    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    uint32 chipIndex = 0;

    if (!TryResolveChipHandle(packet.ChipIndex, chipIndex))
    {
        return STATUS_NOT_FOUND;
    }

    const auto& chip = g_Chips[chipIndex];

    if (chip.Vendor != MainboardChipVendor::AcpiEmbeddedController
     || chip.AccessKind != MainboardChipAccessKind::AcpiEc
     || (chip.Flags & MainboardChipFlagHasRuntimeIo) == 0
     || !IsSupportedAcpiEmbeddedControllerPortPair(chip.RuntimeIndexPort, chip.RuntimeDataPort))
    {
        return STATUS_NOT_SUPPORTED;
    }

    HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

    if (!embeddedControllerGuard.IsAcquired())
    {
        return embeddedControllerGuard.Status();
    }

    // Dispatch the fan command or register read under the EC lock.
    if (write)
    {
        return WriteAcpiEmbeddedControllerFanCommand(
            chip.RuntimeIndexPort, chip.RuntimeDataPort, _ECFanProfile, packet.Command, packet.Value);
    }

    return ReadAcpiEmbeddedControllerRegister(chip.RuntimeIndexPort, chip.RuntimeDataPort, packet.Index, packet.Value)
         ? STATUS_SUCCESS
         : STATUS_IO_DEVICE_ERROR;
}

/// <inheritdoc/>
bool SuperIOManager::ReadRegister(uint32 chipIndex, MainboardChipRegisterSpace space, uint8 bank, uint8 registerIndex, uint16 flags, uint8& value)
{
    // Runtime and configuration spaces have different entry/restoration rules and are deliberately separated here.
    if (chipIndex >= g_ChipCount)
    {
        return false;
    }

    const auto& chip = g_Chips[chipIndex];

    if (space == MainboardChipRegisterSpace::Runtime)
    {
        if ((chip.Flags & MainboardChipFlagHasRuntimeIo) == 0)
        {
            return false;
        }

        return ReadRuntimeRegisterWithOptionalBank(chip, bank, registerIndex, flags, value);
    }

    if ((chip.Flags & MainboardChipFlagHasConfigPort) == 0 || chip.ConfigIndexPort == 0)
    {
        return false;
    }

    bool exitRequired;
    if (!EnterChipConfigMode(chip, exitRequired))
    {
        return false;
    }

    value = ReadConfigByte(chip.ConfigIndexPort, registerIndex);

    if (exitRequired)
    {
        ExitChipConfigMode(chip);
    }

    return true;
}

/// <inheritdoc/>
bool SuperIOManager::WriteRegister(uint32 chipIndex, MainboardChipRegisterSpace space, uint8 bank, uint8 registerIndex, uint16 flags, uint8 value)
{
    // Configuration space remains read-only; writes are routed only to a detected runtime transport.
    if (chipIndex >= g_ChipCount
     || space != MainboardChipRegisterSpace::Runtime)
    {
        return false;
    }

    const auto& chip = g_Chips[chipIndex];

    if ((chip.Flags & MainboardChipFlagHasRuntimeIo) == 0)
    {
        return false;
    }

    return WriteRuntimeRegisterWithOptionalBank(chip, bank, registerIndex, value, flags);
}

/// <inheritdoc/>
bool SuperIOManager::TryBuildRegisteredTransport(const MainboardChipInfo& requestedChip, MainboardChipInfo& chip)
{
    if (!IsRegisterableSuperIoVendor(requestedChip.Vendor)
     || !IsRegisterableSuperIoAccessKind(requestedChip.AccessKind)
     || !IsAllowedSuperIoConfigPort(requestedChip.ConfigIndexPort)
     || requestedChip.ConfigDataPort != static_cast<uint16>(requestedChip.ConfigIndexPort + 1)
     || requestedChip.RawChipID == 0
     || requestedChip.RawChipID == 0xFFFFFFFF
     || (requestedChip.Flags & MainboardChipFlagHasConfigPort) == 0)
    {
        return false;
    }

    RegistrationProbe registration { requestedChip, chip };

    return ProbeConfigPort(requestedChip.ConfigIndexPort, &registration);
}

/// <inheritdoc/>
bool SuperIOManager::RecordProbedChip(const MainboardChipInfo& chip, RegistrationProbe* registration)
{
    if (registration == nullptr)
    {
        return AddChip(chip);
    }

    const auto& requested = registration->Requested;

    // Existing clients can send just the 16-bit ID. The published record always uses live revision bytes.
    if (chip.Vendor != requested.Vendor || (chip.RawChipID >> 16) != (requested.RawChipID >> 16)
     || chip.ConfigIndexPort != requested.ConfigIndexPort)
    {
        return false;
    }

    // A configuration-only request selects the verified identity without specifying a runtime layout.
    if (requested.AccessKind != MainboardChipAccessKind::SuperIoConfigOnly
     && ((chip.Flags & MainboardChipFlagHasRuntimeIo) == 0 || chip.BaseAddress < MinimumRegisteredRuntimeBase
      || !HasSameRuntimeTransport(chip, requested)))
    {
        return false;
    }

    registration->Detected = chip;
    return true;
}

/// <inheritdoc/>
bool SuperIOManager::TryFindMatchingChip(const MainboardChipInfo& chip, uint32& index) const
{
    // Locate the existing slot by the same identity rules used when inserting a chip.
    for (uint32 i = 0; i < g_ChipCount; ++i)
    {
        if (IsDuplicateChip(g_Chips[i], chip))
        {
            index = i;

            return true;
        }
    }

    return false;
}

/// <inheritdoc/>
bool SuperIOManager::ProbeConfigPort(uint16 configIndexPort, RegistrationProbe* registration)
{
    const auto configuredIteChipID = ReadSecondaryIteChipID(configIndexPort);

    if (IsOpenSecondaryIteMonitor(configuredIteChipID))
    {
        // Read and record the ITE chip through its open configuration mode.
        MainboardChipInfo chip;

        return ReadIteChipInfo(configIndexPort, registration, chip, configuredIteChipID)
            && RecordProbedChip(chip, registration);
    }

    if (IsIte8883Bridge(configIndexPort, configuredIteChipID))
    {
        // Change bridge state only during discovery.
        return registration == nullptr && TryRecoverIte8883Monitor(configIndexPort, configuredIteChipID);
    }

    bool found = false;

    // Run every self-verifying vendor protocol because more than one logical controller can share a legacy pair.
    found = TryNationalSuperIO(configIndexPort, registration) || found;
    found = TrySmscSuperIO    (configIndexPort, registration) || found;
    found = TrySmscSchSuperIO (configIndexPort, registration) || found;

    const auto fintekFound = TryFintekSuperIO(configIndexPort, registration);

    found = fintekFound || found;

    if (!fintekFound)
    {
        found = TryNuvotonSuperIO(configIndexPort, registration) || found;
    }

    bool bridgeDetected = false;
    found = TryIteSuperIO(configIndexPort, registration, bridgeDetected) || found;

    if (!bridgeDetected)
    {
        found = TryAspeedSuperIO(configIndexPort, registration) || found;
    }

    return found;
}

/// <inheritdoc/>
bool SuperIOManager::TryDellBiosEmbeddedController()
{
    // A successful fan query is the least invasive way to prove that Dell's SMI mailbox is implemented.
    for (uint8 fanIndex = 0; fanIndex < DellBiosEmbeddedControllerProbeFanCount; ++fanIndex)
    {
        if (!ProbeDellBiosEmbeddedControllerFan(fanIndex))
        {
            continue;
        }

        MainboardChipInfo chip;

        InitializeChipInfo(chip, MainboardChipVendor::DellBiosEmbeddedController, MainboardChipAccessKind::BiosInterface, 0);

        chip.RawChipID              = 0x44454345;
        chip.RawRevision            = 0;
        chip.BaseAddress            = HardwareAccessPorts::DellBiosMailboxIndexPort;
        chip.RuntimeIndexPort       = HardwareAccessPorts::DellBiosMailboxIndexPort;
        chip.RuntimeDataPort        = HardwareAccessPorts::DellBiosMailboxIndexPort;
        chip.RuntimeAddressRegister = 0;
        chip.Flags                  = MainboardChipFlagHasRuntimeIo | MainboardChipFlagRuntimeUsesDirectIo;

        return AddChip(chip);
    }

    return false;
}

/// <inheritdoc/>
bool SuperIOManager::TryAcpiEmbeddedController()
{
    bool found = false;

    found = TryAcpiEmbeddedControllerPortSet(
        HardwareAccessPorts::AcpiEcPrimaryCommandStatusPort,
        HardwareAccessPorts::AcpiEcPrimaryDataPort,
        0) || found;

    found = TryAcpiEmbeddedControllerPortSet(
        HardwareAccessPorts::AcpiEcSecondaryCommandStatusPort,
        HardwareAccessPorts::AcpiEcSecondaryDataPort,
        1) || found;

    return found;
}

/// <inheritdoc/>
bool SuperIOManager::TryAcpiEmbeddedControllerPortSet(uint16 commandStatusPort, uint16 dataPort, uint32 revision)
{
    uint8 probeValue = 0;

    // Read a harmless register before publishing the port pair as an available EC transport.
    if (!ReadAcpiEmbeddedControllerRegister(commandStatusPort, dataPort, 0, probeValue))
    {
        return false;
    }

    MainboardChipInfo chip;

    InitializeChipInfo(chip, MainboardChipVendor::AcpiEmbeddedController, MainboardChipAccessKind::AcpiEc, 0);

    chip.RawChipID              = AcpiEcRawChipID;
    chip.RawRevision            = revision;
    chip.BaseAddress            = commandStatusPort;
    chip.RuntimeIndexPort       = commandStatusPort;
    chip.RuntimeDataPort        = dataPort;
    chip.RuntimeAddressRegister = 0;
    chip.BankSelectRegister     = AcpiEcBankSelectRegister;
    chip.Flags                  = MainboardChipFlagHasRuntimeIo | MainboardChipFlagHasBankedRuntimeIo;

    return AddChip(chip);
}

/// <inheritdoc/>
bool SuperIOManager::TryNationalSuperIO(uint16 configIndexPort, RegistrationProbe* registration)
{
    // Keep configuration-mode entry, chip selection, and exit within one serialized operation.
    const auto chipHigh = ReadConfigByte(configIndexPort, NationalRegisterDeviceID);

    if (!IsKnownNationalDevice(chipHigh))
    {
        return false;
    }

    uint8       currentLdn       = 0;
    const uint8 revisionRegister = chipHigh == NationalDeviceIteIt8500 ? NationalRegisterPc87307Revision : NationalRegisterRevision;
    const auto  chipLow          = ReadConfigByte(configIndexPort, revisionRegister);

    MainboardChipInfo chip;

    InitializeChipInfo(chip, MainboardChipVendor::National, MainboardChipAccessKind::SuperIoIndexedIo, configIndexPort);

    chip.RawChipID                  = (static_cast<uint32>(chipHigh) << 24) | (static_cast<uint32>(chipLow) << 16);
    chip.RawRevision                = chipLow;
    chip.LogicalDeviceNumber        = SuperIoRegisterLogicalDeviceSelect;
    chip.RuntimeAddressRegister     = SuperIoRegisterRuntimeBaseHigh;
    chip.CurrentLogicalDeviceNumber = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

    const auto base = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber, SuperIoRegisterRuntimeBaseHigh, &currentLdn);

    chip.CurrentLogicalDeviceNumber = currentLdn;

    SetRuntimePortsIndexed(chip, base, 0);

    auto found = RecordProbedChip(chip, registration);

    if (!IsNationalPc87360FamilyDevice(chipHigh))
    {
        return found;
    }

    const uint8 logicalDevices[] =
    {
        NationalPc873xxLogicalDeviceFan,
        NationalPc873xxLogicalDeviceVoltage,
        NationalPc873xxLogicalDeviceTemperature,
    };

    const uint32 logicalDeviceCount = chipHigh == NationalDevicePc87365 || chipHigh == NationalDevicePc87366
                                  ? 3u
                                  : 1u;

    // Inspect every logical device descriptor and retain the validated runtime register window.
    for (uint32 i = 0; i < logicalDeviceCount; ++i)
    {
        const uint8 logicalDeviceNumber = logicalDevices[i];
        const auto  activate            = ReadLogicalDeviceConfigByte(configIndexPort, logicalDeviceNumber, SuperIoRegisterLogicalDeviceActivate);

        if ((activate & SuperIoLogicalDeviceActivateEnabled) == 0)
        {
            continue;
        }

        MainboardChipInfo monitorChip   = chip;
        monitorChip.LogicalDeviceNumber = logicalDeviceNumber;

        const auto monitorBase = ReadLogicalDeviceRuntimeBase(
            configIndexPort,
            logicalDeviceNumber,
            SuperIoRegisterRuntimeBaseHigh,
            &currentLdn);

        monitorChip.CurrentLogicalDeviceNumber = currentLdn;

        SetRuntimePortsDirect(monitorChip, monitorBase, NationalPc873xxRuntimePortCount);

        if ((monitorChip.Flags & MainboardChipFlagHasRuntimeIo) != 0
         && (logicalDeviceNumber == NationalPc873xxLogicalDeviceVoltage
          || logicalDeviceNumber == NationalPc873xxLogicalDeviceTemperature))
        {
            monitorChip.Flags |= MainboardChipFlagHasBankedRuntimeIo;
            monitorChip.RuntimeBankPort    = static_cast<uint16>(monitorBase + NationalPc873xxBankRegister);
            monitorChip.BankSelectRegister = NationalPc873xxBankRegister;
        }

        found = RecordProbedChip(monitorChip, registration) || found;
    }

    return found;
}

/// <inheritdoc/>
bool SuperIOManager::TrySmscSuperIO(uint16 configIndexPort, RegistrationProbe* registration)
{
    // Probe the legacy SMSC port-detection protocol first, then retry the standard logical-device layout.
    bool found = false;

    const auto configDataPort = static_cast<uint16>(configIndexPort + 1);

    WritePort8(configIndexPort, SuperIoConfigEnter55);
    WritePort8(configIndexPort, SmscLegacyRegisterPortDetect);

    const auto detectedConfigPort = ReadPort8(configDataPort);

    WritePort8(configIndexPort, SmscLegacyRegisterChipHigh);
    const auto legacyChipHigh = ReadPort8(configDataPort);

    if (detectedConfigPort == static_cast<uint8>(configIndexPort) && !IsInvalidByte(legacyChipHigh))
    {
        // A matching echoed port distinguishes a real legacy SMSC configuration window from unrelated I/O.
        WritePort8(configIndexPort, SmscLegacyRegisterChipLow);
        const auto legacyChipLow = ReadPort8(configDataPort);

        const auto oldLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

        MainboardChipInfo chip;

        InitializeChipInfo(chip, MainboardChipVendor::Smsc, MainboardChipAccessKind::SuperIoIndexedIo, configIndexPort);

        chip.RawChipID                  = (static_cast<uint32>(legacyChipHigh) << 24) | (static_cast<uint32>(legacyChipLow) << 16);
        chip.RawRevision                = legacyChipLow;
        chip.LogicalDeviceNumber        = GetSmscRuntimeLogicalDevice(legacyChipHigh);
        chip.RuntimeAddressRegister     = SuperIoRegisterRuntimeBaseHigh;
        chip.CurrentLogicalDeviceNumber = oldLdn;

        uint8      currentLdn = 0;
        const auto base       = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber, SuperIoRegisterRuntimeBaseHigh, &currentLdn);

        chip.CurrentLogicalDeviceNumber = currentLdn;

        SetSmscRuntimePorts(chip, base);

        found = RecordProbedChip(chip, registration) || found;
    }

    // Close the legacy session before entering the standard 0x55 configuration session.
    ExitStandardSuperIoConfig(configIndexPort);

    WritePort8(configIndexPort, SuperIoConfigEnter55);

    const auto chipHigh = ReadConfigByte(configIndexPort, SmscRegisterDeviceIDHigh);
    const auto chipLow  = ReadConfigByte(configIndexPort, SmscRegisterDeviceIDLow);

    if (!IsInvalidByte(chipHigh) && IsKnownSmscStandardDevice(chipHigh) && !IsSmscSchMailboxDevice(chipHigh))
    {
        const auto oldLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

        MainboardChipInfo chip;

        InitializeChipInfo(chip, MainboardChipVendor::Smsc, MainboardChipAccessKind::SuperIoIndexedIo, configIndexPort);

        chip.RawChipID                  = (static_cast<uint32>(chipHigh) << 24) | (static_cast<uint32>(chipLow) << 16);
        chip.RawRevision                = chipLow;
        chip.LogicalDeviceNumber        = GetSmscRuntimeLogicalDevice(chipHigh);
        chip.RuntimeAddressRegister     = SuperIoRegisterRuntimeBaseHigh;
        chip.CurrentLogicalDeviceNumber = oldLdn;

        uint8      currentLdn = 0;
        const auto base       = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber, SuperIoRegisterRuntimeBaseHigh, &currentLdn);

        chip.CurrentLogicalDeviceNumber = currentLdn;

        SetSmscRuntimePorts(chip, base);

        found = RecordProbedChip(chip, registration) || found;
    }

    ExitStandardSuperIoConfig(configIndexPort);

    return found;
}

/// <inheritdoc/>
bool SuperIOManager::TrySmscSchSuperIO(uint16 configIndexPort, RegistrationProbe* registration)
{
    // SCH mailbox devices have a distinct identity filter and no conventional runtime base to decode here.
    WritePort8(configIndexPort, SuperIoConfigEnter55);

    const auto chipHigh = ReadConfigByte(configIndexPort, SmscRegisterDeviceIDHigh);
    const auto chipLow  = ReadConfigByte(configIndexPort, SmscRegisterDeviceIDLow);

    if (chipHigh != SmscDeviceSch5627
     && (chipHigh != SmscDeviceSch5636
     || (chipLow & SmscSch5636ReservedLowNibbleMask) == SmscSch5636ReservedLowNibbleValue))
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return false;
    }

    MainboardChipInfo chip;

    InitializeChipInfo(chip, MainboardChipVendor::Smsc, MainboardChipAccessKind::SuperIoIndexedIo, configIndexPort);

    chip.RawChipID                  = (static_cast<uint32>(chipHigh) << 24) | (static_cast<uint32>(chipLow) << 16);
    chip.RawRevision                = chipLow;
    chip.LogicalDeviceNumber        = SuperIoRegisterLogicalDeviceSelect;
    chip.CurrentLogicalDeviceNumber = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

    SetRuntimePortsIndexed(chip, 0, 0);
    ExitStandardSuperIoConfig(configIndexPort);

    return RecordProbedChip(chip, registration);
}

/// <inheritdoc/>
bool SuperIOManager::TryFintekSuperIO(uint16 configIndexPort, RegistrationProbe* registration)
{
    // Fintek shares the double-0x87 entry sequence with Nuvoton but is separated by live vendor identification.
    WritePort8(configIndexPort, IteConfigEnter87);
    WritePort8(configIndexPort, IteConfigEnter87);

    const auto chipHigh = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDHigh);
    const auto chipLow  = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDLow);
    const auto chipID   = static_cast<uint16>((static_cast<uint16>(chipHigh) << 8) | chipLow);

    if (IsInvalidByte(chipHigh)
     || GetNuvotonCompatibleChipVendor(chipID, chipHigh) != MainboardChipVendor::Fintek)
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return false;
    }

    const auto extHigh = ReadConfigByte(configIndexPort, NuvotonConfigRegisterRevisionHigh);
    const auto extLow  = ReadConfigByte(configIndexPort, NuvotonConfigRegisterRevisionLow);
    const auto oldLdn  = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

    const uint8 logicalDeviceNumber = chipID == FintekF71858ChipID
                                    ? FintekF71858HardwareMonitorLogicalDevice
                                    : FintekHardwareMonitorLogicalDevice;

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, logicalDeviceNumber);

    // Read the base twice and verify Fintek's vendor register before trusting the decoded I/O window.
    auto       base         = ReadRuntimeBase(configIndexPort, SuperIoRegisterRuntimeBaseHigh);
    const auto verifiedBase = ReadRuntimeBase(configIndexPort, SuperIoRegisterRuntimeBaseHigh);
    const auto vendorID     = ReadRuntimeBase(configIndexPort, FintekVendorIDRegister);

    WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, oldLdn);
    ExitStandardSuperIoConfig(configIndexPort);

    if (base != verifiedBase || vendorID != FintekVendorID)
    {
        DRIVER_LOG_ERROR(
            "Rejected Fintek chip 0x%04X at config port 0x%04X: base=0x%04X verify=0x%04X vendor=0x%04X.\n",
            chipID,
            configIndexPort,
            base,
            verifiedBase,
            vendorID);

        return false;
    }

    if ((base & FintekRuntimeBaseAlignmentMask) == FintekRuntimeIndexPortOffset)
    {
        // Some firmware stores the data-port-adjusted address; normalize it back to the runtime window base.
        base &= FintekRuntimeBaseAddressMask;
    }

    if (base < FintekMinimumRuntimeBase || (base & FintekRuntimeBaseValidationMask) != 0)
    {
        DRIVER_LOG_ERROR(
            "Rejected Fintek chip 0x%04X at config port 0x%04X because runtime base 0x%04X is invalid.\n",
            chipID,
            configIndexPort,
            base);

        return false;
    }

    MainboardChipInfo chip;

    InitializeChipInfo(chip, MainboardChipVendor::Fintek, MainboardChipAccessKind::SuperIoIndexedIo, configIndexPort);

    chip.RawChipID                  = (static_cast<uint32>(chipHigh) << 24) | (static_cast<uint32>(chipLow) << 16) | (static_cast<uint32>(extHigh) << 8) | extLow;
    chip.RawRevision                = (static_cast<uint32>(extHigh) << 8) | extLow;
    chip.LogicalDeviceNumber        = logicalDeviceNumber;
    chip.CurrentLogicalDeviceNumber = oldLdn;
    chip.RuntimeAddressRegister     = SuperIoRegisterRuntimeBaseHigh;

    SetRuntimePortsIndexed(chip, base, FintekRuntimeIndexPortOffset);

    // The inventory probe reads one runtime register for diagnostics. Registration checks configuration only.
    uint8      probeValue     = 0;
    const auto probeSucceeded = registration == nullptr && ReadRuntimeRegister(chip, 0x20, probeValue);

    DRIVER_LOG_INFO(
        "Fintek runtime access: chip=0x%04X config=0x%04X base=0x%04X index=0x%04X data=0x%04X ldn=0x%02X probe=%s value=0x%02X.\n",
        chipID,
        configIndexPort,
        chip.BaseAddress,
        chip.RuntimeIndexPort,
        chip.RuntimeDataPort,
        chip.LogicalDeviceNumber,
        probeSucceeded ? "ok" : "failed",
        probeValue);

    UNREFERENCED_PARAMETER(probeSucceeded);

    return RecordProbedChip(chip, registration);
}

/// <inheritdoc/>
bool SuperIOManager::TryNuvotonSuperIO(uint16 configIndexPort, RegistrationProbe* registration)
{
    // Enter once, collect identity and revision, derive the family-specific runtime transport, then always exit.
    WritePort8(configIndexPort, IteConfigEnter87);
    WritePort8(configIndexPort, IteConfigEnter87);

    const auto chipHigh = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDHigh);

    if (IsInvalidByte(chipHigh) || !IsKnownNuvotonCompatibleChipHigh(chipHigh))
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return false;
    }

    const auto currentLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);
    const auto chipLow    = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDLow);
    const auto extHigh    = ReadConfigByte(configIndexPort, NuvotonConfigRegisterRevisionHigh);
    const auto extLow     = ReadConfigByte(configIndexPort, NuvotonConfigRegisterRevisionLow);

    const auto chipID      = static_cast<uint16>((static_cast<uint16>(chipHigh) << 8) | chipLow);
    uint32     rawRevision = (static_cast<uint32>(extHigh) << 8) | extLow;

    if (GetNuvotonCompatibleChipVendor(chipID, chipHigh) == MainboardChipVendor::Fintek)
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return false;
    }

    if (chipID == NuvotonNct5887DChipID
     && (ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceSubtype) & NuvotonNct5887DSubtypeMask) != 0)
    {
        // The subtype bit distinguishes NCT5887D from chips that share its high-level identifier.
        rawRevision |= NuvotonRevisionFlagNct5887D;
    }

    MainboardChipInfo chip;

    InitializeChipInfo(chip, GetNuvotonCompatibleChipVendor(chipID, chipHigh), MainboardChipAccessKind::SuperIoIndexedIo, configIndexPort);

    chip.RawChipID                  = (static_cast<uint32>(chipHigh) << 24) | (static_cast<uint32>(chipLow) << 16) | (static_cast<uint32>(extHigh) << 8) | extLow;
    chip.RawRevision                = rawRevision;
    chip.LogicalDeviceNumber        = GetNuvotonHardwareMonitorLogicalDevice(chipID, chipHigh);
    chip.CurrentLogicalDeviceNumber = currentLdn;
    chip.RuntimeAddressRegister     = SuperIoRegisterRuntimeBaseHigh;

    uint8 oldLdn = 0;
    auto  base   = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber, SuperIoRegisterRuntimeBaseHigh, &oldLdn);

    if (IsInvalidRuntimeBase(base) && UsesNuvotonAlternateRuntimeBaseRegister(chipHigh))
    {
        // Certain families moved the hardware-monitor BAR; use the alternate register only when the standard one is
        // invalid.
        base                        = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber, NuvotonAlternateRuntimeBaseHigh, &oldLdn);
        chip.RuntimeAddressRegister = NuvotonAlternateRuntimeBaseHigh;
    }

    chip.CurrentLogicalDeviceNumber = oldLdn;

    if (registration == nullptr && !IsInvalidRuntimeBase(base)
     && IsNuvotonHardwareMonitorIoSpaceLockChip(chipID))
    {
        // These NCT679x/NCT6701 chips can lock hardware-monitor I/O decoding.
        // Verify the decoded base and modify only the lock bit for exact known
        // chip IDs inside fixed kernel discovery.
        const auto verifiedBase = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber, chip.RuntimeAddressRegister, nullptr);

        if (verifiedBase == base)
        {
            const auto ioSpaceUnlocked = EnsureNuvotonHardwareMonitorIoSpaceUnlocked(configIndexPort, chipID);

            DRIVER_LOG_INFO(
                "Nuvoton hardware-monitor I/O space: chip=0x%04X config=0x%04X base=0x%04X state=%s.\n",
                chipID,
                configIndexPort,
                base,
                ioSpaceUnlocked ? "unlocked" : "locked");

            UNREFERENCED_PARAMETER(ioSpaceUnlocked);
        }
    }

    if (chip.Vendor == MainboardChipVendor::Fintek
     || chip.Vendor == MainboardChipVendor::Via
     || chip.Vendor == MainboardChipVendor::AsusEmbeddedController)
    {
        // Compatible vendors in this ID space use a conventional adjacent index/data runtime pair.
        if (chip.Vendor == MainboardChipVendor::Fintek
         && (base & 0x0007) == SuperIoRuntimeDataPortOffset)
        {
            // Some Fintek chips expose the hardware-monitor address with the index-port offset already applied.
            base = static_cast<uint16>(base & 0xFFF8);
        }

        SetRuntimePortsIndexed(chip, base, SuperIoRuntimeDataPortOffset);
    }
    else if ((chipID & NuvotonEsioChipFamilyMask) == NuvotonNct6683ChipFamily
          || (chipID & NuvotonEsioChipFamilyMask) == NuvotonNct6686ChipFamily
          || (chipID & NuvotonEsioChipFamilyMask) == NuvotonNct6687ChipFamily
          || chipID == NuvotonNct5887DChipID)
    {
        // NCT6683D, NCT6686D, NCT6687D and NCT5887D use the eSIO page port at base + 4.
        // Treating base + 6 as a conventional bank register makes every runtime read return 0xFF.
        chip.AccessKind         = MainboardChipAccessKind::SuperIoBankedIndexedIo;
        chip.BankSelectRegister = 0;

        SetRuntimePortsNuvotonEsio(chip, base);
    }
    else
    {
        // Classic Nuvoton/Winbond monitors select a bank through the runtime data port before indexed register access.
        chip.AccessKind         = MainboardChipAccessKind::SuperIoBankedIndexedIo;
        chip.BankSelectRegister = NuvotonBankSelectRegister;

        SetRuntimePortsIndexed(chip, base, SuperIoRuntimeDataPortOffset);

        chip.RuntimeBankPort = chip.RuntimeDataPort;

        if ((chip.Flags & MainboardChipFlagHasRuntimeIo) != 0)
        {
            chip.Flags |= MainboardChipFlagHasBankedRuntimeIo;
        }
    }

    if (registration == nullptr && chip.Vendor == MainboardChipVendor::NuvotonWinbond
     && (chip.Flags & MainboardChipFlagHasRuntimeIo) != 0)
    {
        if (EnsureSuperIoLogicalDeviceEnabled(configIndexPort, chip.LogicalDeviceNumber))
        {
            chip.Flags |= MainboardChipFlagRuntimeInitialized;
        }

        InitializeNuvotonRuntime(chip, chipHigh);
    }

    ExitStandardSuperIoConfig(configIndexPort);

    return RecordProbedChip(chip, registration);
}

/// <inheritdoc/>
bool SuperIOManager::TryIteSuperIO(uint16 configIndexPort, RegistrationProbe* registration, bool& bridgeDetected)
{
    constexpr uint16 keys[] =
    {
        IteConfigKeyLegacy,
        IteConfigKeyZero,
        IteConfigKey8761,
        IteConfigKey8228
    };

    bool found = false;

    // Probe each ITE key. Stop once a bridge takes ownership of the secondary port.
    for (const auto key : keys)
    {
        found = TryIteSuperIOWithKey(configIndexPort, key, key == IteConfigKeyZero, registration, bridgeDetected) || found;

        if (bridgeDetected)
        {
            break;
        }
    }

    return found;
}

/// <inheritdoc/>
bool SuperIOManager::TryIteSuperIOWithKey(uint16 configIndexPort, uint16 key, bool useDouble87Entry, RegistrationProbe* registration, bool& bridgeDetected)
{
    // Enter configuration mode using the requested ITE unlock sequence.
    if (useDouble87Entry)
    {
        EnterIteSuperIoConfigDouble87(configIndexPort);
    }
    else if (key == IteConfigKeyLegacy)
    {
        EnterIteSuperIoConfigLegacy(configIndexPort);
    }
    else
    {
        EnterIteSuperIoConfig(configIndexPort, key);
    }

    const auto chipID = ReadSecondaryIteChipID(configIndexPort);
    bridgeDetected = IsIte8883Bridge(configIndexPort, chipID);

    if (bridgeDetected)
    {
        // Exiting configuration mode would close the monitor behind the bridge.
        return registration == nullptr && TryRecoverIte8883Monitor(configIndexPort, chipID);
    }

    MainboardChipInfo chip;
    const auto found = ReadIteChipInfo(configIndexPort, registration, chip, chipID);

    ExitIteSuperIoConfig(configIndexPort);

    return found && RecordProbedChip(chip, registration);
}

/// <inheritdoc/>
bool SuperIOManager::TryRecoverIte8883Monitor(uint16 configIndexPort, uint16 chipID)
{
    const auto recoveredChipID = RecoverIte8883Bridge(configIndexPort, chipID, WriteConfigByte, sleepMs, ReadConfigByte);
    MainboardChipInfo chip;

    if (recoveredChipID == 0
     || !ReadIteChipInfo(configIndexPort, nullptr, chip, recoveredChipID)
     || (chip.Flags & MainboardChipFlagHasRuntimeIo) == 0
     || !RecordProbedChip(chip, nullptr))
    {
        return false;
    }

    DRIVER_LOG_INFO("Recovered ITE monitor 0x%04X behind the IT8883 bridge.\n", recoveredChipID);
    return true;
}

/// <inheritdoc/>
bool SuperIOManager::ReadIteChipInfo(uint16 configIndexPort, const RegistrationProbe* registration, MainboardChipInfo& chip, uint16 expectedChipID)
{
    const auto chipHigh = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDHigh);

    if (IsInvalidByte(chipHigh))
    {
        return false;
    }

    const auto currentLdn = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);
    const auto chipLow    = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDLow);
    const auto revision   = ReadConfigByte(configIndexPort, IteConfigRegisterRevision);
    const auto chipID     = static_cast<uint16>((static_cast<uint16>(chipHigh) << 8) | chipLow);

    if (!IsLikelyIteChip(chipID) || (expectedChipID != 0 && chipID != expectedChipID))
    {
        return false;
    }

    InitializeChipInfo(chip, MainboardChipVendor::Ite, MainboardChipAccessKind::SuperIoIndexedIo, configIndexPort);

    chip.RawChipID                  = (static_cast<uint32>(chipHigh) << 24) | (static_cast<uint32>(chipLow) << 16) | (static_cast<uint32>(revision) << 8);
    chip.RawRevision                = revision;
    chip.LogicalDeviceNumber        = GetIteHardwareMonitorLogicalDevice(chipID);
    chip.CurrentLogicalDeviceNumber = currentLdn;
    chip.RuntimeAddressRegister     = SuperIoRegisterRuntimeBaseHigh;

    // Read the hardware monitor base. The base read restores the previous LDN.
    uint8      oldLdn = 0;
    const auto base   = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber, SuperIoRegisterRuntimeBaseHigh, &oldLdn);

    chip.CurrentLogicalDeviceNumber = oldLdn;

    SetRuntimePortsIndexed(chip, base, SuperIoRuntimeDataPortOffset);

    // Resolve the separate GPIO port window for supported ITE chips when direct I/O is requested.
    if (registration != nullptr && (registration->Requested.Flags & MainboardChipFlagRuntimeUsesDirectIo) != 0)
    {
        const auto gpioPortCount = GetIteGpioPortCount(chipID);

        if (gpioPortCount == 0)
        {
            return false;
        }

        chip.LogicalDeviceNumber    = IteGpioLogicalDevice;
        chip.RuntimeAddressRegister = IteGpioRuntimeBaseRegister;

        const auto gpioBase = ReadLogicalDeviceRuntimeBase(configIndexPort, chip.LogicalDeviceNumber,
                                                            chip.RuntimeAddressRegister, &oldLdn);

        chip.CurrentLogicalDeviceNumber = oldLdn;

        const auto gpioEnd = static_cast<uint32>(gpioBase) + gpioPortCount;

        if (gpioBase < MinimumRegisteredRuntimeBase || (gpioBase & IteGpioRuntimeBaseValidationMask) != 0
         || (gpioBase <= chip.RuntimeDataPort && gpioEnd > chip.RuntimeIndexPort))
        {
            return false;
        }

        SetRuntimePortsDirect(chip, gpioBase, gpioPortCount);
    }

    return true;
}

/// <inheritdoc/>
bool SuperIOManager::TryAspeedSuperIO(uint16 configIndexPort, RegistrationProbe* registration)
{
    // ASPEED detection currently exposes configuration identity only; no runtime sensor window is assumed.
    WritePort8(configIndexPort, AspeedConfigEnter);
    WritePort8(configIndexPort, AspeedConfigEnter);

    const auto chipHigh = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDHigh);

    if (chipHigh != AspeedDeviceAst26xx)
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return false;
    }

    MainboardChipInfo chip;

    InitializeChipInfo(chip, MainboardChipVendor::Aspeed, MainboardChipAccessKind::SuperIoConfigOnly, configIndexPort);

    chip.RawChipID   = static_cast<uint32>(chipHigh) << 24;
    chip.RawRevision = 0;

    ExitStandardSuperIoConfig(configIndexPort);

    return RecordProbedChip(chip, registration);
}

/// <inheritdoc/>
bool SuperIOManager::AddChip(const MainboardChipInfo& chip, uint32* index)
{
    // Publish only valid, unique identities into the fixed ABI inventory.
    if (g_ChipCount >= SUPERIO_MAX_CHIP_COUNT)
    {
        return false;
    }

    if (chip.RawChipID == 0 || chip.RawChipID == 0xFFFFFFFF)
    {
        return false;
    }

    for (uint32 i = 0; i < g_ChipCount; ++i)
    {
        // Duplicate transports can be discovered through several entry keys or aliased configuration ports.
        if (IsDuplicateChip(g_Chips[i], chip))
        {
            if (index != nullptr)
            {
                *index = i;
            }

            return false;
        }
    }

    const auto newIndex = g_ChipCount;
    auto       publishedChip = chip;

    publishedChip.ChipHandle = CreateChipHandle(newIndex);
    g_Chips[g_ChipCount++]   = publishedChip;

    if (index != nullptr)
    {
        *index = newIndex;
    }

    DRIVER_LOG_INFO(
        "Identified mainboard chip: handle=0x%08X vendor=%u raw=0x%08X config=0x%04X base=0x%04X ldn=0x%02X access=%u flags=0x%08X\n",
        publishedChip.ChipHandle,
        static_cast<uint32>(chip.Vendor),
        chip.RawChipID,
        chip.ConfigIndexPort,
        chip.BaseAddress,
        chip.LogicalDeviceNumber,
        static_cast<uint32>(chip.AccessKind),
        chip.Flags);

    return true;
}
