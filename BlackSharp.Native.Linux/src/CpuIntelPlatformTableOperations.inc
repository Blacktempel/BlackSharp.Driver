// SPDX-License-Identifier: MPL-2.0

bool find_pcct_subspace(
    std::uint32_t subspaceIndex,
    std::uint64_t& baseAddress,
    std::uint64_t& regionLength,
    int& error)
{
    std::vector<std::uint8_t> table;

    if (!load_acpi_table("PCCT", 0x54434350, table, error))
    {
        return false;
    }

    std::uint32_t currentIndex = 0;
    std::size_t offset = PcctSubspaceOffset;

    while (offset < table.size())
    {
        const auto remaining = table.size() - offset;

        if (remaining < 2)
        {
            error = EBADMSG;

            return false;
        }

        const auto type = table[offset];
        const auto length = table[offset + 1];

        if (length < 2 || length > remaining)
        {
            error = EBADMSG;

            return false;
        }

        if (type == 0 && length >= 24)
        {
            if (currentIndex++ == subspaceIndex)
            {
                std::memcpy(
                    &baseAddress,
                    table.data() + offset + 8,
                    sizeof(baseAddress));
                std::memcpy(
                    &regionLength,
                    table.data() + offset + 16,
                    sizeof(regionLength));

                if (baseAddress == 0 || regionLength == 0)
                {
                    error = EBADMSG;

                    return false;
                }

                return true;
            }
        }

        offset += length;
    }

    error = ENOENT;

    return false;
}

bool handle_pcct_read(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuPcctReadPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (packet.SubspaceIndex >= MaximumPcctSubspaceCount
     || packet.Length == 0
     || packet.Length > MaximumBlockReadLength
     || packet.RegionOffset > MaximumPcctRegionOffset
     || packet.Length > MaximumPcctRegionOffset - packet.RegionOffset
     || output == nullptr
     || outputSize < sizeof(packet)
     || packet.Length > outputSize - sizeof(packet))
    {
        error = EINVAL;

        return false;
    }

    std::uint64_t baseAddress = 0;
    std::uint64_t regionLength = 0;

    if (!find_pcct_subspace(
            packet.SubspaceIndex,
            baseAddress,
            regionLength,
            error)
     || packet.RegionOffset > regionLength
     || packet.Length > regionLength - packet.RegionOffset
     || add_overflows(baseAddress, packet.RegionOffset))
    {
        if (error == 0)
        {
            error = EINVAL;
        }

        return false;
    }

    auto outputBytes = static_cast<std::uint8_t*>(output);

    if (!read_physical_block(
            baseAddress + packet.RegionOffset,
            packet.Length,
            outputBytes + sizeof(packet),
            error))
    {
        return false;
    }

    packet.BytesReturned = packet.Length;
    std::memcpy(output, &packet, sizeof(packet));
    bytesReturned = sizeof(packet) + packet.Length;
    error = 0;

    return true;
}

bool find_dmar_drhd(
    std::uint32_t drhdIndex,
    std::uint64_t& baseAddress,
    int& error)
{
    std::vector<std::uint8_t> table;

    if (!load_acpi_table("DMAR", 0x52414D44, table, error))
    {
        return false;
    }

    std::uint32_t currentIndex = 0;
    std::size_t offset = DmarStructureOffset;

    while (offset < table.size())
    {
        const auto remaining = table.size() - offset;

        if (remaining < 4)
        {
            error = EBADMSG;

            return false;
        }

        std::uint16_t type = 0;
        std::uint16_t length = 0;

        std::memcpy(&type, table.data() + offset, sizeof(type));
        std::memcpy(&length, table.data() + offset + 2, sizeof(length));

        if (length < 4 || length > remaining)
        {
            error = EBADMSG;

            return false;
        }

        if (type == 0
         && length >= 16
         && currentIndex++ == drhdIndex)
        {
            std::memcpy(
                &baseAddress,
                table.data() + offset + 8,
                sizeof(baseAddress));

            if (baseAddress == 0)
            {
                error = EBADMSG;

                return false;
            }

            return true;
        }

        offset += length;
    }

    error = ENOENT;

    return false;
}

bool handle_intel_dmr_mailbox(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuIntelDmrMailboxPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (!validate_packet_output<CpuIntelDmrMailboxPacket>(
            output,
            outputSize,
            error))
    {
        return false;
    }

    if (packet.DrhdIndex >= MaximumDmarDrhdCount
     || packet.Command > 0xFFFF
     || packet.TimeoutMicroseconds > MaximumTimeoutMicroseconds
     || !is_intel_bios_mailbox_command_allowed(
            packet.Mailbox,
            static_cast<std::uint16_t>(packet.Command),
            write)
     || !current_cpu_is_intel(error))
    {
        if (error == 0)
        {
            error = EACCES;
        }

        return false;
    }

    std::uint64_t drhdBase = 0;

    if (!find_dmar_drhd(packet.DrhdIndex, drhdBase, error)
     || add_overflows(drhdBase, IntelDmrMailboxCommandOffset))
    {
        if (error == 0)
        {
            error = EOVERFLOW;
        }

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    if (!execute_physical_mailbox(
            drhdBase + IntelDmrMailboxDataOffset,
            drhdBase + IntelDmrMailboxCommandOffset,
            packet.Command,
            packet.TimeoutMicroseconds,
            write,
            packet.Data,
            packet.Status,
            error))
    {
        return false;
    }

    return write_packet(
        packet,
        output,
        outputSize,
        bytesReturned,
        error);
}

bool find_tpmi_plr_base(
    const CpuTpmiPlrPacket& packet,
    std::uint64_t& plrBase,
    int& error)
{
    std::uint32_t capabilityOffset = TpmiExtendedCapabilityStart;

    while (capabilityOffset >= TpmiExtendedCapabilityStart
        && capabilityOffset + 16 <= TpmiExtendedCapabilityEnd)
    {
        std::uint32_t header = 0;

        if (!read_pci_u32(
                packet.Segment,
                packet.Bus,
                packet.Device,
                packet.Function,
                static_cast<std::uint16_t>(capabilityOffset),
                header,
                error))
        {
            return false;
        }

        if (static_cast<std::uint16_t>(header)
            == TpmiExtendedCapabilityID)
        {
            std::uint32_t dvsecHeader = 0;

            if (!read_pci_u32(
                    packet.Segment,
                    packet.Bus,
                    packet.Device,
                    packet.Function,
                    static_cast<std::uint16_t>(capabilityOffset + 4),
                    dvsecHeader,
                    error))
            {
                return false;
            }

            if (static_cast<std::uint16_t>(dvsecHeader) == TpmiDvsecID)
            {
                std::uint32_t descriptor0 = 0;
                std::uint32_t descriptor1 = 0;

                if (!read_pci_u32(
                        packet.Segment,
                        packet.Bus,
                        packet.Device,
                        packet.Function,
                        static_cast<std::uint16_t>(capabilityOffset + 8),
                        descriptor0,
                        error)
                 || !read_pci_u32(
                        packet.Segment,
                        packet.Bus,
                        packet.Device,
                        packet.Function,
                        static_cast<std::uint16_t>(capabilityOffset + 12),
                        descriptor1,
                        error))
                {
                    return false;
                }

                const auto entryCount = (descriptor0 >> 16) & 0xFF;
                const auto entryStrideDwords =
                    (descriptor0 >> 24) & 0xFF;
                const auto barIndex = descriptor1 & 7;
                const auto tableOffset = descriptor1 >> 3;

                if (entryCount == 0
                 || entryStrideDwords < 2
                 || barIndex > 5)
                {
                    error = EBADMSG;

                    return false;
                }

                const auto tableLength =
                    static_cast<std::uint64_t>(entryCount)
                  * entryStrideDwords
                  * sizeof(std::uint32_t);

                if (tableLength > MaximumBlockReadLength)
                {
                    error = EBADMSG;

                    return false;
                }

                std::uint64_t barBase = 0;

                if (!read_pci_bar_base(
                        packet.Segment,
                        packet.Bus,
                        packet.Device,
                        packet.Function,
                        static_cast<std::uint8_t>(
                            0x10 + barIndex * 4),
                        barBase,
                        error)
                 || add_overflows(barBase, tableOffset))
                {
                    if (error == 0)
                    {
                        error = EOVERFLOW;
                    }

                    return false;
                }

                const auto entryStride =
                    entryStrideDwords * sizeof(std::uint32_t);
                const auto tableAddress = barBase + tableOffset;
                std::uint32_t entryOffset = 0;

                for (std::uint32_t index = 0;
                     index < entryCount;
                     ++index)
                {
                    if (entryOffset > tableLength
                     || tableLength - entryOffset
                        < TpmiEntryHeaderLength
                     || add_overflows(tableAddress, entryOffset))
                    {
                        error = EBADMSG;

                        return false;
                    }

                    std::uint8_t entryHeader[TpmiEntryHeaderLength] { 0 };

                    if (!read_physical_block(
                            tableAddress + entryOffset,
                            sizeof(entryHeader),
                            entryHeader,
                            error))
                    {
                        return false;
                    }

                    if (entryHeader[0] == TpmiPlrEntryType
                     && packet.PlrIndex < entryHeader[1])
                    {
                        const auto blockOffset =
                            static_cast<std::uint16_t>(
                                entryHeader[TpmiEntryBlockOffset])
                          | static_cast<std::uint16_t>(
                                entryHeader[TpmiEntryBlockOffset + 1]
                                << 8);

                        const auto relativeAddress =
                            static_cast<std::uint64_t>(tableOffset)
                          + (static_cast<std::uint64_t>(blockOffset)
                             << 10);

                        if (add_overflows(barBase, relativeAddress))
                        {
                            error = EOVERFLOW;

                            return false;
                        }

                        plrBase = barBase + relativeAddress;

                        return true;
                    }

                    if (index + 1 < entryCount)
                    {
                        if (entryStride > tableLength - entryOffset)
                        {
                            error = EBADMSG;

                            return false;
                        }

                        entryOffset += entryStride;
                    }
                }

                error = ENOENT;

                return false;
            }
        }

        const auto nextOffset = (header >> 20) & 0xFFF;

        if (nextOffset == 0)
        {
            break;
        }

        if ((nextOffset & 3) != 0
         || nextOffset <= capabilityOffset
         || nextOffset >= TpmiExtendedCapabilityEnd)
        {
            error = EBADMSG;

            return false;
        }

        capabilityOffset = nextOffset;
    }

    error = ENOENT;

    return false;
}

bool execute_tpmi_plr(
    std::uint64_t baseAddress,
    std::uint8_t plrIndex,
    bool clear,
    std::uint32_t timeoutMicroseconds,
    std::uint64_t& value0,
    std::uint64_t& value1,
    int& error)
{
    const auto timeout    = clamp_timeout(timeoutMicroseconds);
    std::uint64_t control = 0;
    bool ready            = false;

    for (std::uint32_t elapsed = 0; elapsed < timeout; elapsed += 10)
    {
        if (!read_physical_u64(
                baseAddress + TpmiControlOffset,
                control,
                error))
        {
            return false;
        }

        if ((control & TpmiBusyMask) == 0)
        {
            ready = true;
            break;
        }

        delay_microseconds(10);
    }

    if (!ready)
    {
        error = ETIMEDOUT;

        return false;
    }

    if (clear
     && (!write_physical_u64(
            baseAddress + TpmiValue0Offset,
            0,
            error)
      || !write_physical_u64(
            baseAddress + TpmiValue1Offset,
            0,
            error)))
    {
        return false;
    }

    control =
        TpmiBusyMask
      | (static_cast<std::uint64_t>(plrIndex) << 8)
      | (clear ? 1ull : 0ull);

    if (!write_physical_u64(
            baseAddress + TpmiControlOffset,
            control,
            error))
    {
        return false;
    }

    ready = false;

    for (std::uint32_t elapsed = 0; elapsed < timeout; elapsed += 10)
    {
        if (!read_physical_u64(
                baseAddress + TpmiControlOffset,
                control,
                error))
        {
            return false;
        }

        if ((control & TpmiBusyMask) == 0)
        {
            ready = true;
            break;
        }

        delay_microseconds(10);
    }

    if (!ready)
    {
        error = ETIMEDOUT;

        return false;
    }

    return read_physical_u64(
                baseAddress + TpmiValue0Offset,
                value0,
                error)
        && read_physical_u64(
                baseAddress + TpmiValue1Offset,
                value1,
                error);
}

bool handle_tpmi_plr(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool clear,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuTpmiPlrPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (!validate_packet_output<CpuTpmiPlrPacket>(
            output,
            outputSize,
            error))
    {
        return false;
    }

    if (packet.Segment != 0
     || packet.Device >= 32
     || packet.Function >= 8
     || packet.PlrIndex > MaximumTpmiPlrIndex
     || packet.TimeoutMicroseconds > MaximumTimeoutMicroseconds)
    {
        error = EACCES;

        return false;
    }

    if (!validate_intel_pci_device(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            false,
            error))
    {
        return false;
    }

    std::uint64_t plrBase = 0;

    if (!find_tpmi_plr_base(packet, plrBase, error))
    {
        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    if (!execute_tpmi_plr(
            plrBase,
            packet.PlrIndex,
            clear,
            packet.TimeoutMicroseconds,
            packet.Value0,
            packet.Value1,
            error))
    {
        return false;
    }

    return write_packet(
        packet,
        output,
        outputSize,
        bytesReturned,
        error);
}
