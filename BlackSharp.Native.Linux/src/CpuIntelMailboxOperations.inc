// SPDX-License-Identifier: MPL-2.0

bool is_intel_oc_command_allowed(
    const CpuIntelOcMailboxPacket& packet,
    bool write,
    int& error)
{
    CpuInfo info;

    if (!query_cpu_info(packet.Target, info, error)
     || info.Vendor != CpuVendor::Intel
     || info.Family != 0x06
     || info.Model < 0x2A
     || packet.Domain > 7
     || packet.Parameter > 0x7FFF)
    {
        if (error == 0)
        {
            error = EACCES;
        }

        return false;
    }

    switch (packet.Command)
    {
        case 0x01:
        case 0x02:
        case 0x04:
        case 0x05:
        case 0x0A:
        case 0x10:
        case 0x12:
        case 0x16:
        case 0x18:
        case 0x1A:
        case 0x2A:
        {
            (void)write;
            return true;
        }
        default:
        {
            error = EACCES;
            return false;
        }
    }
}

bool is_intel_bios_mailbox_command_allowed(
    std::uint16_t mailbox,
    std::uint16_t command,
    bool write)
{
    if (mailbox != 0)
    {
        return false;
    }

    switch (command)
    {
        case 0x0019:
        case 0x0022:
        case 0x002E:
        case 0x012E:
        case 0x022E:
        case 0x032E:
        case 0x0301:
        case 0x055E:
        case 0x130A:
        case 0x1237:
        {
            (void)write;

            return true;
        }
        default:
            return false;
    }
}

std::string msr_path(const CpuLogicalProcessorTarget& target)
{
    const auto cpuNumber =
        static_cast<unsigned int>(target.Group) * 64u
      + static_cast<unsigned int>(target.Number);

    return std::string("/dev/cpu/")
         + std::to_string(cpuNumber)
         + "/msr";
}

bool read_msr_target(
    const CpuLogicalProcessorTarget& target,
    std::uint32_t msr,
    std::uint64_t& value,
    int& error)
{
    return read_binary_at(
        msr_path(target),
        msr,
        &value,
        sizeof(value),
        error);
}

bool write_msr_target(
    const CpuLogicalProcessorTarget& target,
    std::uint32_t msr,
    std::uint64_t value,
    int& error)
{
    return write_binary_at(
        msr_path(target),
        msr,
        &value,
        sizeof(value),
        error);
}

bool wait_for_msr_busy_bit(
    const CpuLogicalProcessorTarget& target,
    std::uint32_t msr,
    std::uint64_t busyMask,
    bool busy,
    std::uint32_t timeoutMicroseconds,
    std::uint64_t& value,
    int& error)
{
    const auto timeout = clamp_timeout(timeoutMicroseconds);

    for (std::uint32_t elapsed = 0; elapsed < timeout; elapsed += 10)
    {
        if (!read_msr_target(target, msr, value, error))
        {
            return false;
        }

        if (((value & busyMask) != 0) == busy)
        {
            return true;
        }

        delay_microseconds(10);
    }

    error = ETIMEDOUT;

    return false;
}

bool handle_intel_oc_mailbox(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuIntelOcMailboxPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error)
     || !validate_packet_output<CpuIntelOcMailboxPacket>(
            output,
            outputSize,
            error)
     || !is_intel_oc_command_allowed(packet, write, error))
    {
        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);
    std::uint64_t value = 0;

    if (!wait_for_msr_busy_bit(
            packet.Target,
            MsrIntelOcMailbox,
            IntelOcMailboxBusyMask,
            false,
            packet.TimeoutMicroseconds,
            value,
            error))
    {
        return false;
    }

    const std::uint64_t request =
        IntelOcMailboxBusyMask
      | (static_cast<std::uint64_t>(packet.Command) << 32)
      | (static_cast<std::uint64_t>(packet.Parameter) << 40)
      | (static_cast<std::uint64_t>(packet.Domain) << 56)
      | (write ? packet.Data : 0u);

    if (!write_msr_target(
            packet.Target,
            MsrIntelOcMailbox,
            request,
            error)
     || !wait_for_msr_busy_bit(
            packet.Target,
            MsrIntelOcMailbox,
            IntelOcMailboxBusyMask,
            false,
            packet.TimeoutMicroseconds,
            value,
            error))
    {
        return false;
    }

    packet.Data           = static_cast<std::uint32_t>(value);
    packet.CompletionCode =
        static_cast<std::uint8_t>((value >> 32) & 0xFF);

    if (packet.CompletionCode != 0)
    {
        error = EPROTO;

        return false;
    }

    return write_packet(
        packet,
        output,
        outputSize,
        bytesReturned,
        error);
}

bool handle_intel_bios_mailbox(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuIntelBiosMailboxPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (!validate_packet_output<CpuIntelBiosMailboxPacket>(
            output,
            outputSize,
            error))
    {
        return false;
    }

    CpuInfo info;

    if (!query_cpu_info(packet.Target, info, error)
     || info.Vendor != CpuVendor::Intel
     || info.Family != 0x06
     || !is_intel_bios_mailbox_command_allowed(
            packet.Mailbox,
            packet.Command,
            write))
    {
        if (error == 0)
        {
            error = EACCES;
        }

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);
    std::uint64_t commandValue = 0;

    if (!wait_for_msr_busy_bit(
            packet.Target,
            MsrIntelBiosMailboxCommand,
            IntelMailboxBusyMask,
            false,
            packet.TimeoutMicroseconds,
            commandValue,
            error)
     || !write_msr_target(
            packet.Target,
            MsrIntelBiosMailboxData,
            write ? packet.Data : 0,
            error)
     || !write_msr_target(
            packet.Target,
            MsrIntelBiosMailboxCommand,
            static_cast<std::uint64_t>(packet.Command)
                | IntelMailboxBusyMask,
            error)
     || !wait_for_msr_busy_bit(
            packet.Target,
            MsrIntelBiosMailboxCommand,
            IntelMailboxBusyMask,
            false,
            packet.TimeoutMicroseconds,
            commandValue,
            error))
    {
        return false;
    }

    std::uint64_t data = 0;

    if (!read_msr_target(
            packet.Target,
            MsrIntelBiosMailboxData,
            data,
            error))
    {
        return false;
    }

    packet.Data   = static_cast<std::uint32_t>(data);
    packet.Status = static_cast<std::uint32_t>(commandValue);

    return write_packet(
        packet,
        output,
        outputSize,
        bytesReturned,
        error);
}

bool handle_intel_sideband(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuIntelSidebandPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (!validate_packet_output<CpuIntelSidebandPacket>(
            output,
            outputSize,
            error))
    {
        return false;
    }

    CpuInfo info;

    if (packet.Segment != 0
     || packet.Device >= 32
     || packet.Function >= 8
     || packet.Operation != CpuRegisterOperation::Read
     || packet.Port != 0x04
     || packet.Register > 0x02
     || packet.Length != sizeof(std::uint32_t)
     || !query_cpu_info(packet.Target, info, error)
     || info.Vendor != CpuVendor::Intel
     || info.Family != 0x06)
    {
        if (error == 0)
        {
            error = EACCES;
        }

        return false;
    }

    std::uint16_t vendor = 0;

    if (!read_pci_u16(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            0,
            vendor,
            error))
    {
        return false;
    }

    if (vendor != IntelVendorID)
    {
        error = ENOTSUP;

        return false;
    }

    const auto command =
        (static_cast<std::uint32_t>(packet.Register)
         | ((static_cast<std::uint32_t>(packet.Port) | 0x1000u) << 8))
        << 8;

    std::lock_guard<std::mutex> guard(g_accessMutex);

    if (!write_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            IntelSidebandCommandOffset,
            command,
            error)
     || !read_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            IntelSidebandDataOffset,
            packet.Value,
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
