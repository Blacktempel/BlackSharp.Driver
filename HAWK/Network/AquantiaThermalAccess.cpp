// SPDX-License-Identifier: MPL-2.0

#include <ntifs.h>

#include <Network/AquantiaThermalAccess.h>

#include <Device.h>
#include <Driver/AccessPolicy.h>
#include <IOCTL.h>
#include <PciClassIdentifiers.h>

using namespace PciConfiguration;

namespace
{
    /// <summary>
    /// Identifies network-adapter PnP device interfaces.
    /// </summary>
    constexpr GUID NetworkDeviceInterfaceGuid =
    {
        0xCAC88484, 0x7515, 0x4C03, { 0x82, 0xE6, 0x71, 0xA8, 0x7A, 0xBA, 0xC3, 0x61 }
    };

    /// <summary>
    /// Identifies the PCI vendor of Atlantic-2 network controllers.
    /// </summary>
    constexpr uint16 AquantiaVendorID = 0x1D6A;

    /// <summary>
    /// Identifies the PCI command register offset.
    /// </summary>
    constexpr uint32 PciCommandOffset = 0x04;

    /// <summary>
    /// Identifies the low BAR0 register offset.
    /// </summary>
    constexpr uint32 PciBar0LowOffset = 0x10;

    /// <summary>
    /// Identifies the high half of a 64-bit BAR0.
    /// </summary>
    constexpr uint32 PciBar0HighOffset = 0x14;

    /// <summary>
    /// Identifies the PCI network-controller base class.
    /// </summary>
    constexpr uint8 NetworkBaseClass = 0x02;

    /// <summary>
    /// Identifies the PCI Ethernet subclass.
    /// </summary>
    constexpr uint8 EthernetSubclass = 0x00;

    /// <summary>
    /// Indicates that memory-space decoding is enabled in the PCI command register.
    /// </summary>
    constexpr uint16 PciMemoryDecodeEnabled = 0x02;

    /// <summary>
    /// Identifies I/O-space BARs that cannot contain the firmware window.
    /// </summary>
    constexpr uint32 PciBarIoSpace = 0x01;

    /// <summary>
    /// Selects the address-width field in a memory BAR.
    /// </summary>
    constexpr uint32 PciBarTypeMask = 0x06;

    /// <summary>
    /// Identifies a 64-bit memory BAR.
    /// </summary>
    constexpr uint32 PciBarType64 = 0x04;

    /// <summary>
    /// Removes BAR attribute bits from the bus-relative address.
    /// </summary>
    constexpr uint64 PciBarAddressMask = 0xFFFFFFF0ull;

    /// <summary>
    /// Identifies the driver packet layout.
    /// </summary>
    constexpr uint32 PacketVersion = 1;

    /// <summary>
    /// Limits temporary PnP resource allocations.
    /// </summary>
    constexpr ULONG ResourcePoolTag = 'tAWH';

    /// <summary>
    /// Identifies the start of the Atlantic-2 firmware output window within BAR0.
    /// </summary>
    constexpr uint32 FirmwareOutputOffset = 0x13000;

    /// <summary>
    /// Locates PHY health within the firmware output window.
    /// </summary>
    constexpr uint32 PhyHealthOffset = 0x620;

    /// <summary>
    /// Covers the transaction counter and the first PHY-health dword.
    /// </summary>
    constexpr uint32 MappedLength = PhyHealthOffset + sizeof(uint32);

    /// <summary>
    /// Defines the maximum of 100 attempts to read a consistent firmware output buffer.
    /// </summary>
    constexpr uint32 MaximumReadAttempts = 100;

    /// <summary>
    /// Defines the cache capacity of 32 supported adapter identities.
    /// </summary>
    constexpr uint32 MaximumCachedAdapters = 32;

    /// <summary>
    /// Identifies allocations that retain or borrow network-interface names.
    /// </summary>
    constexpr ULONG InterfaceNamePoolTag = 'nAWH';

    /// <summary>
    /// Retains an adapter's opaque PnP interface name.
    /// </summary>
    struct CachedAdapter
    {
        /// <summary>
        /// Identifies the PCI function represented by the interface.
        /// </summary>
        uint32 PciAddress;

        /// <summary>
        /// Owns a copied PnP interface name.
        /// </summary>
        UNICODE_STRING InterfaceName;
    };

    /// <summary>
    /// Serializes cache updates and name copies at passive IRQL.
    /// </summary>
    KMUTEX s_cacheMutex;

    /// <summary>
    /// Stores supported adapter identities discovered in the current driver session.
    /// </summary>
    CachedAdapter s_cachedAdapters[MaximumCachedAdapters] = { 0 };

    /// <summary>
    /// Counts occupied adapter-cache entries.
    /// </summary>
    uint32 s_cachedAdapterCount = 0;

    /// <summary>
    /// Copies a PnP interface name into an independently owned, terminated buffer.
    /// </summary>
    /// <param name="source">The interface name to copy.</param>
    /// <param name="destination">Receives the owned name.</param>
    /// <returns>Whether allocation and copying succeeded.</returns>
    bool TryCopyInterfaceName(const UNICODE_STRING& source, UNICODE_STRING& destination)
    {
        destination = { 0 };

        if (source.Buffer == nullptr || source.Length == 0 || source.Length > MAXUSHORT - sizeof(WCHAR))
        {
            return false;
        }

        auto buffer = static_cast<PWCHAR>(ExAllocatePoolZero(PagedPool, source.Length + sizeof(WCHAR), InterfaceNamePoolTag));

        if (buffer == nullptr)
        {
            return false;
        }

        RtlCopyMemory(buffer, source.Buffer, source.Length);

        destination.Buffer        = buffer;
        destination.Length        = source.Length;
        destination.MaximumLength = static_cast<USHORT>(source.Length + sizeof(WCHAR));

        return true;
    }

    /// <summary>
    /// Saves the current interface name for a supported PCI function.
    /// </summary>
    /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
    /// <param name="name">The interface name to retain.</param>
    void CacheAdapterName(uint32 pciAddress, const UNICODE_STRING& name)
    {
        UNICODE_STRING copy = { 0 };

        if (!TryCopyInterfaceName(name, copy))
        {
            return;
        }

        KeWaitForSingleObject(&s_cacheMutex, Executive, KernelMode, FALSE, nullptr);

        // Update an existing entry if the PCI address is already cached.
        for (uint32 index = 0; index < s_cachedAdapterCount; ++index)
        {
            auto& entry = s_cachedAdapters[index];

            if (entry.PciAddress == pciAddress)
            {
                ExFreePoolWithTag(entry.InterfaceName.Buffer, InterfaceNamePoolTag);

                entry.InterfaceName = copy;

                KeReleaseMutex(&s_cacheMutex, FALSE);

                return;
            }
        }

        // Add a new entry if there is space in the cache.
        if (s_cachedAdapterCount < MaximumCachedAdapters)
        {
            auto& entry = s_cachedAdapters[s_cachedAdapterCount++];
            entry.PciAddress = pciAddress;
            entry.InterfaceName = copy;

            copy.Buffer = nullptr;
        }

        KeReleaseMutex(&s_cacheMutex, FALSE);

        if (copy.Buffer != nullptr)
        {
            ExFreePoolWithTag(copy.Buffer, InterfaceNamePoolTag);
        }
    }

    /// <summary>
    /// Borrows a cached adapter identity.
    /// </summary>
    /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
    /// <param name="name">Receives an owned copy of the cached interface name.</param>
    /// <returns>Whether the adapter had a cached interface name.</returns>
    bool TryGetCachedAdapterName(uint32 pciAddress, UNICODE_STRING& name)
    {
        name = { 0 };

        KeWaitForSingleObject(&s_cacheMutex, Executive, KernelMode, FALSE, nullptr);

        bool found = false;

        for (uint32 index = 0; index < s_cachedAdapterCount; ++index)
        {
            if (s_cachedAdapters[index].PciAddress == pciAddress)
            {
                found = TryCopyInterfaceName(s_cachedAdapters[index].InterfaceName, name);
                break;
            }
        }

        KeReleaseMutex(&s_cacheMutex, FALSE);

        return found;
    }

    /// <summary>
    /// Removes a stale cached interface only if it still matches the caller's copy.
    /// </summary>
    /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
    /// <param name="name">The stale interface name.</param>
    void RemoveCachedAdapterName(uint32 pciAddress, const UNICODE_STRING& name)
    {
        KeWaitForSingleObject(&s_cacheMutex, Executive, KernelMode, FALSE, nullptr);

        // Remove the entry only if the callers copy still matches the cached name.
        for (uint32 index = 0; index < s_cachedAdapterCount; ++index)
        {
            auto& entry = s_cachedAdapters[index];

            if (entry.PciAddress == pciAddress && RtlEqualUnicodeString(&entry.InterfaceName, &name, FALSE))
            {
                ExFreePoolWithTag(entry.InterfaceName.Buffer, InterfaceNamePoolTag);

                s_cachedAdapters[index] = s_cachedAdapters[--s_cachedAdapterCount];
                s_cachedAdapters[s_cachedAdapterCount] = { 0 };
                break;
            }
        }

        KeReleaseMutex(&s_cacheMutex, FALSE);
    }

    /// <summary>
    /// Returns whether a device ID uses the Atlantic-2 firmware layout.
    /// </summary>
    /// <param name="deviceID">The PCI device identifier.</param>
    /// <returns>Whether the firmware layout is supported.</returns>
    bool IsAtlantic2Device(uint16 deviceID)
    {
        switch (deviceID)
        {
            case 0x00C0: // AQC113 development device
            case 0x04C0: // AQC113
            case 0x11C0: // AQC116C
            case 0x12C0: // AQC115C
            case 0x14C0: // AQC113C
            case 0x34C0: // AQC113CA
            case 0x93C0: // AQC114CS
            case 0x94C0: // AQC113CS
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Reads and validates the PCI identity and BAR0 of one network function.
    /// </summary>
    /// <param name="pciAddress">The packed PCI bus/device/function address.</param>
    /// <param name="deviceID">Receives the supported Atlantic-2 device ID.</param>
    /// <param name="rawBar">Receives the bus-relative BAR0 base.</param>
    /// <returns>Whether the PCI function is a ready Atlantic-2 adapter.</returns>
    bool TryResolveAdapter(uint32 pciAddress, uint16& deviceID, uint64& rawBar)
    {
        uint32 identity      = 0;
        uint32 classRevision = 0;
        uint16 command       = 0;
        uint32 barLow        = 0;

        // Validate the PCI function as a supported Atlantic-2 network adapter with a memory BAR0.
        if (!NT_SUCCESS(Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, identity))
         || static_cast<uint16>(identity) != AquantiaVendorID
         || !IsAtlantic2Device(static_cast<uint16>(identity >> 16))
         || !NT_SUCCESS(Device::ReadPciConfigUInt32(pciAddress, PciClassIdentifiers::ClassRevisionOffset, classRevision))
         || static_cast<uint8>(classRevision >> 24) != NetworkBaseClass
         || static_cast<uint8>(classRevision >> 16) != EthernetSubclass
         || !NT_SUCCESS(Device::ReadPciConfigUInt16(pciAddress, PciCommandOffset, command))
         || (command & PciMemoryDecodeEnabled) == 0
         || !NT_SUCCESS(Device::ReadPciConfigUInt32(pciAddress, PciBar0LowOffset, barLow))
         || (barLow & PciBarIoSpace) != 0)
        {
            return false;
        }

        rawBar = barLow & PciBarAddressMask;

        // Handle 64-bit BAR0.
        if ((barLow & PciBarTypeMask) == PciBarType64)
        {
            uint32 barHigh = 0;

            if (!NT_SUCCESS(Device::ReadPciConfigUInt32(pciAddress, PciBar0HighOffset, barHigh)))
            {
                return false;
            }

            rawBar |= static_cast<uint64>(barHigh) << 32;
        }
        else if ((barLow & PciBarTypeMask) != 0)
        {
            return false;
        }

        deviceID = static_cast<uint16>(identity >> 16);

        return rawBar != 0;
    }

    /// <summary>
    /// Opens and validates one supported network adapter from its PnP interface name.
    /// </summary>
    /// <param name="name">The PnP interface name.</param>
    /// <param name="file">Receives a referenced file object.</param>
    /// <param name="physical">Receives a referenced physical device object.</param>
    /// <param name="pciAddress">Receives the packed PCI address.</param>
    /// <param name="deviceID">Receives the supported PCI device identifier.</param>
    /// <param name="rawBar">Receives the bus-relative BAR0 base.</param>
    /// <returns>Whether the interface still represents a supported adapter.</returns>
    bool TryOpenAdapter(
        UNICODE_STRING& name,
        PFILE_OBJECT& file,
        PDEVICE_OBJECT& physical,
        uint32& pciAddress,
        uint16& deviceID,
        uint64& rawBar)
    {
        file     = nullptr;
        physical = nullptr;

        PDEVICE_OBJECT device = nullptr;

        // Open the device interface to obtain the physical device object for the network PDO.
        if (!NT_SUCCESS(IoGetDeviceObjectPointer(&name, FILE_READ_ATTRIBUTES, &file, &device)))
        {
            return false;
        }

        // Resolve the physical device object for the network PDO to query its allocated resources.
        physical = IoGetDeviceAttachmentBaseRef(device);

        ULONG bus      = 0;
        ULONG address  = 0;
        ULONG returned = 0;

        // Validate the physical device object, query its PCI bus number and address to resolve the PCI function.
        if (physical != nullptr
         && NT_SUCCESS(IoGetDeviceProperty(physical, DevicePropertyBusNumber, sizeof(bus), &bus, &returned))
         && returned == sizeof(bus)
         && NT_SUCCESS(IoGetDeviceProperty(physical, DevicePropertyAddress, sizeof(address), &address, &returned))
         && returned == sizeof(address)
         && bus <= 0xFF
         && (address >> 16) < DeviceCount
         && (address & 0xFFFF) < FunctionCount)
        {
            pciAddress = PciBusDevFunc(bus, address >> 16, address & 0xFFFF);

            if (TryResolveAdapter(pciAddress, deviceID, rawBar))
            {
                return true;
            }
        }

        if (physical != nullptr)
        {
            ObDereferenceObject(physical);
            physical = nullptr;
        }

        ObDereferenceObject(file);
        file = nullptr;

        return false;
    }

    /// <summary>
    /// Expands a PnP memory-resource descriptor length to bytes.
    /// </summary>
    /// <param name="descriptor">The resource descriptor.</param>
    /// <returns>The length in bytes.</returns>
    uint64 GetMemoryLength(const CM_PARTIAL_RESOURCE_DESCRIPTOR& descriptor)
    {
        switch (descriptor.Flags & CM_RESOURCE_MEMORY_LARGE)
        {
            case CM_RESOURCE_MEMORY_LARGE_40:
                return static_cast<uint64>(descriptor.u.Memory40.Length40) << 8;
            case CM_RESOURCE_MEMORY_LARGE_48:
                return static_cast<uint64>(descriptor.u.Memory48.Length48) << 16;
            case CM_RESOURCE_MEMORY_LARGE_64:
                return static_cast<uint64>(descriptor.u.Memory64.Length64) << 32;
            default:
                return descriptor.u.Memory.Length;
        }
    }

    /// <summary>
    /// Finds BAR0 while checking each PnP resource descriptor against the supplied buffer length.
    /// </summary>
    /// <param name="resources">The resource-list buffer.</param>
    /// <param name="length">The buffer length.</param>
    /// <param name="rawBar">The PCI BAR0 base to match.</param>
    /// <param name="translatedBar">Receives the system-translated BAR0 start.</param>
    /// <returns>Whether a sufficiently large memory resource was found.</returns>
    bool TryFindBar0(void* resources, ULONG length, uint64 rawBar, PHYSICAL_ADDRESS& translatedBar)
    {
        const auto listHeader       = FIELD_OFFSET(CM_RESOURCE_LIST, List);
        const auto descriptorHeader = FIELD_OFFSET(CM_FULL_RESOURCE_DESCRIPTOR, PartialResourceList.PartialDescriptors);

        if (resources == nullptr || length < listHeader)
        {
            return false;
        }

        const auto end     = static_cast<const uint8*>(resources) + length;
        auto       current = static_cast<const uint8*>(resources) + listHeader;
        const auto list    = static_cast<const CM_RESOURCE_LIST*>(resources);

        // Iterate all full descriptors in the resource list.
        for (ULONG fullIndex = 0; fullIndex < list->Count; ++fullIndex)
        {
            // Validate that the full descriptor fits in the remaining buffer.
            if (current > end || static_cast<size_t>(end - current) < descriptorHeader)
            {
                return false;
            }

            const auto  full      = reinterpret_cast<const CM_FULL_RESOURCE_DESCRIPTOR*>(current);
            const ULONG count     = full->PartialResourceList.Count;
            const auto  remaining = static_cast<size_t>(end - current) - descriptorHeader;

            // Validate that the partial-descriptor array fits in the remaining buffer.
            if (count > remaining / sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR))
            {
                return false;
            }

            // Iterate all partial descriptors in the full descriptor.
            for (ULONG index = 0; index < count; ++index)
            {
                const auto& descriptor = full->PartialResourceList.PartialDescriptors[index];

                // Validate that the partial descriptor is a memory resource that matches the requested BAR0.
                if (descriptor.Type == CmResourceTypeMemory
                 && static_cast<uint64>(descriptor.u.Memory.Start.QuadPart) == rawBar
                 && GetMemoryLength(descriptor) >= static_cast<uint64>(FirmwareOutputOffset) + MappedLength)
                {
                    translatedBar = descriptor.u.Memory.Start;

                    return translatedBar.QuadPart > 0;
                }
            }

            current += descriptorHeader + static_cast<size_t>(count) * sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR);
        }

        return false;
    }

    /// <summary>
    /// Resolves a network PDO's allocated BAR0 resource and reads its stable firmware temperature.
    /// </summary>
    /// <param name="physicalDevice">The network adapter's physical device object.</param>
    /// <param name="rawBar">The validated PCI BAR0 address.</param>
    /// <param name="temperature">Receives the signed Celsius temperature.</param>
    /// <returns>Whether a stable and plausible value was read.</returns>
    bool TryReadTemperature(PDEVICE_OBJECT physicalDevice, uint64 rawBar, int32& temperature)
    {
        ULONG length = 0;

        // Query the required buffer length for the allocated resource list.
        const auto query = IoGetDeviceProperty(physicalDevice, DevicePropertyAllocatedResources, 0, nullptr, &length);

        if (query != STATUS_BUFFER_TOO_SMALL || length == 0)
        {
            return false;
        }

        auto resources = ExAllocatePoolZero(PagedPool, length, ResourcePoolTag);

        if (resources == nullptr)
        {
            return false;
        }

        // Query the allocated resource list for the network PDO.
        const auto status = IoGetDeviceProperty(physicalDevice, DevicePropertyAllocatedResources, length, resources, &length);

        PHYSICAL_ADDRESS translatedBar = { 0 };

        const bool found = NT_SUCCESS(status) && TryFindBar0(resources, length, rawBar, translatedBar);

        ExFreePoolWithTag(resources, ResourcePoolTag);

        // Validate that the translated BAR0 is large enough to contain the firmware output window.
        if (!found || translatedBar.QuadPart > MAXLONGLONG - FirmwareOutputOffset)
        {
            return false;
        }

        PHYSICAL_ADDRESS firmware = { 0 };
        firmware.QuadPart = translatedBar.QuadPart + FirmwareOutputOffset;

        // Map the firmware output window into non-cached virtual memory.
        auto mapping = MmMapIoSpace(firmware, MappedLength, MmNonCached);

        if (mapping == nullptr)
        {
            return false;
        }

        auto base = static_cast<volatile ULONG*>(mapping);
        bool valid = false;

        // A2 publishes two matching 16-bit counters around each completed output-buffer transaction.
        for (uint32 attempt = 0; attempt < MaximumReadAttempts; ++attempt)
        {
            const uint32 before = READ_REGISTER_ULONG(base);

            if (static_cast<uint16>(before) != static_cast<uint16>(before >> 16))
            {
                KeStallExecutionProcessor(10);
                continue;
            }

            // Read the PHY health dword after a stable transaction counter.
            const uint32 health = READ_REGISTER_ULONG(base + PhyHealthOffset / sizeof(uint32));
            const uint32 after  = READ_REGISTER_ULONG(base);

            if (static_cast<uint16>(after ) != static_cast<uint16>(after >> 16)
             || static_cast<uint16>(before) != static_cast<uint16>(after))
            {
                continue;
            }

            // Validate that the PHY health indicates a valid temperature and convert to signed Celsius.
            const int32 value = static_cast<int8>((health >> 8) & 0xFF);

            if ((health & 0x01) != 0 && (health & 0x02) == 0 && value >= -40 && value <= 125)
            {
                temperature = value;

                valid = true;
            }

            break;
        }

        MmUnmapIoSpace(mapping, MappedLength);

        return valid;
    }

    /// <summary>
    /// Reads a validated adapter and populates the shared response packet.
    /// </summary>
    /// <param name="physical">The referenced physical device object.</param>
    /// <param name="rawBar">The validated bus-relative BAR0 base.</param>
    /// <param name="pciAddress">The packed PCI bus, device and function address.</param>
    /// <param name="deviceID">The supported PCI device identifier.</param>
    /// <param name="packet">Receives the completed response.</param>
    /// <param name="information">Receives the completed response size.</param>
    /// <returns>The native read result.</returns>
    NTSTATUS ReadAdapterTemperature(
        PDEVICE_OBJECT physical,
        uint64 rawBar,
        uint32 pciAddress,
        uint16 deviceID,
        AquantiaThermalPacket& packet,
        uint64& information)
    {
        int32 temperature = 0;

        if (!TryReadTemperature(physical, rawBar, temperature))
        {
            return STATUS_DEVICE_NOT_READY;
        }

        packet.PciAddress         = pciAddress;
        packet.DeviceID           = deviceID;
        packet.TemperatureCelsius = temperature;

        information = sizeof(AquantiaThermalPacket);

        return STATUS_SUCCESS;
    }
}

/// <inheritdoc/>
void AquantiaThermalAccess::Initialize()
{
    KeInitializeMutex(&s_cacheMutex, 0);
}

/// <inheritdoc/>
void AquantiaThermalAccess::Cleanup()
{
    KeWaitForSingleObject(&s_cacheMutex, Executive, KernelMode, FALSE, nullptr);

    // Free all cached interface names and clear the cache.
    for (uint32 index = 0; index < s_cachedAdapterCount; ++index)
    {
        ExFreePoolWithTag(s_cachedAdapters[index].InterfaceName.Buffer, InterfaceNamePoolTag);

        s_cachedAdapters[index] = { 0 };
    }

    s_cachedAdapterCount = 0;

    KeReleaseMutex(&s_cacheMutex, FALSE);
}

/// <inheritdoc/>
NTSTATUS AquantiaThermalAccess::HandleTemperatureReadIoctl(
    PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    information = 0;

    const auto access = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(access))
    {
        return access;
    }

    if (KeGetCurrentIrql() != PASSIVE_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    // Validate the shared input/output packet.
    if (buffer == nullptr || inputLength < sizeof(AquantiaThermalPacket) || outputLength < sizeof(AquantiaThermalPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    auto packet = static_cast<AquantiaThermalPacket*>(buffer);

    // Validate the packet layout and the requested selection mode.
    if (packet->Size != sizeof(AquantiaThermalPacket)
     || packet->Version != PacketVersion
     || (packet->Index != AquantiaThermalPacket::PciAddressLookupIndex && packet->Index >= MaximumCachedAdapters))
    {
        return STATUS_INVALID_PARAMETER;
    }

    const uint32 requestedIndex      = packet->Index;
    const uint32 requestedPciAddress = packet->PciAddress;
    const bool   lookupByPciAddress  = requestedIndex == AquantiaThermalPacket::PciAddressLookupIndex;

    // Attempt to reuse a cached interface name for the requested PCI function.
    if (lookupByPciAddress)
    {
        UNICODE_STRING cachedName = { 0 };

        if (TryGetCachedAdapterName(requestedPciAddress, cachedName))
        {
            PFILE_OBJECT   file     = nullptr;
            PDEVICE_OBJECT physical = nullptr;

            uint32 pciAddress = 0;
            uint16 deviceID   = 0;
            uint64 rawBar     = 0;

            const bool valid = TryOpenAdapter(cachedName, file, physical, pciAddress, deviceID, rawBar);

            if (valid && pciAddress == requestedPciAddress)
            {
                const auto status = ReadAdapterTemperature(
                    physical, rawBar, pciAddress, deviceID, *packet, information);

                ObDereferenceObject(physical);
                ObDereferenceObject(file);

                if (cachedName.Buffer != nullptr)
                {
                    ExFreePoolWithTag(cachedName.Buffer, InterfaceNamePoolTag);
                }

                return status;
            }

            if (valid)
            {
                ObDereferenceObject(physical);
                ObDereferenceObject(file);
            }

            // The interface disappeared or now identifies another adapter; rediscover before reusing this slot.
            RemoveCachedAdapterName(requestedPciAddress, cachedName);

            if (cachedName.Buffer != nullptr)
            {
                ExFreePoolWithTag(cachedName.Buffer, InterfaceNamePoolTag);
            }
        }
    }

    PWSTR interfaces = nullptr;

    // Enumerate all network adapter PnP device interfaces.
    auto status = IoGetDeviceInterfaces(&NetworkDeviceInterfaceGuid, nullptr, 0, &interfaces);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = STATUS_NOT_FOUND;
    uint32 supportedIndex = 0;

    // Iterate network interfaces for indexed discovery or recovery from a stale cached identity.
    for (PWSTR current = interfaces; current != nullptr && *current != L'\0';)
    {
        UNICODE_STRING name = { 0 };
        RtlInitUnicodeString(&name, current);
        current += name.Length / sizeof(wchar_t) + 1;

        PFILE_OBJECT   file     = nullptr;
        PDEVICE_OBJECT physical = nullptr;

        uint32 pciAddress = 0;
        uint16 deviceID   = 0;
        uint64 rawBar     = 0;

        if (!TryOpenAdapter(name, file, physical, pciAddress, deviceID, rawBar))
        {
            continue;
        }

        CacheAdapterName(pciAddress, name);

        const bool selected = lookupByPciAddress
                            ? pciAddress == requestedPciAddress
                            : supportedIndex++ == requestedIndex;

        if (selected)
        {
            status = ReadAdapterTemperature(
                physical, rawBar, pciAddress, deviceID, *packet, information);

            ObDereferenceObject(physical);
            ObDereferenceObject(file);
            break;
        }

        ObDereferenceObject(physical);
        ObDereferenceObject(file);
    }

    if (interfaces != nullptr)
    {
        ExFreePool(interfaces);
    }

    return status;
}
