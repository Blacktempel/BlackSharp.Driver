// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

/**
 * ExecuteEmbeddedControllerCommand - Reads an ACPI EC register or writes an allowlisted fan command.
 * @packet: Versioned request for a detected ACPI EC entry. Receives the register value for a successful read.
 *
 * Return: Zero on success or a negative errno on validation, policy or transport failure.
 */
int ExecuteEmbeddedControllerCommand(struct blacksharp_ec_command* packet)
{
#if IS_ENABLED(CONFIG_ACPI_EC)
    const struct blacksharp_mainboard_chip_info* chip;
    u8 value;
    int result;

    // Check the packet layout, operation, and write index.
    if (packet->size != sizeof(*packet) || packet->version != BLACKSHARP_HW_ABI_VERSION || packet->reserved
        || packet->operation > BLACKSHARP_REGISTER_WRITE
        || (packet->operation == BLACKSHARP_REGISTER_WRITE && packet->index))
    {
        return -EINVAL;
    }

    if (packet->operation == BLACKSHARP_REGISTER_READ && packet->command != BLACKSHARP_ACPI_EC_READ_COMMAND)
    {
        return -EOPNOTSUPP;
    }

    // Keep the snapshot index and selected ACPI EC identity stable for the complete transaction.
    mutex_lock(&s_superIoMutex);
    if (packet->chip_index >= s_chipCount)
    {
        result = -ENOENT;
        goto out;
    }

    chip = &s_chips[packet->chip_index];
    if (chip->vendor != BLACKSHARP_VENDOR_ACPI_EC || chip->access_kind != BLACKSHARP_ACCESS_ACPI_EC)
    {
        result = -EOPNOTSUPP;
        goto out;
    }

    if (packet->operation == BLACKSHARP_REGISTER_WRITE)
    {
        enum blacksharp_ec_fan_profile profile = BlackSharpEcResolveFanProfile(
            dmi_get_system_info(DMI_BOARD_VENDOR), dmi_get_system_info(DMI_BOARD_NAME));

        if (!READ_ONCE(s_allowWrites) || !BlackSharpEcIsFanWriteAllowed(profile, packet->command, packet->value))
        {
            result = -EACCES;
            goto out;
        }

        result = ec_transaction(packet->command, &packet->value, 1, NULL, 0);
    }
    else
    {
        result = ec_read(packet->index, &value);

        if (!result)
        {
            packet->value = value;
        }
    }

out:
    mutex_unlock(&s_superIoMutex);

    return result;
#else
    return -EOPNOTSUPP;
#endif
}

/** IsWidthSupported - Tests whether a scalar MMIO width has a matching kernel accessor. */
static bool IsWidthSupported(u8 width)
{
    return width == 1 || width == 2 || width == 4 || width == 8;
}

/** IsCommonFanOffset - Applies the Intel common-fan register allowlist. */
static bool IsCommonFanOffset(u32 offset)
{
    return offset == 0x000C0A || offset == 0x000C0C || offset == 0x000C10 || offset == 0x000C12 || offset == 0x000C14;
}

/** IsAmdFanOffset - Applies the AMD embedded-controller fan-register allowlist. */
static bool IsAmdFanOffset(u32 offset)
{
    return offset == 0x010C0A || offset == 0x010C0C || offset == 0x010C10 || offset == 0x010C12 || offset == 0x010C14
        || offset == 0x010C16;
}

/** IsIntelFirmwareOffset - Applies the byte-granular Intel firmware-window allowlist. */
static bool IsIntelFirmwareOffset(u32 offset, u8 width)
{
    if (width != 1)
    {
        return false;
    }

    return (offset >= 0x400 && offset < 0x442) || (offset >= 0x502 && offset < 0x507)
        || (offset >= 0x508 && offset < 0x50A) || (offset >= 0x510 && offset < 0x51A);
}

/** GetLpcDevice - Resolves and validates the fixed LPC PCI function used by an MMIO mechanism. */
static int GetLpcDevice(
    const struct blacksharp_ec_mmio_read* packet,
    u16 vendor,
    u8 device,
    u8 function,
    struct pci_dev** result)
{
    struct pci_dev* pciDevice;

    // Current mechanisms are documented only for segment and bus zero with exact device/function coordinates.
    if (packet->segment || packet->bus || packet->device != device || packet->function != function)
    {
        return -EOPNOTSUPP;
    }

    pciDevice = pci_get_domain_bus_and_slot(packet->segment, packet->bus, PCI_DEVFN(packet->device, packet->function));

    if (!pciDevice)
    {
        return -ENODEV;
    }

    // Verify both vendor and ISA-bridge class before interpreting vendor-specific configuration offsets.
    if (pciDevice->vendor != vendor || (pciDevice->class >> 8) != PCI_CLASS_BRIDGE_ISA)
    {
        pci_dev_put(pciDevice);

        return -EOPNOTSUPP;
    }

    *result = pciDevice;

    return 0;
}

/** ReadMmioValue - Maps and reads one validated scalar from physical MMIO. */
static int ReadMmioValue(phys_addr_t address, u8 width, u64* value)
{
    void __iomem* mapping;
    int intersection;

    // Never map an address that overlaps system RAM, even when a malformed firmware BAR points there.
    intersection = region_intersects(address, width, IORESOURCE_SYSTEM_RAM, IORES_DESC_NONE);

    if (intersection != REGION_DISJOINT)
    {
        return -EACCES;
    }

    mapping = ioremap(address, width);

    if (!mapping)
    {
        return -ENOMEM;
    }

    // Use the width-specific MMIO accessor so ordering and architecture rules are supplied by the kernel.
    switch (width)
    {
        case 1:
        {
            *value = readb(mapping);
        } break;
        case 2:
        {
            *value = readw(mapping);
        } break;
        case 4:
        {
            *value = readl(mapping);
        } break;
#ifdef CONFIG_64BIT
        case 8:
        {
            *value = readq(mapping);
        } break;
#endif
        default:
        {
            iounmap(mapping);

            return -EINVAL;
        }
    }

    iounmap(mapping);

    return 0;
}

/** ResolveIntelBar - Reads and validates an enabled Intel EC BAR from LPC PCI configuration space. */
static int ResolveIntelBar(
    const struct blacksharp_ec_mmio_read* packet,
    u32 configurationOffset,
    u64* base,
    u32* length)
{
    struct pci_dev* pciDevice;
    u32 raw;
    int result;

    result = GetLpcDevice(packet, INTEL_VENDOR_ID, INTEL_LPC_DEVICE, 0, &pciDevice);

    if (result)
    {
        return result;
    }

    result = pci_read_config_dword(pciDevice, configurationOffset, &raw);

    pci_dev_put(pciDevice);

    if (result)
    {
        return -EIO;
    }

    // Bit zero is the enable flag; zero and all-ones values represent absent configuration space.
    if (!raw || raw == 0xFFFFFFFFU || !(raw & 1))
    {
        return -EOPNOTSUPP;
    }

    *base = raw & 0xFFFF0000ULL;
    *length = INTEL_MMIO_LENGTH;

    return *base ? 0 : -EOPNOTSUPP;
}

/** ResolveAmdRange - Resolves the enabled AMD EC base/limit pair from LPC PCI configuration space. */
static int ResolveAmdRange(const struct blacksharp_ec_mmio_read* packet, u64* base, u32* length)
{
    struct pci_dev* pciDevice;
    u32 control;
    u16 low;
    u16 high;
    int result;

    result = GetLpcDevice(packet, AMD_VENDOR_ID, AMD_LPC_DEVICE, AMD_LPC_FUNCTION, &pciDevice);

    if (result)
    {
        return result;
    }

    if (pci_read_config_dword(pciDevice, AMD_EC_CONTROL_OFFSET, &control)
     || pci_read_config_word(pciDevice, AMD_EC_BASE_LOW_OFFSET, &low)
     || pci_read_config_word(pciDevice, AMD_EC_BASE_HIGH_OFFSET, &high))
    {
        pci_dev_put(pciDevice);

        return -EIO;
    }

    pci_dev_put(pciDevice);

    // Base and limit are expressed in 64 KiB units and are usable only while the EC decode bit is enabled.
    if (!(control & AMD_EC_ENABLE) || !low || !high || high <= low)
    {
        return -EOPNOTSUPP;
    }

    *base = (u64)low << 16;
    *length = (u32)(high - low) << 16;

    return 0;
}

/** ReadIntelIndexed - Reads the single allowlisted CS1/GIR1 value through its index/data I/O pair. */
static int ReadIntelIndexed(const struct blacksharp_ec_mmio_read* packet, u64* value, u64* base, u32* length)
{
    struct pci_dev* pciDevice;
    struct resource* region;
    u16 raw;
    u32 port;
    int result;

    if (packet->width != 1 || packet->register_offset != 0x1830)
    {
        return -EACCES;
    }

    result = GetLpcDevice(packet, INTEL_VENDOR_ID, INTEL_LPC_DEVICE, 0, &pciDevice);

    if (result)
    {
        return result;
    }

    result = pci_read_config_word(pciDevice, INTEL_CS1_GIR1_OFFSET, &raw);
    pci_dev_put(pciDevice);

    if (result)
    {
        return -EIO;
    }

    // The PCI word supplies the aligned window base; the controller's index pair starts at offset 0x18.
    port = (raw & 0xFFFCU) + 0x18U;
    if (!raw || raw == 0xFFFFU || port > 0xFFFE)
    {
        return -EOPNOTSUPP;
    }

    region = request_muxed_region((u16)port, 2, "blacksharp_hw");
    if (!region)
    {
        return -EBUSY;
    }

    // Only index 0x30 is exposed by this ABI path.
    outb(0x30, (u16)port);

    *value = inb((u16)port + 1);
    release_region((u16)port, 2);

    *base = port;
    *length = 2;

    return 0;
}

/** IsIteH2RamSupportedID - Tests the complete allowlist of ITE H2RAM-capable controllers. */
static bool IsIteH2RamSupportedID(u16 chipID)
{
    return IsIteH2RamInitialID(chipID) || chipID == 0x5570 || chipID == 0x5571;
}

/** GetIteH2RamBase - Decodes the H2RAM physical base from model-specific configuration fields. */
static u64 GetIteH2RamBase(u16 chipID, u8 highRegister, u8 middle, u8 selector)
{
    u32 high = highRegister & 0xF0;
    u32 upper;

    // The selector's low nibble extends the address differently across the supported ITE generations.
    selector &= 0x0F;
    if (chipID == 0x8695)
    {
        upper = ((selector + 0xF0) << 8) + middle;
    }
    else if (chipID == 0x5570 || chipID == 0x5571)
    {
        upper = (((selector & 1) + 0xFE) << 8) + middle;
    }
    else
    {
        upper = 0xFF00 + middle;
    }

    return (u64)(((upper << 8) + high) << 8);
}

/** Size in bytes of the MMIO window encoded in the ITE H2RAM logical device. */
#define ITE_H2RAM_MMIO_LENGTH 0x1000U

/** Fixed controller state offset inside the secondary Gigabyte ITE H2RAM window. */
#define GIGABYTE_ITE_CONTROLLER_OFFSET 0x947U

/**
 * ResolveIteH2RamAtPort - Reads the H2RAM window programmed on one ITE configuration port.
 * @port: Configuration index port to probe.
 * @base: Receives the decoded H2RAM base.
 * @resolvedChipID: Receives the verified ITE chip identifier.
 * @enabled: Optionally receives the enable state of the H2RAM logical device.
 *
 * Return: Zero on success or a negative errno if the window cannot be resolved.
 */
static int ResolveIteH2RamAtPort(u16 port, u64* base, u16* resolvedChipID, bool* enabled)
{
    struct resource* region;
    u16 chipID;
    u8 previousLogicalDevice;
    u8 high;
    u8 middle;
    u8 selector;
    bool entered = false;
    int result = -EOPNOTSUPP;

    region = request_muxed_region(port, 2, "blacksharp_hw");
    if (!region)
    {
        return -EBUSY;
    }

    // Some supported chips expose their ID immediately. Other chips use the legacy ITE entry sequence.
    chipID = ReadConfigurationWord(port, NUVOTON_DEVICE_ID_HIGH);
    if (!IsIteH2RamInitialID(chipID))
    {
        EnterIteConfiguration(port, 0x8701, false);
        entered = true;
        chipID = ReadConfigurationWord(port, NUVOTON_DEVICE_ID_HIGH);
    }

    if (!IsIteH2RamSupportedID(chipID))
    {
        goto release;
    }

    // Select H2RAM temporarily to read its address fields and optional activation state.
    previousLogicalDevice = ReadConfiguration(port, SIO_LDN_SELECT);
    WriteConfiguration(port, SIO_LDN_SELECT, 0x0F);

    if (enabled != NULL)
    {
        const u8 activation = ReadConfiguration(port, SIO_LDN_ACTIVATE);

        *enabled = activation != 0xFF && (activation & BIT(0)) != 0;
    }

    high     = ReadConfiguration(port, 0xF5);
    middle   = ReadConfiguration(port, 0xF6);
    selector = ReadConfiguration(port, 0xFC);

    WriteConfiguration(port, SIO_LDN_SELECT, previousLogicalDevice);

    *base = GetIteH2RamBase(chipID, high, middle, selector);
    if (*base)
    {
        *resolvedChipID = chipID;
        result = 0;
    }

release:
    if (entered)
    {
        ExitIteConfiguration(port);
    }

    release_region(port, 2);

    return result;
}

/** ResolveIteH2Ram - Probes the two standard ITE ports for a supported H2RAM window. */
static int ResolveIteH2Ram(u64* base, u32* length)
{
    u16 chipID;

    if (ResolveIteH2RamAtPort(0x2E, base, &chipID, NULL)
     && ResolveIteH2RamAtPort(0x4E, base, &chipID, NULL))
    {
        return -EOPNOTSUPP;
    }

    *length = ITE_H2RAM_MMIO_LENGTH;

    return 0;
}

/** Intel LPC BIOS Decode Enable register offset. */
#define GIGABYTE_INTEL_BIOS_DECODE_OFFSET 0xD8

/** AMD LPC first packed ROM base and limit register offset. */
#define GIGABYTE_AMD_ROM_RANGE1_OFFSET 0x68

/** AMD LPC second packed ROM base and limit register offset. */
#define GIGABYTE_AMD_ROM_RANGE2_OFFSET 0x6C

/**
 * IsGigabyteIntelBiosDecodeClear - Checks the fixed BIOS decode covering the H2RAM window.
 * @bridge: The validated Intel LPC device coordinates.
 * @base: The ITE H2RAM base address.
 *
 * Return: Whether the matching fixed BIOS decode is disabled.
 */
static bool IsGigabyteIntelBiosDecodeClear(const struct blacksharp_ec_mmio_read* bridge, u64 base)
{
    struct pci_dev* device;
    u16 decode;
    unsigned int bit;
    int result;

    // The two upper BIOS mirrors each occupy eight 512 KiB ranges. The lower mirrors use four 1 MiB ranges.
    if (base >= 0xFF800000ULL)
    {
        bit = (unsigned int)(8 + ((base >> 19) & 7));
    }
    else if (base >= 0xFF000000ULL)
    {
        bit = (unsigned int)((base >> 20) & 3);
    }
    else
    {
        return false;
    }

    // Reject the top fixed BIOS ranges, which can have a hardwired enable.
    if (bit == 15 || GetLpcDevice(bridge, INTEL_VENDOR_ID, INTEL_LPC_DEVICE, 0, &device))
    {
        return false;
    }

    result = pci_read_config_word(device, GIGABYTE_INTEL_BIOS_DECODE_OFFSET, &decode);
    pci_dev_put(device);

    return !result && !(decode & BIT(bit));
}

/**
 * IsGigabyteAmdRomDecodeClear - Checks for overlap with either AMD LPC ROM aperture.
 * @bridge: The validated AMD LPC device coordinates.
 * @base: The ITE H2RAM base address.
 *
 * Return: Whether the H2RAM window falls outside both programmed ROM ranges.
 */
static bool IsGigabyteAmdRomDecodeClear(const struct blacksharp_ec_mmio_read* bridge, u64 base)
{
    struct pci_dev* device;
    const u32 targetBlock = (u32)(base >> 16);

    u32 romRange1 = 0;
    u32 romRange2 = 0;

    int result;

    if (GetLpcDevice(bridge, AMD_VENDOR_ID, AMD_LPC_DEVICE, AMD_LPC_FUNCTION, &device))
    {
        return false;
    }

    result = pci_read_config_dword(device, GIGABYTE_AMD_ROM_RANGE1_OFFSET, &romRange1);
    if (!result)
    {
        result = pci_read_config_dword(device, GIGABYTE_AMD_ROM_RANGE2_OFFSET, &romRange2);
    }

    pci_dev_put(device);

    // Some ROM straps override the enable bits. Compare the programmed 64 KiB base and limit fields.
    return !result
        && !(targetBlock >= (romRange1 & 0xFFFF) && targetBlock <= (romRange1 >> 16))
        && !(targetBlock >= (romRange2 & 0xFFFF) && targetBlock <= (romRange2 >> 16));
}

/**
 * IsGigabyteIteH2RamDecoded - Checks whether an enabled LPC range covers the H2RAM window.
 * @base: The physical base programmed in the ITE controller.
 *
 * Return: Whether the firmware-programmed range covers the entire H2RAM window.
 */
static bool IsGigabyteIteH2RamDecoded(u64 base)
{
    struct blacksharp_ec_mmio_read bridge = { .device = INTEL_LPC_DEVICE };
    u64 decodedBase;
    u32 decodedLength;
    bool intel;

    // Use the existing firmware decode. The LPC helpers also validate the bridge identity and class.
    intel = ResolveIntelBar(&bridge, INTEL_FIRMWARE_BAR_OFFSET, &decodedBase, &decodedLength) == 0;
    if (!intel)
    {
        bridge.device   = AMD_LPC_DEVICE;
        bridge.function = AMD_LPC_FUNCTION;

        if (ResolveAmdRange(&bridge, &decodedBase, &decodedLength))
        {
            return false;
        }
    }

    if (decodedLength < ITE_H2RAM_MMIO_LENGTH
     || base < decodedBase || base - decodedBase > decodedLength - ITE_H2RAM_MMIO_LENGTH)
    {
        return false;
    }

    return intel ? IsGigabyteIntelBiosDecodeClear(&bridge, base) : IsGigabyteAmdRomDecodeClear(&bridge, base);
}

/**
 * AccessGigabyteIteControllerByte - Reads or writes the fixed Gigabyte ITE controller byte.
 * @base: The prior H2RAM base or zero on first read. Receives the validated base on success.
 * @chipID: The prior ITE chip ID or zero on first read. Receives the live ID on success.
 * @value: Supplies the write value or receives the read value.
 * @write: Selects a write to a previously resolved controller.
 *
 * Return: Zero on success or a negative errno on resolution, policy, or access failure.
 */
static int AccessGigabyteIteControllerByte(u64* base, u16* chipID, u8* value, bool write)
{
    const char* vendor = dmi_get_system_info(DMI_BOARD_VENDOR);
    void __iomem* mapping;
    u64 address;
    u64 liveBase;
    u16 liveChipID;
    bool enabled;
    u8 readback;
    int result;

    if (!AsciiEquals(vendor, "Gigabyte") && !AsciiEquals(vendor, "Gigabyte Technology Co., Ltd."))
    {
        return -EOPNOTSUPP;
    }

    result = ResolveIteH2RamAtPort(0x4E, &liveBase, &liveChipID, &enabled);
    if (result)
    {
        return result;
    }

    if (!enabled || !IsIteH2RamInitialID(liveChipID))
    {
        return -EOPNOTSUPP;
    }

    // A session may restore only the same controller and window that supplied its original byte.
    if ((write || *base || *chipID) && (*base != liveBase || *chipID != liveChipID))
    {
        return -ESTALE;
    }

    if (!IsGigabyteIteH2RamDecoded(liveBase)
     || region_intersects(liveBase, ITE_H2RAM_MMIO_LENGTH, IORESOURCE_SYSTEM_RAM, IORES_DESC_NONE) != REGION_DISJOINT)
    {
        return -EACCES;
    }

    address = liveBase + GIGABYTE_ITE_CONTROLLER_OFFSET;

    if (!request_mem_region(address, sizeof(u8), "blacksharp_hw"))
    {
        return -EBUSY;
    }

    mapping = ioremap(address, sizeof(u8));
    if (!mapping)
    {
        release_mem_region(address, sizeof(u8));

        return -ENOMEM;
    }

    // Read the live byte first, so a floating decoder cannot receive a write.
    readback = readb(mapping);

    if (readback == 0xFF)
    {
        result = -ENODEV;
    }
    else if (write)
    {
        writeb(*value, mapping);
        if (readb(mapping) != *value)
        {
            result = -EIO;
        }
    }
    else
    {
        *value = readback;
    }

    iounmap(mapping);
    release_mem_region(address, sizeof(u8));

    if (!result)
    {
        *base = liveBase;
        *chipID = liveChipID;
    }

    return result;
}

/**
 * ReadEmbeddedControllerMmio - Resolves an allowlisted controller window and reads a scalar at a validated offset.
 * @packet: Versioned request containing a resolution kind, PCI coordinates, offset and width.
 *
 * Return: Zero on success or a negative errno on policy, resolution, range or mapping failure.
 */
int ReadEmbeddedControllerMmio(struct blacksharp_ec_mmio_read* packet)
{
    u64 base = 0;
    u32 length = 0;
    int result;

    // Packet width and reserved fields are checked before any PCI lookup or physical mapping occurs.
    if (packet->size != sizeof(*packet) || packet->version != BLACKSHARP_HW_ABI_VERSION || packet->reserved
     || packet->reserved2 || !IsWidthSupported(packet->width))
    {
        return -EINVAL;
    }

    // Every resolution kind owns a separate offset allowlist; no caller-provided physical address is accepted.
    switch (packet->kind)
    {
        case BLACKSHARP_EC_MMIO_INTEL_PCI_BAR:
        {
            if (packet->width != 2 || !IsCommonFanOffset(packet->register_offset))
            {
                return -EACCES;
            }

            result = ResolveIntelBar(packet, INTEL_EC_BAR_OFFSET, &base, &length);
        } break;
        case BLACKSHARP_EC_MMIO_INTEL_FIRMWARE_BAR:
        {
            if (!IsIntelFirmwareOffset(packet->register_offset, packet->width))
            {
                return -EACCES;
            }

            result = ResolveIntelBar(packet, INTEL_FIRMWARE_BAR_OFFSET, &base, &length);
        } break;
        case BLACKSHARP_EC_MMIO_AMD_PCI_RANGE:
        {
            if (packet->width != 2 || !IsAmdFanOffset(packet->register_offset))
            {
                return -EACCES;
            }

            result = ResolveAmdRange(packet, &base, &length);
        } break;
        case BLACKSHARP_EC_MMIO_INTEL_CS1_GIR1:
        {
            // Indexed I/O shares legacy controller ports and is serialized with Super I/O traffic.
            mutex_lock(&s_superIoMutex);
            result = ReadIntelIndexed(packet, &packet->value, &base, &length);
            mutex_unlock(&s_superIoMutex);

            if (!result)
            {
                packet->resolved_base_address = base;
                packet->resolved_length = length;
            }

            return result;
        }
        case BLACKSHARP_EC_MMIO_ITE_H2RAM:
        {
            if (packet->segment || packet->bus || packet->device || packet->function || packet->width != 2
             || !(packet->register_offset == 0x000C0A || packet->register_offset == 0x000C0C
               || packet->register_offset == 0x000C10 || packet->register_offset == 0x000C12))
            {
                return -EACCES;
            }

            // H2RAM discovery temporarily enters ITE configuration mode and therefore shares the global mutex.
            mutex_lock(&s_superIoMutex);
            result = ResolveIteH2Ram(&base, &length);
            mutex_unlock(&s_superIoMutex);
        } break;
        default:
            return -EINVAL;
    }

    if (result)
    {
        return result;
    }

    // Subtraction after the first comparison avoids overflow in offset + width.
    if (packet->register_offset > length || packet->width > length - packet->register_offset)
    {
        return -ERANGE;
    }

    // Expose the resolved range only after the read succeeds, making diagnostics distinguish resolution from access.
    result = ReadMmioValue(base + packet->register_offset, packet->width, &packet->value);

    if (!result)
    {
        packet->resolved_base_address = base;
        packet->resolved_length = length;
    }

    return result;
}
