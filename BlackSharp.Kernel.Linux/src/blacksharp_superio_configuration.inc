// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

/** IsConfigurationRequestValid - Restricts explicit requests to HAWK's two ports and three entry protocols. */
static bool IsConfigurationRequestValid(u16 port, u16 mode)
{
    return (port == 0x2E || port == 0x4E) && mode <= 2;
}

/**
 * EnterRequestedConfiguration - Applies the selected Super I/O entry protocol.
 * @port: The Super I/O configuration index port.
 * @mode: The validated request's configuration protocol.
 * @entered: Receives true if this call sent an entry sequence.
 *
 * A recognized secondary ITE remains in its current configuration mode.
 *
 * Return: False for a non-ITE request on a recognized secondary ITE. True otherwise.
 */
static bool EnterRequestedConfiguration(u16 port, u16 mode, bool* entered)
{
    *entered = false;

    if (ReadOpenSecondaryIteID(port))
    {
        return mode == 1;
    }

    if (mode == 1)
    {
        EnterIteConfiguration(port, 0x8701, false);
    }
    else if (mode == 2)
    {
        outb(0x55, port);
    }
    else
    {
        EnterStandardConfiguration(port, 0x87);
    }

    *entered = true;

    return true;
}

/** ExitRequestedConfiguration - Leaves the same protocol used to enter configuration mode. */
static void ExitRequestedConfiguration(u16 port, u16 mode)
{
    if (mode == 1)
    {
        ExitIteConfiguration(port);
    }
    else
    {
        ExitStandardConfiguration(port);
    }
}

/**
 * ReadSuperIoConfiguration - Reads one byte from Super I/O configuration space.
 * @packet: The port, protocol, optional LDN, register index and byte result.
 *
 * Return: Zero on a completed read. A negative errno reports an invalid packet, busy port, or incompatible protocol.
 */
int ReadSuperIoConfiguration(struct blacksharp_sio_configuration_read* packet)
{
    struct resource* region;

    u8 previousLogicalDevice = 0;
    bool entered;
    int result = 0;

    if (packet->size < sizeof(*packet) || packet->version != 1
     || !IsConfigurationRequestValid(packet->config_index_port, packet->mode)
     || (packet->flags & ~1U) || packet->reserved0 || packet->reserved1)
    {
        return -EINVAL;
    }

    mutex_lock(&s_superIoMutex);
    region = request_muxed_region(packet->config_index_port, 2, "blacksharp_hw");

    if (!region)
    {
        mutex_unlock(&s_superIoMutex);

        return -EBUSY;
    }

    if (!EnterRequestedConfiguration(packet->config_index_port, packet->mode, &entered))
    {
        result = -ENODEV;
        goto release;
    }

    if (packet->flags & 1U)
    {
        previousLogicalDevice = ReadConfiguration(packet->config_index_port, SIO_LDN_SELECT);

        WriteConfiguration(packet->config_index_port, SIO_LDN_SELECT, packet->logical_device_number);
    }

    packet->value = ReadConfiguration(packet->config_index_port, packet->register_index);

    if (packet->flags & 1U)
    {
        WriteConfiguration(packet->config_index_port, SIO_LDN_SELECT, previousLogicalDevice);
    }

    if (entered)
    {
        ExitRequestedConfiguration(packet->config_index_port, packet->mode);
    }

release:
    release_region(packet->config_index_port, 2);
    mutex_unlock(&s_superIoMutex);

    return result;
}

/**
 * EnableNct6701DHardwareMonitor - Enables the NCT6701D hardware-monitor logical device.
 * @port: Index port of the verified chip in configuration mode.
 *
 * Return: Zero if the activation bit is set. A negative errno reports an invalid BAR or a failed readback.
 */
static int EnableNct6701DHardwareMonitor(u16 port)
{
    u8 previousLogicalDevice = ReadConfiguration(port, SIO_LDN_SELECT);
    u8 baseRegister = SIO_RUNTIME_BASE;
    u8 activation;
    u16 base;
    int result = -ENODEV;

    WriteConfiguration(port, SIO_LDN_SELECT, NUVOTON_HWM_LDN);
    base = ReadConfigurationWord(port, baseRegister);

    if (IsBaseInvalid(base))
    {
        // The NCT6701D can publish its hardware-monitor BAR in the alternate register pair.
        baseRegister = 0x64;
        base = ReadConfigurationWord(port, baseRegister);
    }

    // An aligned eight-port window must exclude the legacy PCI configuration ports.
    if (!IsBaseInvalid(base) && !(base & 7) && base != 0x0CF8
     && ReadConfigurationWord(port, baseRegister) == base)
    {
        activation = ReadConfiguration(port, SIO_LDN_ACTIVATE);

        if (activation != 0xFF && !(activation & 1))
        {
            WriteConfiguration(port, SIO_LDN_ACTIVATE, activation | 1);
            activation = ReadConfiguration(port, SIO_LDN_ACTIVATE);
        }

        result = (activation != 0xFF && (activation & 1)) ? 0 : -EIO;
    }

    WriteConfiguration(port, SIO_LDN_SELECT, previousLogicalDevice);

    return result;
}

/**
 * ControlSuperIoConfiguration - Applies a fixed Nuvoton hardware-monitor control operation.
 * @packet: Exact expected Nuvoton identity and the requested operation.
 *
 * Return: Zero on success, or a negative errno for invalid packets, policy denial, or mismatched hardware.
 */
int ControlSuperIoConfiguration(struct blacksharp_sio_configuration_control* packet)
{
    struct resource* region;

    u16 chipID;
    u8 previousLogicalDevice;
    u8 value;

    bool entered;
    int result = -EACCES;

    if (packet->size < sizeof(*packet) || packet->version != 1
     || !IsConfigurationRequestValid(packet->config_index_port, packet->mode)
     || packet->mode != 0
     || (packet->operation != BLACKSHARP_SIO_CONTROL_DISABLE_NUVOTON_HWM_IO_SPACE_LOCK
      && packet->operation != BLACKSHARP_SIO_CONTROL_ENABLE_NCT6701D_HWM)
     || !packet->expected_chip_id || packet->expected_chip_id == 0xFFFF || packet->reserved)
    {
        return -EINVAL;
    }

    if (!s_allowWrites)
    {
        return -EACCES;
    }

    mutex_lock(&s_superIoMutex);
    region = request_muxed_region(packet->config_index_port, 2, "blacksharp_hw");

    if (!region)
    {
        mutex_unlock(&s_superIoMutex);

        return -EBUSY;
    }

    if (!EnterRequestedConfiguration(packet->config_index_port, packet->mode, &entered))
    {
        goto release;
    }

    chipID = ReadConfigurationWord(packet->config_index_port, NUVOTON_DEVICE_ID_HIGH);

    if (chipID == packet->expected_chip_id
     && packet->operation == BLACKSHARP_SIO_CONTROL_ENABLE_NCT6701D_HWM
     && chipID == NUVOTON_NCT6701D)
    {
        result = EnableNct6701DHardwareMonitor(packet->config_index_port);
    }
    else if (chipID == packet->expected_chip_id
     && packet->operation == BLACKSHARP_SIO_CONTROL_DISABLE_NUVOTON_HWM_IO_SPACE_LOCK
     && GetNuvotonVendor(chipID, chipID >> 8) == BLACKSHARP_VENDOR_NUVOTON_WINBOND
     && ContainsUInt16(s_nuvotonLockIDs, ARRAY_SIZE(s_nuvotonLockIDs), chipID))
    {
        // Preserve the selected LDN and the unrelated lock-register bits.
        previousLogicalDevice = ReadConfiguration(packet->config_index_port, SIO_LDN_SELECT);

        WriteConfiguration(packet->config_index_port, SIO_LDN_SELECT, NUVOTON_HWM_LDN);
        value = ReadConfiguration(packet->config_index_port, 0x28);

        if (value & 0x10)
        {
            WriteConfiguration(packet->config_index_port, 0x28, value & ~0x10);
        }

        result = (ReadConfiguration(packet->config_index_port, 0x28) & 0x10) ? -EIO : 0;

        WriteConfiguration(packet->config_index_port, SIO_LDN_SELECT, previousLogicalDevice);
    }

    if (entered)
    {
        ExitRequestedConfiguration(packet->config_index_port, packet->mode);
    }

release:
    release_region(packet->config_index_port, 2);
    mutex_unlock(&s_superIoMutex);

    return result;
}

/**
 * RegisterSuperIoTransport - Reproduces identity and runtime metadata from the kernel detector.
 * @packet: Requested controller identity and transport; receives the canonical snapshot entry.
 *
 * Return: Zero on success, or a negative errno when caller-supplied metadata cannot be reproduced.
 */
int RegisterSuperIoTransport(struct blacksharp_sio_transport_registration* packet)
{
    const struct blacksharp_mainboard_chip_info* requested = &packet->chip;

    struct resource* region;
    struct blacksharp_mainboard_chip_info* chip;

    const u32 knownFlags = BLACKSHARP_CHIP_HAS_CONFIG_PORT | BLACKSHARP_CHIP_HAS_RUNTIME_IO
        | BLACKSHARP_CHIP_HAS_BANKED_RUNTIME_IO | BLACKSHARP_CHIP_RUNTIME_USES_ESIO_MUTEX
        | BLACKSHARP_CHIP_RUNTIME_USES_DIRECT_IO;

    u32 index;
    u16 base;
    bool entered;

    int result = -EACCES;

    if (packet->size < sizeof(*packet) || packet->version != 1 || packet->reserved
     || requested->size < sizeof(*requested) || requested->version != 1 || requested->reserved
     || !IsConfigurationRequestValid(requested->config_index_port, 0)
     || requested->config_data_port != requested->config_index_port + 1
     || !(requested->flags & BLACKSHARP_CHIP_HAS_CONFIG_PORT) || (requested->flags & ~knownFlags)
     || !requested->raw_chip_id || requested->raw_chip_id == 0xFFFFFFFFU
     || requested->access_kind < BLACKSHARP_ACCESS_SUPERIO_CONFIG_ONLY
     || requested->access_kind > BLACKSHARP_ACCESS_SUPERIO_BANKED)
    {
        return -EINVAL;
    }

    mutex_lock(&s_superIoMutex);

    // Use the existing detector's allowlist, not user-authored ports, offsets, or banks.
    s_readOnlyProbe = true;

    ProbeConfigurationPort(requested->config_index_port);
    s_readOnlyProbe = false;

    for (index = 0; index < s_chipCount; ++index)
    {
        chip = &s_chips[index];

        if (chip->vendor != requested->vendor || chip->raw_chip_id != requested->raw_chip_id
            || chip->config_index_port != requested->config_index_port)
        {
            continue;
        }

        if (requested->access_kind != BLACKSHARP_ACCESS_SUPERIO_CONFIG_ONLY
         && (chip->access_kind != requested->access_kind || chip->base_address != requested->base_address
          || chip->logical_device_number != requested->logical_device_number
          || chip->runtime_address_register != requested->runtime_address_register
          || chip->runtime_index_port != requested->runtime_index_port
          || chip->runtime_data_port != requested->runtime_data_port
          || chip->runtime_bank_port != requested->runtime_bank_port
          || chip->bank_select_register != requested->bank_select_register
          || (chip->flags & knownFlags) != requested->flags))
        {
            break;
        }

        region = request_muxed_region(chip->config_index_port, 2, "blacksharp_hw");

        if (!region)
        {
            result = -EBUSY;

            break;
        }

        if (!EnterChipConfiguration(chip, &entered))
        {
            release_region(chip->config_index_port, 2);
            result = -ENODEV;

            break;
        }

        // Re-read the live LDN base even when a matching snapshot already exists.
        base = chip->base_address;

        if (requested->access_kind != BLACKSHARP_ACCESS_SUPERIO_CONFIG_ONLY)
        {
            base = ReadLogicalDeviceBase(chip->config_index_port, chip->logical_device_number,
                chip->runtime_address_register, NULL);
        }

        ExitChipConfiguration(chip, entered);

        release_region(chip->config_index_port, 2);

        if (requested->access_kind != BLACKSHARP_ACCESS_SUPERIO_CONFIG_ONLY
         && base != chip->base_address && (base & 0xFFF8U) != chip->base_address)
        {
            result = -ENODEV;

            break;
        }

        packet->chip_index = index;
        packet->chip = *chip;

        result = 0;

        break;
    }

    mutex_unlock(&s_superIoMutex);

    return result;
}
