// SPDX-License-Identifier: MPL-2.0

#include <SMBusManager.h>

#include <Device.h>
#include <Driver/HardwareAccessSynchronization.h>
#include <HardwareAccessPorts.h>
#include <PciClassIdentifiers.h>

#include <SMBusHardwareDescriptor.h>

#include <SMBusNuvotonNct679x.h>
#include <SuperIO/SuperIOConstants.h>
#include <SuperIO/SuperIOHelpers.h>

using namespace PciConfiguration;

namespace
{
    /// <summary>
    /// PCI configuration offset containing the command register.
    /// </summary>
    constexpr uint8 PciCommandOffset = 0x04;

    /// <summary>
    /// PCI command bit that enables I/O-space decoding.
    /// </summary>
    constexpr uint16 PciCommandIoEnabled = 0x01;

    /// <summary>
    /// PCI host-control register used by an Intel I801-compatible SMBus.
    /// </summary>
    constexpr uint8 IntelHostControlOffset = 0x40;

    /// <summary>
    /// PCI host-control register used by an AMD PIIX4-compatible SMBus.
    /// </summary>
    constexpr uint8 AmdHostControlOffset = 0xD2;

    /// <summary>
    /// Host-control bit indicating that firmware enabled SMBus transactions.
    /// </summary>
    constexpr uint8 HostEnabledBit = 0x01;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT5577 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct5577SmbusID        = 0xC330;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT6102 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct6102SmbusID        = 0x1060;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT6791 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct6791SmbusID        = 0xC800;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT6792 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct6792SmbusID        = 0xC910;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT6793 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct6793SmbusID        = 0xD120;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT6795 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct6795SmbusID        = 0xD350;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT6796 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct6796SmbusID        = 0xD420;

    /// <summary>
    /// Masked Super I/O identifier of the Nuvoton NCT6798 SMBus function.
    /// </summary>
    constexpr uint16 NuvotonNct6798SmbusID        = 0xD428;

    /// <summary>
    /// Removes revision bits before matching a Nuvoton SMBus function identifier.
    /// </summary>
    constexpr uint16 NuvotonNctSmbusIDMask        = 0xFFF8;

    /// <summary>
    /// Selects the Nuvoton logical device that exposes the SMBus controller.
    /// </summary>
    constexpr uint8  NuvotonSmbusLogicalDevice    = 0x0B;

    /// <summary>
    /// First Super I/O configuration register containing the Nuvoton SMBus base.
    /// </summary>
    constexpr uint8  NuvotonSmbusBaseHigh         = 0x62;

    /// <summary>
    /// Clears non-address bits from the Nuvoton SMBus base registers.
    /// </summary>
    constexpr uint16 NuvotonSmbusBaseMask         = 0xFFF8;

    /// <summary>
    /// Number of consecutive I/O ports required by the Nuvoton SMBus controller.
    /// </summary>
    constexpr uint32 NuvotonSmbusPortWindowLength = 0x0F;

    /// <summary>
    /// Determines whether HAWK changed any controller configuration that must be restored.
    /// </summary>
    /// <param name="ownership">The ownership used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool HasConfigurationOwnership(const SMBusConfigurationOwnership& ownership)
    {
        return ownership.PciIoSpaceEnabled || ownership.HostConfigMask != 0;
    }

    /// <summary>
    /// Copies a descriptor name into the fixed ABI field with guaranteed null termination.
    /// </summary>
    /// <param name="descriptor">The descriptor used by the operation.</param>
    /// <param name="name">The name used by the operation.</param>
    void CopyDescriptorName(SMBusDescriptor& descriptor, const char* name)
    {
        // Always terminate the fixed ABI field, even when the source exactly reaches its usable capacity.
        RtlZeroMemory(descriptor.Name, sizeof(descriptor.Name));

        if (name == nullptr)
        {
            return;
        }

        // Leave the final zero from RtlZeroMemory intact rather than relying on the caller's string termination.
        for (uint32 i = 0; i + 1 < sizeof(descriptor.Name) && name[i] != '\0'; ++i)
        {
            descriptor.Name[i] = name[i];
        }
    }

    /// <summary>
    /// Maps an allowlisted Nuvoton chip identifier to its stable controller display name.
    /// </summary>
    /// <param name="chipID">The chip ID used by the operation.</param>
    /// <returns>The value produced by get Nuvoton nct679x SMBus name.</returns>
    const char* GetNuvotonNct679xSMBusName(uint16 chipID)
    {
        switch (chipID & NuvotonNctSmbusIDMask)
        {
            case NuvotonNct5577SmbusID:
                return "Nuvoton NCT5577D SMBus";
            case NuvotonNct6102SmbusID:
                return "Nuvoton NCT6102D/NCT6106D SMBus";
            case NuvotonNct6791SmbusID:
                return "Nuvoton NCT6791D SMBus";
            case NuvotonNct6792SmbusID:
                return "Nuvoton NCT6792D SMBus";
            case NuvotonNct6793SmbusID:
                return "Nuvoton NCT6793D SMBus";
            case NuvotonNct6795SmbusID:
                return "Nuvoton NCT6795D SMBus";
            case NuvotonNct6796SmbusID:
                return "Nuvoton NCT6796D SMBus";
            case NuvotonNct6798SmbusID:
                return "Nuvoton NCT6798D SMBus";
            default:
                return nullptr;
        }
    }

    /// <summary>
    /// Enumerates valid PCI functions and invokes a callback with their vendor/device identity.
    /// </summary>
    /// <param name="callback">The callback used by the operation.</param>
    template <typename Callback>
    void EnumeratePciDevices(Callback callback)
    {
        // Scan all legal BDF coordinates, but probe functions 1-7 only when function zero reports multifunction.
        for (uint32 bus = 0; bus <= MaximumBusNumber; ++bus)
        {
            // Enumerate every PCI device and function on the target bus for the supplied callback.
            for (uint32 dev = 0; dev < DeviceCount; ++dev)
            {
                bool multiFunction = false;

                // Visit each function belonging to the current PCI device number.
                for (uint32 func = 0; func < FunctionCount; ++func)
                {
                    if (!multiFunction && func > 0)
                    {
                        break;
                    }

                    const auto pciAddress = PciBusDevFunc(bus, dev, func);

                    uint32 id = 0;

                    // Probe vendor/device identity with one configuration-space read.
                    if (!NT_SUCCESS(Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, id)))
                    {
                        continue;
                    }

                    const auto vendorID = static_cast<uint16>(id & 0xFFFF);
                    const auto deviceID = static_cast<uint16>((id >> 16) & 0xFFFF);

                    if (vendorID == 0xFFFF || vendorID == 0x0000)
                    {
                        continue;
                    }

                    if (func == 0)
                    {
                        uint8 headerType = 0;

                        // Function zero advertises whether functions one through seven may exist.
                        if (NT_SUCCESS(Device::ReadPciConfigUInt8(pciAddress, HeaderTypeOffset, headerType)))
                        {
                            multiFunction = (headerType & 0x80) != 0;
                        }
                    }

                    if (!callback(pciAddress, vendorID, deviceID))
                    {
                        // A false result lets a specialized caller stop after its desired match without rescanning PCI.
                        return;
                    }
                }
            }
        }
    }
}

/// <inheritdoc/>
SMBus::SMBus()
    : Interface(nullptr)
    , Identification{ { SMBusType::Unknown } }
    , ConfigurationOwnership{ 0 }
{
}

/// <inheritdoc/>
SMBus::~SMBus()
{
    // Destroy the backend before restoring PCI ownership so it cannot issue another transaction against disabled I/O.
    Interface.Reset();

    if (!HasConfigurationOwnership(ConfigurationOwnership))
    {
        return;
    }

    const auto status = RestoreSMBusControllerConfiguration(Identification.PCIAddress, ConfigurationOwnership);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_ERROR(
            "Failed to restore SMBus PCI configuration at address 0x%08X. Status: 0x%08X\n",
            Identification.PCIAddress,
            status);
    }
}

/// <inheritdoc/>
SMBusManager::SMBusManager()
    : SMBuses(
        [](SMBus* smbus)
        {
            delete smbus;
        })
    , Candidates(
        [](SMBusIdentificationResult* candidate)
        {
            delete candidate;
        })
{
    ExInitializeFastMutex(&ActivationMutex);
}

/// <inheritdoc/>
uint32 SMBusManager::DetectSMBuses()
{
    return IdentifySMBuses();
}

/// <inheritdoc/>
SMBus* SMBusManager::GetSMBus(uint32 index)
{
    // Driver indexes are stable public identifiers and need not match the list's internal traversal position.
    struct Context
    {
        uint32 Index;
        SMBus* SMBus;
    };

    Context ctx = { index, nullptr };

    SMBuses.ForEach([](SMBus* smbus, void* context) -> bool
    {
        auto ctx = static_cast<Context*>(context);

        if (smbus->Identification.DriverIndex == ctx->Index)
        {
            ctx->SMBus = smbus;

            return false; // Stop iteration
        }

        return true; // Continue iteration
    }, &ctx);

    return ctx.SMBus;
}

/// <inheritdoc/>
uint32 SMBusManager::GetSMBusCount() const
{
    return SMBuses.Size();
}

/// <inheritdoc/>
uint32 SMBusManager::GetIdentificationResults(SMBusIdentificationResult* results, uint32 maxCount) const
{
    // Copy complete ABI records and stop at caller capacity; no partial result is ever exposed.
    if (results == nullptr || maxCount == 0)
    {
        return 0;
    }

    struct Context
    {
        SMBusIdentificationResult* Results;
        uint32                     MaxCount;
        uint32                     CurrentIndex;
    };

    Context ctx = { results, maxCount, 0 };

    SMBuses.ForEach([](SMBus* smbus, void* context) -> bool
    {
        auto ctx = static_cast<Context*>(context);

        if (ctx->CurrentIndex < ctx->MaxCount)
        {
            ctx->Results[ctx->CurrentIndex] = smbus->Identification;

            ++ctx->CurrentIndex;
        }
        else
        {
            return false; // Stop iteration
        }

        return true; // Continue iteration
    }, &ctx);

    return ctx.CurrentIndex;
}

/// <inheritdoc/>
uint32 SMBusManager::GetCandidateCount() const
{
    return Candidates.Size();
}

/// <inheritdoc/>
uint32 SMBusManager::GetCandidateResults(SMBusIdentificationResult* results, uint32 maxCount) const
{
    if (results == nullptr || maxCount == 0)
    {
        return 0;
    }

    ExAcquireFastMutex(&ActivationMutex);

    const auto count = Candidates.Size() < maxCount ? Candidates.Size() : maxCount;

    for (uint32 index = 0; index < count; ++index)
    {
        const auto* candidate = Candidates.Get(index);

        if (candidate != nullptr)
        {
            results[index] = *candidate;
        }
    }

    ExReleaseFastMutex(&ActivationMutex);

    return count;
}

/// <inheritdoc/>
uint32 SMBusManager::ActivateExperimentalControllers()
{
    ExAcquireFastMutex(&ActivationMutex);

    uint32 activated = 0;

    for (uint32 index = 0; index < Candidates.Size(); ++index)
    {
        auto* candidate = Candidates.Get(index);

        if (candidate == nullptr
         || candidate->Descriptor.Type != SMBusType::Unknown
         || candidate->DriverIndex != MAXULONG
         || !candidate->IsIOEnabled)
        {
            continue;
        }

        SMBusHardwareDescriptor descriptor { };

        if (!TryCreateExperimentalSMBusDescriptor(
            candidate->Descriptor.VendorID, candidate->Descriptor.DeviceID, descriptor))
        {
            continue;
        }

        const auto hostControlOffset = descriptor.Descriptor.Type == SMBusType::I801_Experimental
            ? IntelHostControlOffset
            : AmdHostControlOffset;

        uint8 hostControl = 0;

        if (!NT_SUCCESS(Device::ReadPciConfigUInt8(candidate->PCIAddress, hostControlOffset, hostControl))
         || (hostControl & HostEnabledBit) == 0)
        {
            // Never enable an unfamiliar controller through PCI configuration writes.
            continue;
        }

        // Unknown hosts must already be enabled by firmware or the OS. No PCI enable bits are changed here.
        uint32 count = 0;
        const auto status = AddSMBusController(candidate->PCIAddress, descriptor, count);

        if (NT_SUCCESS(status) && count > 0)
        {
            candidate->DriverIndex = SMBuses.Size() - count;
            activated += count;
        }
    }

    ExReleaseFastMutex(&ActivationMutex);

    return activated;
}

/// <inheritdoc/>
uint32 SMBusManager::IdentifySMBuses()
{
    uint32 smbusCount = 0;

    uint32     descriptorCount = 0;
    const auto descriptors     = GetSMBusHardwareDescriptors(descriptorCount);

    // PCI enumeration is the expensive dimension. Scan it once and compare each present device with the small table.
    EnumeratePciDevices([&](uint32 pciAddress, uint16 vendorID, uint16 deviceID) -> bool
    {
        const SMBusHardwareDescriptor* inventoryDescriptor = nullptr;

        for (uint32 index = 0; index < descriptorCount; ++index)
        {
            const auto& descriptor = descriptors[index];

            if (descriptor.Descriptor.VendorID == vendorID
             && descriptor.Descriptor.DeviceID == deviceID
             && (inventoryDescriptor == nullptr || inventoryDescriptor->Descriptor.Type == SMBusType::Unsupported))
            {
                inventoryDescriptor = &descriptor;
            }
        }

        uint32 classRevision = 0;

        const auto hasSMBusClass = NT_SUCCESS(Device::ReadPciConfigUInt32(
            pciAddress, PciClassIdentifiers::ClassRevisionOffset, classRevision))
            && static_cast<uint8>(classRevision >> 24) == PciClassIdentifiers::SerialBusControllerBaseClass
            && static_cast<uint8>(classRevision >> 16) == PciClassIdentifiers::SMBusControllerSubclass;

        if (inventoryDescriptor != nullptr || hasSMBusClass)
        {
            // Kernel operator new already zeroes the pool allocation; avoid value-initialization before the null check.
            auto* rawCandidate = new SMBusIdentificationResult;

            if (rawCandidate != nullptr)
            {
                KernelUniquePtr<SMBusIdentificationResult> candidate(rawCandidate);

                if (inventoryDescriptor != nullptr)
                {
                    candidate->Descriptor = inventoryDescriptor->Descriptor;
                }
                else
                {
                    candidate->Descriptor.Type     = SMBusType::Unknown;
                    candidate->Descriptor.VendorID = vendorID;
                    candidate->Descriptor.DeviceID = deviceID;

                    CopyDescriptorName(candidate->Descriptor, "Unknown PCI SMBus");
                }

                candidate->PCIAddress  = pciAddress;
                candidate->DriverIndex = MAXULONG;

                uint16 pciCommand = 0;

                if (NT_SUCCESS(Device::ReadPciConfigUInt16(pciAddress, PciCommandOffset, pciCommand)))
                {
                    candidate->PCICommand  = pciCommand;
                    candidate->IsIOEnabled = (pciCommand & PciCommandIoEnabled) != 0;
                }

                if (NT_SUCCESS(Candidates.Add(candidate.Get())))
                {
                    candidate.Release();
                }
            }
        }

        // Multiple descriptors can intentionally match one PCI identity when revisions expose different hosts.
        for (uint32 i = 0; i < descriptorCount; ++i)
        {
            const auto& desc = descriptors[i];

            if (desc.Descriptor.VendorID != vendorID || desc.Descriptor.DeviceID != deviceID)
            {
                continue;
            }

            DRIVER_LOG_TRACE("Found SMBus candidate: %s at PCI address 0x%08X\n", desc.Descriptor.Name, pciAddress);

            auto status = AddSMBusController(pciAddress, desc, smbusCount);

            if (!NT_SUCCESS(status))
            {
                DRIVER_LOG_TRACE("Failed to add SMBus controller %s at PCI address 0x%08X: 0x%08X\n",
                    desc.Descriptor.Name,
                    pciAddress,
                    status);
            }
        }

        return true;
    });

    // Nuvoton eSIO controllers are not PCI functions and therefore require a separate Super I/O configuration probe.
    IdentifyNuvotonNct679xSMBuses(smbusCount);

    return smbusCount;
}

/// <inheritdoc/>
NTSTATUS SMBusManager::AddSMBusController(uint32 pciAddress, const SMBusHardwareDescriptor& desc, uint32& smbusCount)
{
    // Identification may temporarily enable PCI I/O decoding. Ownership records exactly what must later be restored.
    SMBusIdentificationResult    result    = { { SMBusType::Unknown } };
    SMBusConfigurationOwnership ownership = { 0 };

    result.PCIAddress = pciAddress;

    auto status = IdentifySMBusController(pciAddress, desc, result, ownership);

    if (!NT_SUCCESS(status))
    {
        if (HasConfigurationOwnership(ownership))
        {
            const auto restoreStatus = RestoreSMBusControllerConfiguration(pciAddress, ownership);

            if (!NT_SUCCESS(restoreStatus))
            {
                DRIVER_LOG_ERROR(
                    "Failed to roll back SMBus PCI configuration at address 0x%08X. Status: 0x%08X\n",
                    pciAddress,
                    restoreStatus);
            }
        }

        return status;
    }

    if ((desc.Descriptor.Type == SMBusType::I801_Experimental
      || desc.Descriptor.Type == SMBusType::Piix4_Experimental)
     && ContainsSMBusBaseAddress(result.SMBusBaseAddress))
    {
        return STATUS_OBJECT_NAME_COLLISION;
    }

    bool ownershipTransferred = false;

    // Instantiate every controller described by the validated SMBus discovery result.
    for (uint8 smbusIndex = 0; smbusIndex < desc.ControllerCount; ++smbusIndex)
    {
        // A physical controller may expose several independent channels with one shared PCI configuration owner.
        KernelUniquePtr<SMBusInterface> interface;

        status = desc.Create(result, smbusIndex, interface);

        if (!NT_SUCCESS(status) || !interface)
        {
            DRIVER_LOG_TRACE("SMBus implementation for %s is not available. Status: 0x%08X\n", result.Descriptor.Name, status);
            continue;
        }

        const SMBusConfigurationOwnership interfaceOwnership = ownershipTransferred
                                                             ? SMBusConfigurationOwnership{ 0 }
                                                             : ownership;

        status = AddSMBusInterface(result, interface, interfaceOwnership, smbusCount);

        if (!NT_SUCCESS(status))
        {
            if (!ownershipTransferred && HasConfigurationOwnership(ownership))
            {
                const auto restoreStatus = RestoreSMBusControllerConfiguration(pciAddress, ownership);

                if (!NT_SUCCESS(restoreStatus))
                {
                    DRIVER_LOG_ERROR(
                        "Failed to roll back SMBus PCI configuration at address 0x%08X. Status: 0x%08X\n",
                        pciAddress,
                        restoreStatus);
                }
            }

            return status;
        }

        if (!ownershipTransferred && HasConfigurationOwnership(interfaceOwnership))
        {
            // Attach restoration responsibility once; duplicating it would restore configuration while peers remain
            // live.
            ownershipTransferred = true;
        }
    }

    if (!ownershipTransferred && HasConfigurationOwnership(ownership))
    {
        // No usable interface retained the controller, so undo discovery-time changes immediately.
        const auto restoreStatus = RestoreSMBusControllerConfiguration(pciAddress, ownership);

        if (!NT_SUCCESS(restoreStatus))
        {
            DRIVER_LOG_ERROR(
                "Failed to restore unused SMBus PCI configuration at address 0x%08X. Status: 0x%08X\n",
                pciAddress,
                restoreStatus);
        }
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusManager::AddSMBusInterface(
    SMBusIdentificationResult& result,
    KernelUniquePtr<SMBusInterface>& interface,
    const SMBusConfigurationOwnership& ownership,
    uint32& smbusCount)
{
    if (!interface)
    {
        return STATUS_INVALID_PARAMETER_2;
    }

    // Publish the next index only after a concrete backend exists; failed candidates never create gaps.
    result.DriverIndex           = SMBuses.Size();
    result.HasSPDWriteProtection = interface->HasSPDWriteProtectionEnabled();

    DRIVER_LOG_INFO("Identified SMBus controller: %s\n" , result.Descriptor.Name                      );
    DRIVER_LOG_INFO("  PCI Address: 0x%08X\n"           , result.PCIAddress                           );
    DRIVER_LOG_INFO("  PCI Command: 0x%04X\n"           , result.PCICommand                           );
    DRIVER_LOG_INFO("  I/O Enabled: %s\n"               , result.IsIOEnabled           ? "Yes" : "No" );
    DRIVER_LOG_INFO("  SPD Write Protection: %s\n"      , result.HasSPDWriteProtection ? "Yes" : "No" );
    DRIVER_LOG_INFO("  Raw SMBus Base Address: 0x%04X\n", result.RawSMBusBaseAddress                  );
    DRIVER_LOG_INFO("  SMBus Base Address: 0x%04X\n"    , result.SMBusBaseAddress                     );
    DRIVER_LOG_INFO("  Driver Index: %u\n"              , result.DriverIndex                          );

    // Keep both allocations locally owned until the list accepts the complete controller object.
    KernelUniquePtr<SMBus> smbus(new SMBus());

    if (!smbus)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    smbus->Identification = result;
    smbus->Interface.Reset(interface.Release());

    const auto status = SMBuses.Add(smbus.Get());

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Transfer configuration-restoration duty together with the controller's lifetime.
    smbus->ConfigurationOwnership = ownership;

    smbus.Release();

    ++smbusCount;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusManager::IdentifySMBusController(
    uint32 pciAddress,
    const SMBusHardwareDescriptor& desc,
    SMBusIdentificationResult& result,
    SMBusConfigurationOwnership& ownership)
{
    // Re-read identity at the handoff boundary because the device may have disappeared since enumeration.
    uint16 vendorID = 0;
    uint16 deviceID = 0;

    // Confirm vendor identity immediately before descriptor-specific discovery mutates any enable bits.
    auto status = Device::ReadPciConfigUInt16(pciAddress, VendorIDOffset, vendorID);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_TRACE("Failed to read PCI vendor ID at address 0x%08X: 0x%08X\n", pciAddress, status);

        return status;
    }

    if (vendorID == 0xFFFF || vendorID == 0x0000)
    {
        return STATUS_NOT_FOUND;
    }

    // Confirm the paired device identifier still matches the selected descriptor.
    status = Device::ReadPciConfigUInt16(pciAddress, DeviceIDOffset, deviceID);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_TRACE("Failed to read PCI device ID at address 0x%08X: 0x%08X\n", pciAddress, status);

        return status;
    }

    if (vendorID != desc.Descriptor.VendorID || deviceID != desc.Descriptor.DeviceID)
    {
        return STATUS_NOT_FOUND;
    }

    // The descriptor's callback decodes BARs and may record reversible configuration changes in ownership.
    result.Descriptor = desc.Descriptor;

    return desc.Identify(pciAddress, desc, result, ownership);
}

/// <inheritdoc/>
void SMBusManager::IdentifyNuvotonNct679xSMBuses(uint32& smbusCount)
{
    // Probe only standardized Super I/O configuration ports; arbitrary port scanning is unsafe in kernel mode.
    for (uint32 i = 0; i < constArraySize(SuperIoConfigPorts); ++i)
    {
        SMBusIdentificationResult result = { { SMBusType::Unknown } };

        KernelUniquePtr<SMBusInterface> interface;

        const auto status = IdentifyNuvotonNct679xSMBus(SuperIoConfigPorts[i], result, interface);

        if (!NT_SUCCESS(status))
        {
            continue;
        }

        if (ContainsSMBusBaseAddress(result.SMBusBaseAddress))
        {
            // Several config ports can alias the same chip, so deduplicate by the runtime register window.
            DRIVER_LOG_TRACE(
                "Skipping duplicate Nuvoton eSIO SMBus host at config port 0x%04X, base 0x%04X\n",
                SuperIoConfigPorts[i],
                result.SMBusBaseAddress);

            continue;
        }

        const SMBusConfigurationOwnership ownership = { 0 };
        auto addStatus = AddSMBusInterface(result, interface, ownership, smbusCount);

        if (!NT_SUCCESS(addStatus))
        {
            DRIVER_LOG_TRACE(
                "Failed to add Nuvoton eSIO SMBus host at config port 0x%04X: 0x%08X\n",
                SuperIoConfigPorts[i],
                addStatus);
        }
    }
}

/// <inheritdoc/>
NTSTATUS SMBusManager::IdentifyNuvotonNct679xSMBus(
    uint16 configIndexPort,
    SMBusIdentificationResult& result,
    KernelUniquePtr<SMBusInterface>& interface)
{
    // Configuration mode is a shared index/data protocol; hold its lock through entry, validation, and exit.
    HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

    if (!superIoGuard.IsAcquired())
    {
        return superIoGuard.Status();
    }

    // Nuvoton uses the standard double-0x87 key to expose configuration registers.
    WritePort8(configIndexPort, IteConfigEnter87);
    WritePort8(configIndexPort, IteConfigEnter87);

    const auto chipHigh = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDHigh);

    if (IsInvalidByte(chipHigh) || !IsKnownNuvotonCompatibleChipHigh(chipHigh))
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return STATUS_NOT_FOUND;
    }

    const auto  chipLow = ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDLow);
    const auto  chipID  = static_cast<uint16>((static_cast<uint16>(chipHigh) << 8) | chipLow);
    const auto* name    = GetNuvotonNct679xSMBusName(chipID);

    if (name == nullptr)
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return STATUS_NOT_SUPPORTED;
    }

    if (GetNuvotonCompatibleChipVendor(chipID, chipHigh) != MainboardChipVendor::NuvotonWinbond)
    {
        ExitStandardSuperIoConfig(configIndexPort);

        return STATUS_NOT_SUPPORTED;
    }

    if (!EnsureSuperIoLogicalDeviceEnabled(configIndexPort, NuvotonSmbusLogicalDevice))
    {
        // Exit before returning on every post-entry path so normal runtime register decoding is restored.
        ExitStandardSuperIoConfig(configIndexPort);

        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    uint8 oldLdn       = 0;
    const auto rawBase = ReadLogicalDeviceRuntimeBase(configIndexPort, NuvotonSmbusLogicalDevice, NuvotonSmbusBaseHigh, &oldLdn);

    UNREFERENCED_PARAMETER(oldLdn);

    ExitStandardSuperIoConfig(configIndexPort);

    // Low BAR bits contain flags rather than address bits; normalize before range policy and duplicate checks.
    const auto normalizedBase = static_cast<uint16>(rawBase & NuvotonSmbusBaseMask);

    if (IsInvalidRuntimeBase(normalizedBase)
     || !HardwareAccessPorts::IsSafeIoPortRange(normalizedBase, NuvotonSmbusPortWindowLength))
    {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    result.Descriptor.Type          = SMBusType::NuvotonNct679x;
    result.Descriptor.VendorID      = 0;
    result.Descriptor.DeviceID      = chipID;
    result.Descriptor.PCIBaseOffset = NuvotonSmbusLogicalDevice;

    CopyDescriptorName(result.Descriptor, name);

    result.PCIAddress          = 0xFFFFFFFF;
    result.PCICommand          = 0;
    result.IsIOEnabled         = true;
    result.RawSMBusBaseAddress = rawBase;
    result.SMBusBaseAddress    = normalizedBase;

    interface.Reset(new SMBusNuvotonNct679x(result.SMBusBaseAddress));

    return interface ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
}

/// <inheritdoc/>
bool SMBusManager::ContainsSMBusBaseAddress(uint16 baseAddress) const
{
    // Stop at the first match because list entries already represent unique usable controller windows.
    struct Context
    {
        uint16 BaseAddress;
        bool   Found;
    };

    Context ctx = { baseAddress, false };

    SMBuses.ForEach([](SMBus* smbus, void* context) -> bool
    {
        auto ctx = static_cast<Context*>(context);

        if (smbus != nullptr && smbus->Identification.SMBusBaseAddress == ctx->BaseAddress)
        {
            ctx->Found = true;

            return false;
        }

        return true;
    }, &ctx);

    return ctx.Found;
}
