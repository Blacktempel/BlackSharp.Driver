// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

/** DoesConfigurationIDMatch - Confirms that the live configuration port still exposes the detected chip. */
static bool DoesConfigurationIDMatch(const struct blacksharp_mainboard_chip_info* chip)
{
    u16 expected = chip->raw_chip_id >> 16;
    u16 actual = ReadConfigurationWord(chip->config_index_port, NUVOTON_DEVICE_ID_HIGH);

    return expected == actual;
}

/**
 * EnterChipConfiguration - Verifies the detected identity against the live chip.
 * @chip: The detected controller description.
 * @entered: Receives true if the successful check opened configuration mode.
 *
 * Return: True if the identity matches. False otherwise.
 */
static bool EnterChipConfiguration(const struct blacksharp_mainboard_chip_info* chip, bool* entered)
{
    u16 keys[] =
    {
        0x8701,
        0x0000,
        0x8761,
        0x8228,
    };

    bool useDouble87[] =
    {
        false,
        true,
        false,
        false,
    };

    size_t i;
    u16 openIteID = ReadOpenSecondaryIteID(chip->config_index_port);

    *entered = false;

    if (openIteID)
    {
        return chip->vendor == BLACKSHARP_VENDOR_ITE && openIteID == (chip->raw_chip_id >> 16);
    }

    // Select the entry sequence for the detected vendor.
    switch (chip->vendor)
    {
        case BLACKSHARP_VENDOR_NATIONAL:
            return ReadConfiguration(chip->config_index_port, 0x20) == (chip->raw_chip_id >> 24);
        case BLACKSHARP_VENDOR_SMSC:
        {
            outb(0x55, chip->config_index_port);
        } break;
        case BLACKSHARP_VENDOR_ITE:
        {
            // ITE families use several historical keys; accept only the key that reveals the snapshotted identity.
            for (i = 0; i < ARRAY_SIZE(keys); ++i)
            {
                EnterIteConfiguration(chip->config_index_port, keys[i], useDouble87[i]);
                if (DoesConfigurationIDMatch(chip))
                {
                    *entered = true;
                    return true;
                }

                ExitIteConfiguration(chip->config_index_port);
            }

            return false;
        }
        case BLACKSHARP_VENDOR_ASPEED:
        {
            EnterStandardConfiguration(chip->config_index_port, 0xA5);
            if (ReadConfiguration(chip->config_index_port, NUVOTON_DEVICE_ID_HIGH) == (chip->raw_chip_id >> 24))
            {
                *entered = true;
                return true;
            }

            ExitStandardConfiguration(chip->config_index_port);

            return false;
        }
        default:
        {
            EnterStandardConfiguration(chip->config_index_port, 0x87);
        } break;
    }

    if (DoesConfigurationIDMatch(chip))
    {
        *entered = true;
        return true;
    }

    ExitStandardConfiguration(chip->config_index_port);

    return false;
}

/**
 * ExitChipConfiguration - Closes a configuration mode opened by EnterChipConfiguration.
 * @chip: The detected controller description.
 * @entered: Whether the identity check opened configuration mode.
 */
static void ExitChipConfiguration(const struct blacksharp_mainboard_chip_info* chip, bool entered)
{
    if (!entered)
    {
        return;
    }

    if (chip->vendor == BLACKSHARP_VENDOR_ITE)
    {
        ExitIteConfiguration(chip->config_index_port);
    }
    else
    {
        ExitStandardConfiguration(chip->config_index_port);
    }
}

/**
 * AccessEsio - Performs one NCT668x transaction using its firmware-shared eSPI semaphore.
 * @chip: Detected controller transport.
 * @bank: Runtime register bank.
 * @index: Runtime register index.
 * @value: Write input or read output.
 * @write: true for a write and false for a read.
 *
 * Return: Zero on success or a negative errno on resource/semaphore failure.
 */
static int AccessEsio(const struct blacksharp_mainboard_chip_info* chip, u8 bank, u8 index, u8* value, bool write)
{
    struct resource* region;
    unsigned long interruptFlags;
    int elapsed;

    region = request_muxed_region(chip->runtime_bank_port, 3, "blacksharp_hw");
    if (!region)
    {
        return -EBUSY;
    }

    // Firmware owns the same window until it writes 0xFF. Bound the wait so a stuck EC cannot hang user space.
    for (elapsed = 0; elapsed < 60; ++elapsed)
    {
        if (inb(chip->runtime_bank_port) == NUVOTON_ESIO_RELEASED)
        {
            break;
        }

        msleep(1);
    }

    if (elapsed == 60)
    {
        release_region(chip->runtime_bank_port, 3);

        return -ETIMEDOUT;
    }

    // Bank, index and data form one indivisible port sequence on the local CPU.
    local_irq_save(interruptFlags);
    outb(bank, chip->runtime_bank_port);
    outb(index, chip->runtime_index_port);
    if (write)
    {
        outb(*value, chip->runtime_data_port);
    }
    else
    {
        *value = inb(chip->runtime_data_port);
    }

    // Always release the firmware semaphore before interrupts and the I/O region are restored.
    outb(NUVOTON_ESIO_RELEASED, chip->runtime_bank_port);
    local_irq_restore(interruptFlags);
    release_region(chip->runtime_bank_port, 3);

    return 0;
}

/** AccessRuntime - Routes one validated transaction to the controller's recorded runtime transport. */
static int AccessRuntime(
    const struct blacksharp_mainboard_chip_info* chip,
    u8 bank,
    u8 index,
    u16 flags,
    u8* value,
    bool write)
{
    u8 previousBank = 0;
    int result;

    // Transport selection comes only from the kernel-owned detection snapshot, never from the user packet.
    if (chip->access_kind == BLACKSHARP_ACCESS_ACPI_EC)
    {
#if IS_ENABLED(CONFIG_ACPI_EC)
        if (flags & BLACKSHARP_REGISTER_USE_INDEX_BYTE)
        {
            // The indexed EC mode accepts the standard read command and takes its address from the bank byte.
            if (write || index != BLACKSHARP_ACPI_EC_READ_COMMAND)
            {
                return -EOPNOTSUPP;
            }

            return ec_read(bank, value);
        }

        if (flags & BLACKSHARP_REGISTER_USE_BANK)
        {
            // Keep the firmware-selected bank intact even if the sensor read fails.
            result = ec_read(chip->bank_select_register, &previousBank);

            if (result)
            {
                return result;
            }

            result = ec_write(chip->bank_select_register, bank);

            if (result)
            {
                ec_write(chip->bank_select_register, previousBank);
                return result;
            }

            result = write ? ec_write(index, *value) : ec_read(index, value);

            if (ec_write(chip->bank_select_register, previousBank) && !result)
            {
                return -EIO;
            }

            return result;
        }

        return write ? ec_write(index, *value) : ec_read(index, value);
#else
        return -EOPNOTSUPP;
#endif
    }

    if (chip->flags & BLACKSHARP_CHIP_RUNTIME_USES_ESIO_MUTEX)
    {
        return AccessEsio(chip, bank, index, value, write);
    }

    if (chip->flags & BLACKSHARP_CHIP_RUNTIME_USES_DIRECT_IO)
    {
        struct resource* region;
        u16 port = chip->base_address + index;

        // Claim only the requested direct register rather than the controller's potentially sparse address range.
        region = request_muxed_region(port, 1, "blacksharp_hw");
        if (!region)
        {
            return -EBUSY;
        }

        if (write)
        {
            outb(*value, port);
        }
        else
        {
            *value = inb(port);
        }

        release_region(port, 1);

        return 0;
    }

    {
        struct resource* region;
        unsigned long interruptFlags;

        region = request_muxed_region(chip->runtime_index_port, 2, "blacksharp_hw");
        if (!region)
        {
            return -EBUSY;
        }

        // Preserve the bank around the transaction because firmware and other drivers may depend on its value.
        local_irq_save(interruptFlags);
        if (flags & BLACKSHARP_REGISTER_USE_BANK)
        {
            outb(chip->bank_select_register, chip->runtime_index_port);
            previousBank = inb(chip->runtime_data_port);
            outb(chip->bank_select_register, chip->runtime_index_port);
            outb(bank, chip->runtime_data_port);
        }

        outb(index, chip->runtime_index_port);
        if (write)
        {
            outb(*value, chip->runtime_data_port);
        }
        else
        {
            *value = inb(chip->runtime_data_port);
        }

        if (flags & BLACKSHARP_REGISTER_USE_BANK)
        {
            outb(chip->bank_select_register, chip->runtime_index_port);
            outb(previousBank, chip->runtime_data_port);
        }

        local_irq_restore(interruptFlags);
        release_region(chip->runtime_index_port, 2);
        result = 0;
    }

    return result;
}

/**
 * AccessSuperIo - Validates and executes one configuration or runtime register transaction.
 * @packet: Versioned request packet containing a snapshot index and register coordinates.
 *
 * Return: Zero on success or a negative errno for invalid policy, stale identity or transport failure.
 */
int AccessSuperIo(struct blacksharp_mainboard_register_access* packet)
{
    const struct blacksharp_mainboard_chip_info* chip;
    struct resource* configurationRegion = NULL;

    bool entered;
    u8 value;
    int result = 0;

    // Reject unknown bits and oversized write values before they can influence any hardware path.
    if (packet->size != sizeof(*packet) || packet->version != BLACKSHARP_HW_ABI_VERSION || packet->reserved
        || packet->space > BLACKSHARP_REGISTER_CONFIGURATION || packet->operation > BLACKSHARP_REGISTER_WRITE
        || packet->flags
               & ~(BLACKSHARP_REGISTER_USE_BANK | BLACKSHARP_REGISTER_USE_ESIO_MUTEX
                   | BLACKSHARP_REGISTER_USE_INDEX_BYTE)
        || (packet->operation == BLACKSHARP_REGISTER_WRITE && packet->value > 0xFFU))
    {
        return -EINVAL;
    }

    // Configuration writes can alter decode ranges and are never part of the public Linux ABI.
    if (packet->space == BLACKSHARP_REGISTER_CONFIGURATION && packet->operation == BLACKSHARP_REGISTER_WRITE)
    {
        return -EACCES;
    }

    if (packet->space == BLACKSHARP_REGISTER_CONFIGURATION && (packet->flags || packet->bank))
    {
        return -EINVAL;
    }

    if (packet->operation == BLACKSHARP_REGISTER_WRITE && !s_allowWrites)
    {
        return -EACCES;
    }

    // Keep the selected chip description stable from index validation through the final port transaction.
    mutex_lock(&s_superIoMutex);
    if (packet->chip_index >= s_chipCount)
    {
        result = -ENOENT;
        goto out;
    }

    chip = &s_chips[packet->chip_index];
    // Direct SMSC-style addresses are exposed read-only because the allowlist cannot constrain register meaning.
    if (packet->operation == BLACKSHARP_REGISTER_WRITE && (chip->flags & BLACKSHARP_CHIP_RUNTIME_USES_DIRECT_IO))
    {
        result = -EACCES;
        goto out;
    }

    if (packet->space == BLACKSHARP_REGISTER_CONFIGURATION)
    {
        if (!(chip->flags & BLACKSHARP_CHIP_HAS_CONFIG_PORT))
        {
            result = -EOPNOTSUPP;
            goto out;
        }

        // Claim the shared configuration pair before sending any vendor unlock key.
        configurationRegion = request_muxed_region(chip->config_index_port, 2, "blacksharp_hw");
        if (!configurationRegion)
        {
            result = -EBUSY;
            goto out;
        }

        if (!EnterChipConfiguration(chip, &entered))
        {
            result = -ENODEV;
            goto out;
        }

        packet->value = ReadConfiguration(chip->config_index_port, packet->register_index);
        ExitChipConfiguration(chip, entered);
        goto out;
    }

    if (!(chip->flags & BLACKSHARP_CHIP_HAS_RUNTIME_IO))
    {
        result = -EOPNOTSUPP;
        goto out;
    }

    if ((packet->flags & BLACKSHARP_REGISTER_USE_BANK) && !(chip->flags & BLACKSHARP_CHIP_HAS_BANKED_RUNTIME_IO))
    {
        result = -EINVAL;
        goto out;
    }

    if ((packet->flags & BLACKSHARP_REGISTER_USE_ESIO_MUTEX)
        && !(chip->flags & BLACKSHARP_CHIP_RUNTIME_USES_ESIO_MUTEX))
    {
        result = -EINVAL;
        goto out;
    }

    if ((packet->flags & BLACKSHARP_REGISTER_USE_INDEX_BYTE)
        && (chip->access_kind != BLACKSHARP_ACCESS_ACPI_EC || packet->operation != BLACKSHARP_REGISTER_READ))
    {
        result = -EINVAL;
        goto out;
    }

    // All policy checks are complete before the first runtime I/O operation is dispatched.
    // Use a byte local so read and write directions share the transport without exposing uninitialized upper bits.
    value = packet->value;
    result = AccessRuntime(chip,
        packet->bank,
        packet->register_index,
        packet->flags,
        &value,
        packet->operation == BLACKSHARP_REGISTER_WRITE);
    if (!result)
    {
        packet->value = value;
    }

out:
    if (configurationRegion)
    {
        // Successful configuration reads already left configuration mode; this releases only the Linux I/O claim.
        release_region(chip->config_index_port, 2);
    }

    mutex_unlock(&s_superIoMutex);

    return result;
}
