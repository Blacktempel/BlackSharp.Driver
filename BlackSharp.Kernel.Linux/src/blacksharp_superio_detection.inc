// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#include "ite8883_bridge.h"

/** ContainsUInt8 - Tests whether an eight-bit value occurs in a fixed allowlist. */
static bool ContainsUInt8(const u8* values, size_t count, u8 value)
{
    size_t i;

    for (i = 0; i < count; ++i)
    {
        if (values[i] == value)
        {
            return true;
        }
    }

    return false;
}

/** ContainsUInt16 - Tests whether a sixteen-bit value occurs in a fixed allowlist. */
static bool ContainsUInt16(const u16* values, size_t count, u16 value)
{
    size_t i;

    for (i = 0; i < count; ++i)
    {
        if (values[i] == value)
        {
            return true;
        }
    }

    return false;
}

/** ReadConfiguration - Reads one byte through a Super I/O configuration index/data pair. */
static u8 ReadConfiguration(u16 port, u8 index)
{
    outb(index, port);

    return inb(port + 1);
}

/** WriteConfiguration - Writes one byte through a Super I/O configuration index/data pair. */
static void WriteConfiguration(u16 port, u8 index, u8 value)
{
    outb(index, port);
    outb(value, port + 1);
}

/** ReadConfigurationWord - Reads a big-endian register pair from Super I/O configuration space. */
static u16 ReadConfigurationWord(u16 port, u8 index)
{
    return ((u16)ReadConfiguration(port, index) << 8) | ReadConfiguration(port, index + 1);
}

/** IsIteH2RamInitialID - Matches one of the three initial ITE H2RAM chip IDs. */
static bool IsIteH2RamInitialID(u16 chipID)
{
    return chipID == 0x8733 || chipID == 0x8695 || chipID == 0x8790;
}

/**
 * ReadSecondaryIteID - Reads the visible chip ID at the secondary ITE port.
 * @port: The Super I/O configuration index port.
 *
 * Return: The visible ID at the secondary port. Zero for any other port.
 */
static u16 ReadSecondaryIteID(u16 port)
{
    return port == ITE8883_SECONDARY_PORT ? ReadConfigurationWord(port, NUVOTON_DEVICE_ID_HIGH) : 0;
}

/**
 * ReadOpenSecondaryIteID - Reads a supported open ITE chip at the secondary port.
 * @port: The Super I/O configuration index port.
 *
 * Return: A recognized ITE chip ID at 0x4E. Zero for another port or chip ID.
 */
static u16 ReadOpenSecondaryIteID(u16 port)
{
    u16 chipID = ReadSecondaryIteID(port);

    return IsOpenSecondaryIteMonitor(chipID) ? chipID : 0;
}

/** EnterStandardConfiguration - Sends the repeated-key configuration unlock sequence. */
static void EnterStandardConfiguration(u16 port, u8 key)
{
    outb(key, port);
    outb(key, port);
}

/** ExitStandardConfiguration - Leaves a standard Super I/O configuration session. */
static void ExitStandardConfiguration(u16 port)
{
    outb(SIO_EXIT, port);
}

/** EnterIteConfiguration - Sends the port- and generation-specific ITE unlock sequence. */
static void EnterIteConfiguration(u16 port, u16 key, bool useDouble87)
{
    if (useDouble87)
    {
        EnterStandardConfiguration(port, 0x87);

        return;
    }

    if (key == 0x8701)
    {
        // Older ITE parts transform the same logical key according to the selected configuration port.
        if (port < 0x370)
        {
            outb(0x87, port);
            outb(0x01, port);
        }
        else
        {
            outb(0x86, port);
            outb(0x61, port);
        }

        outb(port == 0x370 ? 0xAA : 0x55, port);
        outb(port == 0x4E ? 0xAA : 0x55, port);

        return;
    }

    outb(key >> 8, port);
    outb(key & 0xFF, port);
    outb(0x55, port);
    outb(port == 0x2E ? 0x55 : 0xAA, port);
}

/** ExitIteConfiguration - Leaves ITE configuration mode through its control register. */
static void ExitIteConfiguration(u16 port)
{
    WriteConfiguration(port, 0x02, 0x02);
}

/** IsBaseInvalid - Rejects disabled, unprogrammed and legacy-low runtime bases. */
static bool IsBaseInvalid(u16 base)
{
    return base == 0 || base == 0xFFFF || base < 0x100;
}

/** InitializeChip - Initializes the ABI fields common to every detected controller. */
static void InitializeChip(
    struct blacksharp_mainboard_chip_info* chip,
    u16 vendor,
    u16 accessKind,
    u16 configurationPort)
{
    memset(chip, 0, sizeof(*chip));

    chip->size = sizeof(*chip);
    chip->version = BLACKSHARP_HW_ABI_VERSION;
    chip->vendor = vendor;
    chip->access_kind = accessKind;
    chip->config_index_port = configurationPort;
    chip->config_data_port = configurationPort ? configurationPort + 1 : 0;

    // A zero configuration port is intentional for transports such as the kernel ACPI EC API.
    if (configurationPort)
    {
        chip->flags |= BLACKSHARP_CHIP_HAS_CONFIG_PORT;
    }
}

/** SetIndexedRuntime - Validates and describes an index/data runtime window. */
static void SetIndexedRuntime(struct blacksharp_mainboard_chip_info* chip, u16 base, u16 indexOffset)
{
    chip->base_address = base;

    if (IsBaseInvalid(base))
    {
        chip->flags |= BLACKSHARP_CHIP_RUNTIME_BASE_INVALID;

        return;
    }

    chip->runtime_index_port = base + indexOffset;
    chip->runtime_data_port = chip->runtime_index_port + 1;
    chip->flags |= BLACKSHARP_CHIP_HAS_RUNTIME_IO;
}

/** SetEsioRuntime - Describes the NCT668x eSPI bank/index/data runtime window. */
static void SetEsioRuntime(struct blacksharp_mainboard_chip_info* chip, u16 base)
{
    chip->base_address = base;

    if (IsBaseInvalid(base))
    {
        chip->flags |= BLACKSHARP_CHIP_RUNTIME_BASE_INVALID;

        return;
    }

    chip->runtime_bank_port = base + 4;
    chip->runtime_index_port = base + 5;
    chip->runtime_data_port = base + 6;
    chip->flags |= BLACKSHARP_CHIP_HAS_RUNTIME_IO | BLACKSHARP_CHIP_HAS_BANKED_RUNTIME_IO
                   | BLACKSHARP_CHIP_RUNTIME_USES_ESIO_MUTEX;
}

/** SetDirectRuntime - Describes a controller whose register index is the direct port offset. */
static void SetDirectRuntime(struct blacksharp_mainboard_chip_info* chip, u16 base)
{
    chip->base_address = base;

    if (IsBaseInvalid(base))
    {
        chip->flags |= BLACKSHARP_CHIP_RUNTIME_BASE_INVALID;

        return;
    }

    chip->runtime_index_port = base;
    chip->runtime_data_port = base;
    chip->flags |= BLACKSHARP_CHIP_HAS_RUNTIME_IO | BLACKSHARP_CHIP_RUNTIME_USES_DIRECT_IO;
}

/** AddChip - Appends a valid, nonduplicate controller when the kernel snapshot has free capacity. */
static bool AddChip(const struct blacksharp_mainboard_chip_info* chip)
{
    u32 i;

    if (!chip->raw_chip_id || chip->raw_chip_id == 0xFFFFFFFFU || s_chipCount >= BLACKSHARP_HW_MAX_CHIPS)
    {
        return false;
    }

    // Multiple unlock sequences can reveal the same silicon; deduplicate by identity and physical transport.
    for (i = 0; i < s_chipCount; ++i)
    {
        const struct blacksharp_mainboard_chip_info* existing = &s_chips[i];

        if (existing->vendor != chip->vendor || existing->raw_chip_id != chip->raw_chip_id)
        {
            continue;
        }

        if ((existing->config_index_port == chip->config_index_port
                && existing->logical_device_number == chip->logical_device_number)
            || (!IsBaseInvalid(chip->base_address) && existing->base_address == chip->base_address)
            || IsBaseInvalid(chip->base_address))
        {
            return false;
        }
    }

    s_chips[s_chipCount++] = *chip;

    pr_info("blacksharp_hw: chip vendor=%u id=%08x config=%04x base=%04x\n",
        chip->vendor,
        chip->raw_chip_id,
        chip->config_index_port,
        chip->base_address);

    return true;
}

/** ReadLogicalDeviceBase - Reads a logical-device base while preserving the firmware's selected LDN. */
static u16 ReadLogicalDeviceBase(u16 port, u8 logicalDeviceNumber, u8 baseRegister, u8* previousLogicalDeviceNumber)
{
    u8 currentLogicalDeviceNumber = ReadConfiguration(port, SIO_LDN_SELECT);
    u16 base;

    // LDN selection is shared firmware state, so restore it even though the caller usually exits configuration mode next.
    WriteConfiguration(port, SIO_LDN_SELECT, logicalDeviceNumber);
    base = ReadConfigurationWord(port, baseRegister);
    WriteConfiguration(port, SIO_LDN_SELECT, currentLogicalDeviceNumber);

    if (previousLogicalDeviceNumber)
    {
        *previousLogicalDeviceNumber = currentLogicalDeviceNumber;
    }

    return base;
}

/** IsFintek - Tests a device ID against the exact and ranged Fintek allowlist. */
static bool IsFintek(u16 chipID)
{
    return (chipID & 0xFFF0) == 0x1C10 || ContainsUInt16(s_fintekChipIDs, ARRAY_SIZE(s_fintekChipIDs), chipID);
}

/** IsIte - Tests a device ID against supported ITE families and exact IDs. */
static bool IsIte(u16 chipID)
{
    return (chipID >= 0x8500 && chipID <= 0x8799)
           || ContainsUInt16(s_knownIteChipIDs, ARRAY_SIZE(s_knownIteChipIDs), chipID);
}

/** GetNuvotonVendor - Resolves compatible vendor identities found through the Nuvoton probe. */
static u16 GetNuvotonVendor(u16 chipID, u8 high)
{
    if (ContainsUInt16(s_nuvotonIteIDs, ARRAY_SIZE(s_nuvotonIteIDs), chipID))
    {
        return BLACKSHARP_VENDOR_ITE;
    }

    if (IsFintek(chipID))
    {
        return BLACKSHARP_VENDOR_FINTEK;
    }

    if (high == 0x3C)
    {
        return BLACKSHARP_VENDOR_VIA;
    }

    if (high == 0x59 || high == 0x87)
    {
        return BLACKSHARP_VENDOR_ASUS_EC;
    }

    return BLACKSHARP_VENDOR_NUVOTON_WINBOND;
}

/** InitializeNuvotonRuntime - Enables exact allowlisted Nuvoton runtime decoding when requested. */
static void InitializeNuvotonRuntime(
    u16 port,
    u16 chipID,
    u8 logicalDeviceNumber,
    struct blacksharp_mainboard_chip_info* chip)
{
    u8 currentLogicalDeviceNumber;
    u8 value;

    // Never mutate configuration state for an invalid base or when initialization was disabled by the operator.
    if (!s_initializeHardware || s_readOnlyProbe || IsBaseInvalid(chip->base_address))
    {
        return;
    }

    currentLogicalDeviceNumber = ReadConfiguration(port, SIO_LDN_SELECT);

    WriteConfiguration(port, SIO_LDN_SELECT, logicalDeviceNumber);
    value = ReadConfiguration(port, SIO_LDN_ACTIVATE);

    if (!(value & 1))
    {
        WriteConfiguration(port, SIO_LDN_ACTIVATE, value | 1);
    }

    // Only IDs with a verified register-0x28 lock definition may have that lock bit cleared.
    if (ContainsUInt16(s_nuvotonLockIDs, ARRAY_SIZE(s_nuvotonLockIDs), chipID))
    {
        value = ReadConfiguration(port, 0x28);
        if (value & 0x10)
        {
            WriteConfiguration(port, 0x28, value & ~0x10);
        }
    }

    WriteConfiguration(port, SIO_LDN_SELECT, currentLogicalDeviceNumber);
    chip->flags |= BLACKSHARP_CHIP_RUNTIME_INITIALIZED;
}

/** TryProbeFintek - Probes one configuration port for an allowlisted Fintek controller. */
static bool TryProbeFintek(u16 port)
{
    struct blacksharp_mainboard_chip_info chip;
    u16 chipID;
    u16 base;
    u16 verify;
    u16 vendor;
    u8 high;
    u8 low;
    u8 extendedHigh;
    u8 extendedLow;
    u8 currentLogicalDeviceNumber;
    u8 logicalDeviceNumber;

    // Fintek uses the standard 0x87 unlock but must pass both chip and vendor-ID checks before being recorded.
    EnterStandardConfiguration(port, 0x87);

    high = ReadConfiguration(port, NUVOTON_DEVICE_ID_HIGH);
    low = ReadConfiguration(port, NUVOTON_DEVICE_ID_LOW);

    chipID = ((u16)high << 8) | low;

    if (high == 0xFF || !IsFintek(chipID))
    {
        ExitStandardConfiguration(port);

        return false;
    }

    extendedHigh = ReadConfiguration(port, NUVOTON_REVISION_HIGH);
    extendedLow = ReadConfiguration(port, NUVOTON_REVISION_LOW);

    currentLogicalDeviceNumber = ReadConfiguration(port, SIO_LDN_SELECT);
    logicalDeviceNumber = chipID == FINTEK_F71858 ? 0x02 : 0x04;

    WriteConfiguration(port, SIO_LDN_SELECT, logicalDeviceNumber);

    // Read the base twice while still in configuration mode to reject floating or unstable port responses.
    base = ReadConfigurationWord(port, SIO_RUNTIME_BASE);
    verify = ReadConfigurationWord(port, SIO_RUNTIME_BASE);
    vendor = ReadConfigurationWord(port, FINTEK_VENDOR_ID_REGISTER);

    WriteConfiguration(port, SIO_LDN_SELECT, currentLogicalDeviceNumber);
    ExitStandardConfiguration(port);

    if (base != verify || vendor != FINTEK_VENDOR_ID)
    {
        return false;
    }

    // Some Fintek firmware encodes the standard +5 data-port offset in the low base bits.
    if ((base & 7) == 5)
    {
        base &= 0xFFF8;
    }

    if (base < 0x100 || (base & 0xF007))
    {
        return false;
    }

    InitializeChip(&chip, BLACKSHARP_VENDOR_FINTEK, BLACKSHARP_ACCESS_SUPERIO_INDEXED, port);

    chip.raw_chip_id = ((u32)high << 24) | ((u32)low << 16) | ((u32)extendedHigh << 8) | extendedLow;
    chip.raw_revision = ((u32)extendedHigh << 8) | extendedLow;
    chip.logical_device_number = logicalDeviceNumber;
    chip.current_logical_device_number = currentLogicalDeviceNumber;
    chip.runtime_address_register = SIO_RUNTIME_BASE;

    SetIndexedRuntime(&chip, base, 5);

    return AddChip(&chip);
}

/** TryProbeNational - Probes an unlocked configuration port for a National controller. */
static bool TryProbeNational(u16 port)
{
    struct blacksharp_mainboard_chip_info chip;
    u8 high = ReadConfiguration(port, 0x20);
    u8 low;
    u8 previousLogicalDeviceNumber;
    u16 base;

    // National parts expose their identifier without a separate unlock sequence on the probed legacy port.
    if (!ContainsUInt8(s_nationalDeviceIDs, ARRAY_SIZE(s_nationalDeviceIDs), high))
    {
        return false;
    }

    low = ReadConfiguration(port, high == 0x85 ? 0x21 : 0x27);

    InitializeChip(&chip, BLACKSHARP_VENDOR_NATIONAL, BLACKSHARP_ACCESS_SUPERIO_INDEXED, port);

    chip.raw_chip_id = ((u32)high << 24) | ((u32)low << 16);
    chip.raw_revision = low;
    chip.logical_device_number = 0x07;

    base = ReadLogicalDeviceBase(port, chip.logical_device_number, SIO_RUNTIME_BASE, &previousLogicalDeviceNumber);

    chip.current_logical_device_number = previousLogicalDeviceNumber;

    SetIndexedRuntime(&chip, base, 0);

    return AddChip(&chip);
}

/** TryProbeSmsc - Probes one configuration port for an allowlisted SMSC controller. */
static bool TryProbeSmsc(u16 port)
{
    struct blacksharp_mainboard_chip_info chip;
    u8 high;
    u8 low;
    u8 currentLogicalDeviceNumber;
    u8 logicalDeviceNumber;
    u16 base;
    bool direct;

    // SMSC enters configuration mode with one 0x55 byte rather than the repeated Winbond-style key.
    outb(0x55, port);

    high = ReadConfiguration(port, 0x20);
    low = ReadConfiguration(port, 0x21);

    if (!ContainsUInt8(s_smscDeviceIDs, ARRAY_SIZE(s_smscDeviceIDs), high))
    {
        ExitStandardConfiguration(port);

        return false;
    }

    // SMSC generations assign different LDNs and either direct or index/data runtime layouts.
    direct = ContainsUInt8(s_smscDirectFanIDs, ARRAY_SIZE(s_smscDirectFanIDs), high)
             || ContainsUInt8(s_smscDirectB397IDs, ARRAY_SIZE(s_smscDirectB397IDs), high);

    if (ContainsUInt8(s_smscDirectFanIDs, ARRAY_SIZE(s_smscDirectFanIDs), high))
    {
        logicalDeviceNumber = 0x0A;
    }
    else if (ContainsUInt8(s_smscDirectB397IDs, ARRAY_SIZE(s_smscDirectB397IDs), high))
    {
        logicalDeviceNumber = 0x08;
    }
    else
    {
        logicalDeviceNumber = 0x05;
    }

    currentLogicalDeviceNumber = ReadConfiguration(port, SIO_LDN_SELECT);
    base = ReadLogicalDeviceBase(port, logicalDeviceNumber, SIO_RUNTIME_BASE, NULL);

    ExitStandardConfiguration(port);

    InitializeChip(&chip, BLACKSHARP_VENDOR_SMSC, BLACKSHARP_ACCESS_SUPERIO_INDEXED, port);

    chip.raw_chip_id = ((u32)high << 24) | ((u32)low << 16);
    chip.raw_revision = low;
    chip.logical_device_number = logicalDeviceNumber;
    chip.current_logical_device_number = currentLogicalDeviceNumber;

    if (direct)
    {
        SetDirectRuntime(&chip, base);
    }
    else
    {
        SetIndexedRuntime(&chip, base, SIO_RUNTIME_DATA_OFFSET);
    }

    return AddChip(&chip);
}

/** TryProbeNuvoton - Probes the Winbond-compatible configuration protocol and resolves its runtime layout. */
static bool TryProbeNuvoton(u16 port)
{
    struct blacksharp_mainboard_chip_info chip;
    u8 high;
    u8 low;
    u8 extendedHigh;
    u8 extendedLow;
    u8 currentLogicalDeviceNumber;
    u8 previousLogicalDeviceNumber;
    u16 chipID;
    u16 base;
    u16 vendor;

    // Read the family byte first to reject unrelated devices before touching logical-device selection.
    EnterStandardConfiguration(port, 0x87);
    high = ReadConfiguration(port, NUVOTON_DEVICE_ID_HIGH);

    if (high == 0xFF || !ContainsUInt8(s_nuvotonChipHighBytes, ARRAY_SIZE(s_nuvotonChipHighBytes), high))
    {
        ExitStandardConfiguration(port);

        return false;
    }

    low = ReadConfiguration(port, NUVOTON_DEVICE_ID_LOW);
    chipID = ((u16)high << 8) | low;
    vendor = GetNuvotonVendor(chipID, high);

    if (vendor == BLACKSHARP_VENDOR_FINTEK)
    {
        ExitStandardConfiguration(port);

        return false;
    }

    currentLogicalDeviceNumber = ReadConfiguration(port, SIO_LDN_SELECT);

    extendedHigh = ReadConfiguration(port, NUVOTON_REVISION_HIGH);
    extendedLow = ReadConfiguration(port, NUVOTON_REVISION_LOW);

    InitializeChip(&chip, vendor, BLACKSHARP_ACCESS_SUPERIO_INDEXED, port);

    chip.raw_chip_id = ((u32)high << 24) | ((u32)low << 16) | ((u32)extendedHigh << 8) | extendedLow;
    chip.raw_revision = ((u32)extendedHigh << 8) | extendedLow;

    // NCT5887D and NCT6687D share D505; preserve the subtype bit in raw_revision for user-space resolution.
    if (chipID == 0xD505 && (ReadConfiguration(port, NUVOTON_SUBTYPE) & 0x80))
    {
        chip.raw_revision |= 0x80000000U;
    }

    chip.logical_device_number = NUVOTON_HWM_LDN;
    chip.current_logical_device_number = currentLogicalDeviceNumber;
    chip.runtime_address_register = SIO_RUNTIME_BASE;

    base = ReadLogicalDeviceBase(port, NUVOTON_HWM_LDN, SIO_RUNTIME_BASE, &previousLogicalDeviceNumber);

    // Selected families move the hardware-monitor base from 0x60/0x61 to 0x64/0x65.
    if (IsBaseInvalid(base) && ContainsUInt8(s_nuvotonAlternateBaseIDs, ARRAY_SIZE(s_nuvotonAlternateBaseIDs), high))
    {
        base = ReadLogicalDeviceBase(port, NUVOTON_HWM_LDN, 0x64, &previousLogicalDeviceNumber);
        chip.runtime_address_register = 0x64;
    }

    chip.current_logical_device_number = previousLogicalDeviceNumber;

    InitializeNuvotonRuntime(port, chipID, NUVOTON_HWM_LDN, &chip);
    ExitStandardConfiguration(port);

    // Choose the runtime protocol only after vendor-compatible IDs and exact Nuvoton families are distinguished.
    if (vendor == BLACKSHARP_VENDOR_VIA || vendor == BLACKSHARP_VENDOR_ASUS_EC)
    {
        SetIndexedRuntime(&chip, base, SIO_RUNTIME_DATA_OFFSET);
    }
    else if (chipID == NUVOTON_NCT6686A || high == 0xD5)
    {
        chip.access_kind = BLACKSHARP_ACCESS_SUPERIO_BANKED;
        SetEsioRuntime(&chip, base);
    }
    else
    {
        chip.access_kind = BLACKSHARP_ACCESS_SUPERIO_BANKED;
        chip.bank_select_register = NUVOTON_BANK_SELECT;

        SetIndexedRuntime(&chip, base, SIO_RUNTIME_DATA_OFFSET);

        if (!IsBaseInvalid(base))
        {
            chip.runtime_bank_port = chip.runtime_data_port;
            chip.flags |= BLACKSHARP_CHIP_HAS_BANKED_RUNTIME_IO;
        }
    }

    return AddChip(&chip);
}

/**
 * ReadIteConfiguration - Reads the ITE revision and hardware monitor runtime base.
 * @port: The active Super I/O configuration index port.
 * @chipID: The chip identifier read from configuration space.
 * @chip: Receives the transport description.
 *
 * Return: True if the chip ID is supported. False otherwise.
 */
static bool ReadIteConfiguration(u16 port, u16 chipID, struct blacksharp_mainboard_chip_info* chip)
{
    u8 revision;
    u8 previousLogicalDeviceNumber;
    u16 base;

    if (!IsIte(chipID))
    {
        return false;
    }

    revision = ReadConfiguration(port, ITE_REVISION);
    base = ReadLogicalDeviceBase(port, ITE_HWM_LDN, SIO_RUNTIME_BASE, &previousLogicalDeviceNumber);

    InitializeChip(chip, BLACKSHARP_VENDOR_ITE, BLACKSHARP_ACCESS_SUPERIO_INDEXED, port);

    chip->raw_chip_id = ((u32)chipID << 16) | ((u32)revision << 8);
    chip->raw_revision = revision;
    chip->logical_device_number = ITE_HWM_LDN;
    chip->current_logical_device_number = previousLogicalDeviceNumber;
    chip->runtime_address_register = SIO_RUNTIME_BASE;

    SetIndexedRuntime(chip, base, SIO_RUNTIME_DATA_OFFSET);

    return true;
}

/**
 * TryHandleIte8883Bridge - Handles an identified IT8883 at the secondary port.
 * @port: The Super I/O configuration index port.
 * @chipID: The visible chip identifier.
 *
 * Return: True if the identified bridge reserves the port for this probe.
 */
static bool TryHandleIte8883Bridge(u16 port, u16 chipID)
{
    struct blacksharp_mainboard_chip_info chip;
    u16 monitorID;

    if (!IsIte8883Bridge(port, chipID))
    {
        return false;
    }

    if (!s_initializeHardware || s_readOnlyProbe)
    {
        return true;
    }

    // Keep the downstream monitor in configuration mode after the bridge becomes transparent.
    monitorID = RecoverIte8883Bridge(port, chipID, WriteConfiguration, msleep, ReadConfiguration);

    if (monitorID
     && ReadIteConfiguration(port, monitorID, &chip)
     && (chip.flags & BLACKSHARP_CHIP_HAS_RUNTIME_IO)
     && AddChip(&chip))
    {
        pr_info("blacksharp_hw: Recovered ITE monitor 0x%04x behind IT8883 at port 0x%04x\n", monitorID, port);
    }

    return true;
}

/**
 * ProbeIteKey - Probes one ITE entry sequence on a configuration port.
 * @port: The Super I/O configuration index port.
 * @key: The ITE entry key.
 * @useDouble87: Whether to send the repeated 0x87 entry sequence.
 *
 * Return: True if a bridge was identified. The caller must stop probing that port.
 */
static bool ProbeIteKey(u16 port, u16 key, bool useDouble87)
{
    struct blacksharp_mainboard_chip_info chip;
    u16 chipID;
    bool found;

    EnterIteConfiguration(port, key, useDouble87);
    chipID = ReadConfigurationWord(port, NUVOTON_DEVICE_ID_HIGH);

    if (TryHandleIte8883Bridge(port, chipID))
    {
        return true;
    }

    found = ReadIteConfiguration(port, chipID, &chip);
    ExitIteConfiguration(port);

    if (found)
    {
        AddChip(&chip);
    }

    return false;
}

/**
 * ProbeIte - Tries the supported ITE unlock sequences for one configuration port.
 * @port: The Super I/O configuration index port.
 *
 * Return: True if a bridge was identified. The caller must stop probing that port.
 */
static bool ProbeIte(u16 port)
{
    // A standard chip match permits more keys. A bridge match ends the port probe.
    return ProbeIteKey(port, 0x8701, false)
        || ProbeIteKey(port, 0x0000, true )
        || ProbeIteKey(port, 0x8761, false)
        || ProbeIteKey(port, 0x8228, false);
}

/** TryProbeAspeed - Probes the ASPEED configuration key and records configuration-only access. */
static bool TryProbeAspeed(u16 port)
{
    struct blacksharp_mainboard_chip_info chip;
    u8 high;

    EnterStandardConfiguration(port, 0xA5);
    high = ReadConfiguration(port, NUVOTON_DEVICE_ID_HIGH);
    ExitStandardConfiguration(port);

    if (high != 0x26)
    {
        return false;
    }

    InitializeChip(&chip, BLACKSHARP_VENDOR_ASPEED, BLACKSHARP_ACCESS_SUPERIO_CONFIG_ONLY, port);
    chip.raw_chip_id = (u32)high << 24;

    return AddChip(&chip);
}

/**
 * ProbeConfigurationPort - Claims the I/O ports and probes their controller.
 * @port: The Super I/O configuration index port.
 *
 * A recognized secondary ITE is read in its current configuration mode.
 * A confirmed bridge ends the port probe.
 */
static void ProbeConfigurationPort(u16 port)
{
    struct resource* region;
    u16 secondaryIteID;

    region = request_muxed_region(port, 2, "blacksharp_hw");
    if (!region)
    {
        pr_warn("blacksharp_hw: Super I/O config port %04x is busy\n", port);

        return;
    }

    secondaryIteID = ReadSecondaryIteID(port);

    if (TryHandleIte8883Bridge(port, secondaryIteID))
    {
        goto release;
    }

    if (IsOpenSecondaryIteMonitor(secondaryIteID))
    {
        struct blacksharp_mainboard_chip_info chip;

        if (ReadIteConfiguration(port, secondaryIteID, &chip))
        {
            AddChip(&chip);
        }
    }
    else
    {
        TryProbeNational(port);
        TryProbeSmsc(port);
        TryProbeFintek(port);
        TryProbeNuvoton(port);

        if (!ProbeIte(port))
        {
            TryProbeAspeed(port);
        }
    }

release:
    release_region(port, 2);
}

/** ProbeAcpiEmbeddedController - Adds the kernel ACPI EC transport when it responds to a harmless read. */
static void ProbeAcpiEmbeddedController(void)
{
#if IS_ENABLED(CONFIG_ACPI_EC)
    struct blacksharp_mainboard_chip_info chip;
    u8 value;

    // A successful byte-zero read proves that an ACPI EC instance is registered and reachable.
    if (ec_read(0, &value))
    {
        return;
    }

    InitializeChip(&chip, BLACKSHARP_VENDOR_ACPI_EC, BLACKSHARP_ACCESS_ACPI_EC, 0);

    chip.raw_chip_id = ACPI_EC_RAW_ID;
    chip.base_address = 0x66;
    chip.runtime_index_port = 0x66;
    chip.runtime_data_port = 0x62;
    chip.bank_select_register = ACPI_EC_BANK_SELECT;
    chip.flags = BLACKSHARP_CHIP_HAS_RUNTIME_IO | BLACKSHARP_CHIP_HAS_BANKED_RUNTIME_IO;

    AddChip(&chip);
#endif
}

/**
 * DetectSuperIo - Rebuilds the complete controller snapshot under the global access mutex.
 * @request: Versioned detection request receiving the resulting chip count.
 *
 * Return: Zero on success or -EINVAL for an incompatible request layout.
 */
int DetectSuperIo(struct blacksharp_sio_detect* request)
{
    size_t i;

    if (request->size != sizeof(*request) || request->version != BLACKSHARP_HW_ABI_VERSION || request->reserved)
    {
        return -EINVAL;
    }

    // Readers and register transactions must see either the old complete snapshot or the new complete snapshot.
    mutex_lock(&s_superIoMutex);
    memset(s_chips, 0, sizeof(s_chips));
    s_chipCount = 0;

    // Probe every conventional configuration pair because boards can route multiple controllers to different legacy ports.
    for (i = 0; i < ARRAY_SIZE(s_configurationPorts); ++i)
    {
        ProbeConfigurationPort(s_configurationPorts[i]);
    }

    ProbeAcpiEmbeddedController();
    request->chip_count = s_chipCount;
    mutex_unlock(&s_superIoMutex);

    return 0;
}

/**
 * GetSuperIoSnapshot - Copies the current controller descriptions and count under the Super I/O mutex.
 * @snapshot: Kernel buffer receiving a versioned snapshot.
 *
 * Return: Always zero.
 */
int GetSuperIoSnapshot(struct blacksharp_sio_snapshot* snapshot)
{
    mutex_lock(&s_superIoMutex);

    memset(snapshot, 0, sizeof(*snapshot));

    snapshot->size = sizeof(*snapshot);
    snapshot->version = BLACKSHARP_HW_ABI_VERSION;
    snapshot->chip_count = s_chipCount;

    // AddChip rejects entries when the snapshot is full, so s_chipCount fits both controller arrays.
    memcpy(snapshot->chips, s_chips, s_chipCount * sizeof(s_chips[0]));
    mutex_unlock(&s_superIoMutex);

    return 0;
}
