// SPDX-License-Identifier: MPL-2.0

bool validate_intel_pci_device(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function,
    bool requireHostBridge,
    int& error)
{
    std::uint16_t vendor = 0;

    if (!read_pci_u16(
            segment,
            bus,
            device,
            function,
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

    if (!requireHostBridge)
    {
        return true;
    }

    std::uint32_t classRegister = 0;

    if (!read_pci_u32(
            segment,
            bus,
            device,
            function,
            0x08,
            classRegister,
            error))
    {
        return false;
    }

    if (((classRegister >> 24) & 0xFF) != 0x06
     || ((classRegister >> 16) & 0xFF) != 0x00)
    {
        error = ENOTSUP;

        return false;
    }

    return true;
}

bool read_mchbar_base(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function,
    std::uint8_t barRegister,
    std::uint64_t& baseAddress,
    int& error)
{
    if (!validate_intel_pci_device(
            segment,
            bus,
            device,
            function,
            true,
            error))
    {
        return false;
    }

    std::uint32_t low = 0;

    if (!read_pci_u32(
            segment,
            bus,
            device,
            function,
            barRegister,
            low,
            error))
    {
        return false;
    }

    if ((low & 1) == 0)
    {
        error = ENODEV;

        return false;
    }

    baseAddress = low;

    if (barRegister == 0x48)
    {
        std::uint32_t high = 0;

        if (!read_pci_u32(
                segment,
                bus,
                device,
                function,
                barRegister + sizeof(low),
                high,
                error))
        {
            return false;
        }

        baseAddress |= static_cast<std::uint64_t>(high) << 32;
    }

    baseAddress &= ~0x7FFFull;

    if (baseAddress == 0)
    {
        error = ENOTSUP;

        return false;
    }

    return true;
}

bool read_pci_bar_base(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function,
    std::uint8_t barRegister,
    std::uint64_t& baseAddress,
    int& error)
{
    if (barRegister < 0x10
     || barRegister > 0x24
     || (barRegister & 3) != 0)
    {
        error = EINVAL;

        return false;
    }

    std::uint32_t low = 0;

    if (!read_pci_u32(
            segment,
            bus,
            device,
            function,
            barRegister,
            low,
            error))
    {
        return false;
    }

    if (low == 0 || low == 0xFFFFFFFF || (low & 1) != 0)
    {
        error = ENOTSUP;

        return false;
    }

    const auto type = (low >> 1) & 3;
    baseAddress = low & 0xFFFFFFF0u;

    if (type == 2)
    {
        if (barRegister > 0x20)
        {
            error = EINVAL;

            return false;
        }

        std::uint32_t high = 0;

        if (!read_pci_u32(
                segment,
                bus,
                device,
                function,
                barRegister + 4,
                high,
                error))
        {
            return false;
        }

        baseAddress |= static_cast<std::uint64_t>(high) << 32;
    }
    else if (type != 0)
    {
        error = ENOTSUP;

        return false;
    }

    if (baseAddress == 0
     || baseAddress == 0xFFFFFFFFFFFFFFF0ull)
    {
        error = ENOTSUP;

        return false;
    }

    return true;
}

bool wait_for_physical_mailbox(
    std::uint64_t commandAddress,
    std::uint32_t timeoutMicroseconds,
    std::uint32_t& statusValue,
    int& error)
{
    const auto timeout = clamp_timeout(timeoutMicroseconds);

    for (std::uint32_t elapsed = 0; elapsed < timeout; elapsed += 10)
    {
        if (!read_physical_u32(commandAddress, statusValue, error))
        {
            return false;
        }

        if ((statusValue & IntelMailboxBusyMask) == 0)
        {
            return true;
        }

        delay_microseconds(10);
    }

    error = ETIMEDOUT;

    return false;
}

bool execute_physical_mailbox(
    std::uint64_t dataAddress,
    std::uint64_t commandAddress,
    std::uint32_t command,
    std::uint32_t timeoutMicroseconds,
    bool write,
    std::uint32_t& data,
    std::uint32_t& statusValue,
    int& error)
{
    if (!wait_for_physical_mailbox(
            commandAddress,
            timeoutMicroseconds,
            statusValue,
            error)
     || !write_physical_u32(
            dataAddress,
            write ? data : 0,
            error))
    {
        return false;
    }

    std::uint32_t verify = 0;

    if (!read_physical_u32(dataAddress, verify, error)
     || verify != (write ? data : 0))
    {
        if (error == 0)
        {
            error = EBADMSG;
        }

        return false;
    }

    if (!write_physical_u32(
            commandAddress,
            command | IntelMailboxBusyMask,
            error)
     || !wait_for_physical_mailbox(
            commandAddress,
            timeoutMicroseconds,
            statusValue,
            error)
     || !read_physical_u32(dataAddress, data, error))
    {
        return false;
    }

    return true;
}

bool wait_for_pci_mailbox(
    const CpuIntelPciMailboxPacket& packet,
    std::uint32_t& statusValue,
    int& error)
{
    const auto timeout = clamp_timeout(packet.TimeoutMicroseconds);

    for (std::uint32_t elapsed = 0; elapsed < timeout; elapsed += 10)
    {
        if (!read_pci_u32(
                packet.Segment,
                packet.Bus,
                packet.Device,
                packet.Function,
                packet.CommandOffset,
                statusValue,
                error))
        {
            return false;
        }

        if ((statusValue & IntelMailboxBusyMask) == 0)
        {
            return true;
        }

        delay_microseconds(10);
    }

    error = ETIMEDOUT;

    return false;
}

bool execute_pci_mailbox(
    CpuIntelPciMailboxPacket& packet,
    bool write,
    int& error)
{
    if (!wait_for_pci_mailbox(packet, packet.Status, error)
     || !write_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            packet.DataOffset,
            write ? packet.Data : 0,
            error))
    {
        return false;
    }

    std::uint32_t verify = 0;

    if (!read_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            packet.DataOffset,
            verify,
            error)
     || verify != (write ? packet.Data : 0))
    {
        if (error == 0)
        {
            error = EBADMSG;
        }

        return false;
    }

    if (!write_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            packet.CommandOffset,
            packet.Command | IntelMailboxBusyMask,
            error)
     || !wait_for_pci_mailbox(packet, packet.Status, error)
     || !read_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            packet.DataOffset,
            packet.Data,
            error))
    {
        return false;
    }

    return true;
}

bool current_cpu_is_intel(int& error)
{
    CpuInfo info;

    if (!query_current_cpu_info(info, error))
    {
        return false;
    }

    if (info.Vendor != CpuVendor::Intel)
    {
        error = ENOTSUP;

        return false;
    }

    return true;
}

bool handle_intel_mchbar_mailbox(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuIntelMchbarMailboxPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (!validate_packet_output<CpuIntelMchbarMailboxPacket>(
            output,
            outputSize,
            error))
    {
        return false;
    }

    if (packet.Segment != 0
     || packet.Device >= 32
     || packet.Function >= 8
     || (packet.BarRegister != 0x44 && packet.BarRegister != 0x48)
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

    std::uint64_t mchbarBase = 0;

    if (!read_mchbar_base(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            packet.BarRegister,
            mchbarBase,
            error)
     || add_overflows(mchbarBase, IntelMchbarMailboxCommandOffset))
    {
        if (error == 0)
        {
            error = EOVERFLOW;
        }

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    if (!execute_physical_mailbox(
            mchbarBase + IntelMchbarMailboxDataOffset,
            mchbarBase + IntelMchbarMailboxCommandOffset,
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

bool validate_intel_pci_mailbox_device(
    const CpuIntelPciMailboxPacket& packet,
    int& error)
{
    std::uint32_t vendorDevice = 0;
    std::uint32_t classRegister = 0;

    if (!read_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            0,
            vendorDevice,
            error)
     || !read_pci_u32(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            0x08,
            classRegister,
            error))
    {
        return false;
    }

    const auto vendor = static_cast<std::uint16_t>(vendorDevice);
    const auto device = static_cast<std::uint16_t>(vendorDevice >> 16);

    if (vendor != IntelVendorID
     || (device != IntelIceLakePcuCr1DeviceID
      && device != IntelXeonPcuCr1DeviceID)
     || static_cast<std::uint8_t>(classRegister >> 24) != 0x08
     || static_cast<std::uint8_t>(classRegister >> 16) != 0x80)
    {
        error = ENOTSUP;

        return false;
    }

    return true;
}

bool handle_intel_pci_mailbox(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuIntelPciMailboxPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (!validate_packet_output<CpuIntelPciMailboxPacket>(
            output,
            outputSize,
            error))
    {
        return false;
    }

    if (packet.Segment != 0
     || packet.Device != 30
     || packet.Function != 1
     || packet.Reserved != 0
     || packet.Reserved2 != 0
     || packet.DataOffset != 0x00A0
     || packet.CommandOffset != 0x00A4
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

    if (!validate_intel_pci_mailbox_device(packet, error))
    {
        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    if (!execute_pci_mailbox(packet, write, error))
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
