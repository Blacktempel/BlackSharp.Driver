// SPDX-License-Identifier: MPL-2.0

bool is_amd_smu_register_set_allowed(
    std::uint32_t messageRegister,
    std::uint32_t responseRegister,
    std::uint32_t argumentRegister)
{
    for (const auto& registers : AmdSmuMailboxRegisterSets)
    {
        if (registers.MessageRegister  == messageRegister
         && registers.ResponseRegister == responseRegister
         && registers.ArgumentRegister == argumentRegister)
        {
            return true;
        }
    }

    return false;
}

bool is_amd_smu_register_set_allowed(
    std::uint32_t messageRegister,
    std::uint32_t responseRegister,
    const std::uint32_t (&argumentRegisters)[6])
{
    if (!is_amd_smu_register_set_allowed(
            messageRegister,
            responseRegister,
            argumentRegisters[0]))
    {
        return false;
    }

    for (std::size_t index = 1; index < 6; ++index)
    {
        if (argumentRegisters[index] != argumentRegisters[0] + index * sizeof(std::uint32_t))
        {
            return false;
        }
    }

    return true;
}

bool is_amd_pmt_read_allowed(
    const CpuAmdPmtReadPacket& packet,
    int& error)
{
    CpuInfo info;

    if (!query_current_cpu_info(info, error) || info.Vendor != CpuVendor::Amd)
    {
        if (error == 0)
        {
            error = EACCES;
        }

        return false;
    }

    if (packet.Device >= 32
     || packet.Function >= 8
     || packet.Reserved != 0
     || packet.AddressMessage == 0
     || !is_amd_smu_register_set_allowed(
            packet.MessageRegister,
            packet.ResponseRegister,
            packet.ArgumentRegisters)
     || (packet.MessageRegister & 3) != 0
     || (packet.ResponseRegister & 3) != 0)
    {
        error = EACCES;

        return false;
    }

    // Check each PM table argument register for dword alignment.
    for (std::size_t index = 0; index < 6; ++index)
    {
        if ((packet.ArgumentRegisters[index] & 3) != 0)
        {
            error = EACCES;

            return false;
        }
    }

    if (!AmdSmuCommandPolicy::IsPmtProfileAllowed(info.Family, info.Model, packet))
    {
        error = EACCES;

        return false;
    }

    return true;
}

const AmdPmtMailboxConfiguration* find_amd_pmt_configuration(std::uint16_t deviceID)
{
    for (const auto& configuration : AmdPmtMailboxConfigurations)
    {
        if (configuration.DeviceID == deviceID)
        {
            return &configuration;
        }
    }

    return nullptr;
}

std::uint32_t resolve_amd_pmt_table_length(std::uint32_t version)
{
    for (const auto& entry : AmdPmtVersionLengths)
    {
        if (entry.Version == version)
        {
            return entry.Length;
        }
    }

    return AmdPmtFallbackLength;
}

bool access_amd_pmt_mailbox_register_locked(
    const std::string& configPath,
    std::uint32_t mailboxRegister,
    bool write,
    std::uint32_t& value,
    int& error)
{
    if (!write_binary_at(
            configPath,
            AmdPmtMailboxAddressOffset,
            &mailboxRegister,
            sizeof(mailboxRegister),
            error))
    {
        return false;
    }

    delay_microseconds(10);

    const auto succeeded = write
        ? write_binary_at(
            configPath,
            AmdPmtMailboxDataOffset,
            &value,
            sizeof(value),
            error)
        : read_binary_at(
            configPath,
            AmdPmtMailboxDataOffset,
            &value,
            sizeof(value),
            error);

    if (write && succeeded)
    {
        delay_microseconds(10);
    }

    return succeeded;
}

bool execute_amd_pmt_mailbox_command_locked(
    const std::string& configPath,
    std::uint32_t messageRegister,
    std::uint32_t responseRegister,
    const std::uint32_t argumentRegisters[6],
    std::uint32_t message,
    std::uint32_t arguments[6],
    std::uint32_t& response,
    int& error)
{
    response = 0;

    for (std::uint32_t poll = 0; poll < AmdPmtMailboxPollCount; ++poll)
    {
        if (!access_amd_pmt_mailbox_register_locked(
                configPath,
                responseRegister,
                false,
                response,
                error))
        {
            return false;
        }

        if (response != 0)
        {
            break;
        }

        delay_microseconds(AmdPmtMailboxDelayMicroseconds);
    }

    std::uint32_t zero = 0;

    if (!access_amd_pmt_mailbox_register_locked(
            configPath,
            responseRegister,
            true,
            zero,
            error))
    {
        return false;
    }

    for (std::size_t index = 0; index < 6; ++index)
    {
        auto value = arguments[index];

        if (!access_amd_pmt_mailbox_register_locked(
                configPath,
                argumentRegisters[index],
                true,
                value,
                error))
        {
            return false;
        }
    }

    auto messageValue = message;

    if (!access_amd_pmt_mailbox_register_locked(
            configPath,
            messageRegister,
            true,
            messageValue,
            error))
    {
        return false;
    }

    for (std::uint32_t poll = 0; poll < AmdPmtMailboxPollCount; ++poll)
    {
        response = 0;

        if (!access_amd_pmt_mailbox_register_locked(
                configPath,
                responseRegister,
                false,
                response,
                error))
        {
            return false;
        }

        if (response != 0)
        {
            for (std::size_t index = 0; index < 6; ++index)
            {
                if (!access_amd_pmt_mailbox_register_locked(
                        configPath,
                        argumentRegisters[index],
                        false,
                        arguments[index],
                        error))
                {
                    return false;
                }
            }

            return true;
        }

        delay_microseconds(AmdPmtMailboxDelayMicroseconds);
    }

    error = ETIMEDOUT;

    return false;
}

bool handle_amd_smu(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuAmdSmuPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error)
     || !validate_packet_output<CpuAmdSmuPacket>(
            output,
            outputSize,
            error))
    {
        if (error == 0)
        {
            error = EACCES;
        }

        return false;
    }

    CpuInfo info;

    if (!query_current_cpu_info(info, error) || info.Vendor != CpuVendor::Amd)
    {
        if (error == 0)
        {
            error = ENOTSUP;
        }

        return false;
    }

    if (!AmdSmuCommandPolicy::IsRawCommandAllowed(info.Family, info.Model, packet))
    {
        error = EACCES;
        return false;
    }

    const auto hostBridges = discover_amd_host_bridges();

    if (packet.HostBridgeIndex >= hostBridges.size())
    {
        error = ENODEV;

        return false;
    }

    std::uint32_t vendorDevice = 0;

    if (!read_binary_at(hostBridges[packet.HostBridgeIndex], 0, &vendorDevice, sizeof(vendorDevice), error))
    {
        return false;
    }

    if (static_cast<std::uint16_t>(vendorDevice) != AmdVendorID
     || !AmdSmuCommandPolicy::IsRawCommandHostBridgeAllowed(packet.Message, static_cast<std::uint16_t>(vendorDevice >> 16)))
    {
        error = ENOTSUP;
        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);
    std::uint32_t response = 0;

    if (!access_amd_smn_raw_locked(
            hostBridges[packet.HostBridgeIndex],
            packet.ResponseRegister,
            false,
            response,
            error))
    {
        return false;
    }

    if (response != 0)
    {
        response = 0;

        if (!access_amd_smn_raw_locked(
                hostBridges[packet.HostBridgeIndex],
                packet.ResponseRegister,
                true,
                response,
                error))
        {
            return false;
        }
    }

    // Write the supplied arguments and clear the unused mailbox registers.
    for (std::uint32_t index = 0; index < sizeof(packet.Arguments) / sizeof(packet.Arguments[0]); ++index)
    {
        auto argument = index < packet.ArgumentCount ? packet.Arguments[index] : 0;

        if (!access_amd_smn_raw_locked(
                hostBridges[packet.HostBridgeIndex],
                packet.ArgumentRegister + index * sizeof(std::uint32_t),
                true,
                argument,
                error))
        {
            return false;
        }
    }

    auto message = packet.Message;

    if (!access_amd_smn_raw_locked(
            hostBridges[packet.HostBridgeIndex],
            packet.MessageRegister,
            true,
            message,
            error))
    {
        return false;
    }

    const auto timeout = clamp_timeout(packet.TimeoutMicroseconds);
    bool completed = false;

    // Poll the SMU response register for a nonzero response at ten-microsecond intervals.
    for (std::uint32_t elapsed = 0; elapsed < timeout; elapsed += 10)
    {
        response = 0;

        if (!access_amd_smn_raw_locked(
                hostBridges[packet.HostBridgeIndex],
                packet.ResponseRegister,
                false,
                response,
                error))
        {
            return false;
        }

        if (response != 0)
        {
            completed = true;
            break;
        }

        delay_microseconds(10);
    }

    if (!completed)
    {
        error = ETIMEDOUT;

        return false;
    }

    // Read each requested result dword into the packet's argument array.
    for (std::uint32_t index = 0; index < packet.ResultCount; ++index)
    {
        if (!access_amd_smn_raw_locked(
                hostBridges[packet.HostBridgeIndex],
                packet.ArgumentRegister + index * sizeof(std::uint32_t),
                false,
                packet.Arguments[index],
                error))
        {
            return false;
        }
    }

    packet.Response = response;

    return write_packet(
        packet,
        output,
        outputSize,
        bytesReturned,
        error);
}

bool handle_amd_pmt_configuration(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuAmdPmtConfigurationPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error))
    {
        return false;
    }

    if (!validate_packet_output<CpuAmdPmtConfigurationPacket>(
            output,
            outputSize,
            error)
     || packet.Reserved != 0)
    {
        if (error == 0)
        {
            error = EINVAL;
        }

        return false;
    }

    const auto hostBridges = discover_amd_host_bridges();

    if (packet.HostBridgeIndex >= hostBridges.size())
    {
        error = ENODEV;

        return false;
    }

    std::uint32_t vendorDevice = 0;

    if (!read_binary_at(
            hostBridges[packet.HostBridgeIndex],
            0,
            &vendorDevice,
            sizeof(vendorDevice),
            error))
    {
        return false;
    }

    const auto vendorID      = static_cast<std::uint16_t>(vendorDevice);
    const auto deviceID      = static_cast<std::uint16_t>(vendorDevice >> 16);
    const auto configuration = find_amd_pmt_configuration(deviceID);

    if (vendorID != AmdVendorID || configuration == nullptr)
    {
        error = ENOTSUP;

        return false;
    }

    if (!parse_pci_config_path(
            hostBridges[packet.HostBridgeIndex],
            packet.Bus,
            packet.Device,
            packet.Function))
    {
        error = EBADMSG;

        return false;
    }

    packet.VendorID         = vendorID;
    packet.DeviceID         = deviceID;
    packet.MessageRegister  = configuration->MessageRegister;
    packet.ResponseRegister = configuration->ResponseRegister;

    std::memcpy(
        packet.ArgumentRegisters,
        configuration->ArgumentRegisters,
        sizeof(packet.ArgumentRegisters));

    return write_packet(
        packet,
        output,
        outputSize,
        bytesReturned,
        error);
}

bool handle_amd_pmt_read(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuAmdPmtReadPacket packet { 0 };

    if (!read_packet(input, inputSize, packet, error)
     || !is_amd_pmt_read_allowed(packet, error))
    {
        return false;
    }

    if (output == nullptr || outputSize < sizeof(packet))
    {
        error = ENOBUFS;

        return false;
    }

    const auto configPath = pci_config_path(
        0,
        packet.Bus,
        packet.Device,
        packet.Function);

    std::uint32_t vendorDevice = 0;
    std::uint32_t classRegister = 0;

    if (!read_binary_at(
            configPath,
            0,
            &vendorDevice,
            sizeof(vendorDevice),
            error)
     || !read_binary_at(
            configPath,
            0x08,
            &classRegister,
            sizeof(classRegister),
            error))
    {
        return false;
    }

    const auto configuration =
        find_amd_pmt_configuration(
            static_cast<std::uint16_t>(vendorDevice >> 16));

    if (static_cast<std::uint16_t>(vendorDevice) != AmdVendorID
     || ((classRegister >> 24) & 0xFF) != 0x06
     || ((classRegister >> 16) & 0xFF) != 0x00
     || configuration == nullptr
     || configuration->MessageRegister != packet.MessageRegister
     || configuration->ResponseRegister != packet.ResponseRegister
     || std::memcmp(
            configuration->ArgumentRegisters,
            packet.ArgumentRegisters,
            sizeof(packet.ArgumentRegisters)) != 0)
    {
        error = EACCES;

        return false;
    }

    packet.TableLength     = AmdPmtFallbackLength;
    packet.RetryCount      = 0;
    packet.TableVersion    = 0;
    packet.PhysicalAddress = 0;
    packet.Response        = 0;
    packet.BytesReturned   = 0;

    std::lock_guard<std::mutex> guard(g_accessMutex);

    std::uint32_t arguments[6] { 0 };
    std::uint32_t response        = 0;
    std::uint64_t physicalAddress = 0;
    bool sequenceCompleted        = false;

    for (std::uint32_t retry = 0; retry < AmdPmtMaximumAttempts; ++retry)
    {
        packet.RetryCount = retry;
        bool sequenceSucceeded = true;

        const auto executeCommand =
            [&](std::uint32_t message, std::uint32_t argument)
            {
                std::memset(arguments, 0, sizeof(arguments));
                arguments[0] = argument;

                if (!execute_amd_pmt_mailbox_command_locked(
                        configPath,
                        packet.MessageRegister,
                        packet.ResponseRegister,
                        packet.ArgumentRegisters,
                        message,
                        arguments,
                        response,
                        error))
                {
                    packet.Response = response;

                    return false;
                }

                packet.Response = response;

                if (response != AmdPmtSuccessResponse)
                {
                    error = EPROTO;

                    return false;
                }

                return true;
            };

        if (packet.EnableMessage != 0)
        {
            sequenceSucceeded = executeCommand(packet.EnableMessage, 0);

            if (sequenceSucceeded)
            {
                delay_microseconds(AmdPmtEnableDelayMicroseconds);
            }
        }

        if (sequenceSucceeded && packet.VersionMessage != 0)
        {
            sequenceSucceeded = executeCommand(packet.VersionMessage, 0);

            if (sequenceSucceeded)
            {
                packet.TableVersion = arguments[0];
                packet.TableLength = resolve_amd_pmt_table_length(packet.TableVersion);
            }
        }

        if (sequenceSucceeded && packet.TransferMessage != 0)
        {
            sequenceSucceeded = executeCommand(
                packet.TransferMessage,
                packet.TransferArgument);
        }

        if (sequenceSucceeded && packet.SetMessage != 0)
        {
            sequenceSucceeded = executeCommand(
                packet.SetMessage,
                packet.SetArgument);
        }

        if (sequenceSucceeded)
        {
            sequenceSucceeded = executeCommand(
                packet.AddressMessage,
                packet.AddressArgument);
        }

        if (sequenceSucceeded)
        {
            physicalAddress =
                static_cast<std::uint64_t>(arguments[0])
              | (static_cast<std::uint64_t>(arguments[1]) << 32);

            if (physicalAddress == 0)
            {
                error = EPROTO;
                sequenceSucceeded = false;
            }
        }

        if (sequenceSucceeded)
        {
            sequenceCompleted = true;
            break;
        }
    }

    if (!sequenceCompleted)
    {
        packet.RetryCount = AmdPmtMaximumAttempts;

        return false;
    }

    const auto requiredOutputSize =
        sizeof(packet) + static_cast<std::size_t>(packet.TableLength);

    if (requiredOutputSize < sizeof(packet)
     || outputSize < requiredOutputSize)
    {
        error = ENOBUFS;

        return false;
    }

    packet.PhysicalAddress = physicalAddress;
    auto outputBytes = static_cast<std::uint8_t*>(output);

    if (!read_pmt_physical_block(
            physicalAddress,
            packet.TableLength,
            outputBytes + sizeof(packet),
            error))
    {
        return false;
    }

    packet.BytesReturned = packet.TableLength;
    std::memcpy(output, &packet, sizeof(packet));

    bytesReturned = static_cast<std::uint32_t>(requiredOutputSize);
    error = 0;

    return true;
}
