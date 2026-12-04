// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Checks whether Linux already exposes any I2C character device.
/// </summary>
/// <returns>Whether an entry in /dev starts with i2c-.</returns>
bool has_i2c_device_node()
{
    const std::filesystem::path root("/dev");
    std::error_code ec;

    // Look for names with the I2C device prefix in /dev.
    for (const auto& entry : std::filesystem::directory_iterator(root, ec))
    {
        if (entry.path().filename().string().rfind("i2c-", 0) == 0)
        {
            return true;
        }
    }

    return false;
}

/// <summary>
/// Runs modprobe for i2c-dev once as root when no I2C device node is visible.
/// </summary>
void try_load_i2c_dev_module()
{
    static std::once_flag loadOnce;

    std::call_once(
        loadOnce,
        []
        {
            if (::geteuid() != 0 || has_i2c_device_node())
            {
                return;
            }

            const char* modprobePath = nullptr;

            if (::access("/usr/sbin/modprobe", X_OK) == 0)
            {
                modprobePath = "/usr/sbin/modprobe";
            }
            else if (::access("/sbin/modprobe", X_OK) == 0)
            {
                modprobePath = "/sbin/modprobe";
            }

            if (modprobePath == nullptr)
            {
                return;
            }

            const auto child = ::fork();

            if (child == 0)
            {
                const int nullFd = ::open("/dev/null", O_WRONLY | O_CLOEXEC);

                if (nullFd >= 0)
                {
                    ::dup2(nullFd, STDOUT_FILENO);
                    ::dup2(nullFd, STDERR_FILENO);
                    ::close(nullFd);
                }

                ::execl(
                    modprobePath,
                    "modprobe",
                    "i2c-dev",
                    static_cast<char*>(nullptr));
                ::_exit(127);
            }

            if (child < 0)
            {
                return;
            }

            int status = 0;

            // Poll modprobe for exit in 25-millisecond intervals.
            for (int attempt = 0; attempt < 40; ++attempt)
            {
                const auto result = ::waitpid(child, &status, WNOHANG);

                if (result == child || result < 0)
                {
                    return;
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }

            ::kill(child, SIGKILL);
            ::waitpid(child, &status, 0);
        });
}

/// <summary>
/// Enumerates Linux I2C adapters and associates them with their PCI identities.
/// </summary>
/// <returns>The discovered adapter descriptors in deterministic bus order.</returns>
std::vector<I2CAdapter> discover_i2c_adapters()
{
    try_load_i2c_dev_module();

    std::vector<I2CAdapter> adapters;

    const std::array<std::filesystem::path, 2> roots =
    {
        std::filesystem::path("/sys/bus/i2c/devices"),
        std::filesystem::path("/sys/class/i2c-dev"),
    };

    // Collect registered I2C adapters from both standard sysfs directories.
    for (const auto& root : roots)
    {
        std::error_code ec;

        if (!std::filesystem::exists(root, ec))
        {
            continue;
        }

        // Match each I2C adapter to the PCI function that owns it.
        for (const auto& entry : std::filesystem::directory_iterator(root, ec))
        {
            const auto entryName = entry.path().filename().string();

            if (entryName.rfind("i2c-", 0) != 0)
            {
                continue;
            }

            unsigned long busNumber = 0;

            try
            {
                busNumber = std::stoul(entryName.substr(4));
            }
            catch (...)
            {
                continue;
            }

            if (busNumber >= SkylakeIMCIndexFlag
             || std::any_of(
                    adapters.begin(),
                    adapters.end(),
                    [busNumber](const I2CAdapter& adapter)
                    {
                        return adapter.BusNumber == busNumber;
                    }))
            {
                continue;
            }

            auto pciPath = find_pci_parent(entry.path() / "device");

            if (pciPath.empty())
            {
                pciPath = find_pci_parent(entry.path());
            }

            if (pciPath.empty())
            {
                continue;
            }

            std::uint32_t classCode = 0;
            std::uint32_t vendorID  = 0;
            std::uint32_t deviceID  = 0;

            if (!parse_hex_file(pciPath / "vendor", vendorID)
             || !parse_hex_file(pciPath / "device", deviceID))
            {
                continue;
            }

            if (vendorID != PciVendorIdentifiers::IntelVendorID
             && vendorID != PciVendorIdentifiers::AmdVendorID
             && vendorID != PciVendorIdentifiers::AtiVendorID)
            {
                continue;
            }

            // Exclude the Skylake IMC from the generic I2C adapter list.
            if ((vendorID == PciVendorIdentifiers::IntelVendorID && deviceID == SMBusSkylakeIMCHardware::PCIDeviceID)
             || !parse_hex_file(pciPath / "class", classCode)
             || (classCode & 0xFFFFFFu) != 0x0C0500u)
            {
                continue;
            }

            I2CAdapter adapter;

            adapter.BusNumber        = static_cast<unsigned int>(busNumber);
            adapter.DevicePath       = "/dev/" + entryName;
            adapter.PciPath          = pciPath.string();
            adapter.Name             = read_text_file(entry.path() / "name");
            adapter.IsBlackSharpI801 = adapter.Name.rfind("BlackSharp I801 adapter", 0) == 0;
            adapter.VendorID         = static_cast<std::uint16_t>(vendorID);
            adapter.DeviceID         = static_cast<std::uint16_t>(deviceID);

            parse_pci_address(pciPath.filename().string(), adapter.PciAddress);

            int ignoredError = 0;

            read_binary_at(
                (pciPath / "config").string(),
                0x04,
                &adapter.PciCommand,
                sizeof(adapter.PciCommand),
                ignoredError);

            if (adapter.VendorID == PciVendorIdentifiers::IntelVendorID)
            {
                std::uint8_t hostConfiguration = 0;

                if (read_binary_at(
                        (pciPath / "config").string(),
                        0x40,
                        &hostConfiguration,
                        sizeof(hostConfiguration),
                        ignoredError))
                {
                    adapter.HasSpdWriteProtection = (hostConfiguration & (1u << 4)) != 0;
                }
            }

            adapters.push_back(std::move(adapter));
        }
    }

    std::vector<std::string> blackSharpI801PciPaths;

    // Collect the PCI paths of BlackSharp I2C adapters.
    for (const auto& adapter : adapters)
    {
        if (adapter.IsBlackSharpI801)
        {
            blackSharpI801PciPaths.push_back(adapter.PciPath);
        }
    }

    adapters.erase(
        std::remove_if(
            adapters.begin(),
            adapters.end(),
            [&blackSharpI801PciPaths](const I2CAdapter& adapter)
            {
                if (adapter.IsBlackSharpI801)
                {
                    return false;
                }

                return std::find(
                    blackSharpI801PciPaths.begin(),
                    blackSharpI801PciPaths.end(),
                    adapter.PciPath) != blackSharpI801PciPaths.end();
            }),
        adapters.end());

    std::sort(
        adapters.begin(),
        adapters.end(),
        [](const I2CAdapter& left, const I2CAdapter& right)
        {
            return left.BusNumber < right.BusNumber;
        });

    return adapters;
}

/// <summary>
/// Writes direct IMC and Linux I2C controller descriptors to the SMBus identification buffer.
/// </summary>
/// <param name="output">The identification buffer, or null to query the required size.</param>
/// <param name="outputSize">The buffer capacity in bytes.</param>
/// <param name="bytesReturned">Receives the byte count required for all descriptors.</param>
/// <param name="error">Receives zero or the buffer-size error.</param>
/// <returns>Whether the descriptors fit in the supplied buffer or no controllers were found.</returns>
bool handle_smbus_identify(
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    const auto imcAdapters = discover_skylake_imc_adapters();
    const auto adapters = discover_i2c_adapters();
    const auto requiredSize = (imcAdapters.size() + adapters.size()) * sizeof(SMBusIdentificationResult);

    bytesReturned = static_cast<std::uint32_t>(requiredSize);

    if (requiredSize == 0)
    {
        error = 0;

        return true;
    }

    if (output == nullptr || outputSize < requiredSize)
    {
        error = ErrorMoreData;

        return false;
    }

    auto* results = static_cast<SMBusIdentificationResult*>(output);

    std::copy(imcAdapters.begin(), imcAdapters.end(), results);
    results += imcAdapters.size();

    // Serialize each legacy I2C adapter after the direct IMC channels.
    for (std::size_t index = 0; index < adapters.size(); ++index)
    {
        const auto& adapter = adapters[index];
        auto& result = results[index];

        std::memset(&result, 0, sizeof(result));

        result.Descriptor.VendorID      = adapter.VendorID;
        result.Descriptor.DeviceID      = adapter.DeviceID;

        if (adapter.VendorID == PciVendorIdentifiers::IntelVendorID)
        {
            result.Descriptor.Type          = SMBusType::I801_Any;
            result.Descriptor.PCIBaseOffset = 0x20;
        }
        else
        {
            result.Descriptor.Type          = SMBusType::Piix4_Any;
            result.Descriptor.PCIBaseOffset = 0x90;
        }

        const auto name = adapter.Name.empty()
            ? std::string("Linux i2c-") + std::to_string(adapter.BusNumber)
            : adapter.Name;

        const auto nameLength = std::min(
            name.size(),
            sizeof(result.Descriptor.Name) - 1);

        std::memcpy(result.Descriptor.Name, name.data(), nameLength);

        result.PCIAddress            = adapter.PciAddress;
        result.PCICommand            = adapter.PciCommand;
        result.IsIOEnabled           = std::filesystem::exists(adapter.DevicePath);
        result.HasSPDWriteProtection = adapter.HasSpdWriteProtection;
        result.DriverIndex           = static_cast<std::uint32_t>(adapter.BusNumber);
    }

    error = 0;

    return true;
}

/// <summary>
/// Executes one validated SMBus request through a selected Linux I2C adapter.
/// </summary>
bool smbus_transfer(
    const I2CAdapter& adapter,
    SMBusTransferPacket& packet,
    bool write,
    int& error)
{
    const bool receiveByte = packet.AccessKind == SMBusTransferAccessKind::ReceiveByte;

    if (packet.Address > 0x7Fu
     || packet.Command > 0xFFu
     || packet.Length == 0
     || packet.Length > SMBUS_TRANSFER_MAX_LENGTH
     || (receiveByte && (write || packet.Length != sizeof(std::uint8_t) || packet.Command != 0 || packet.Flags != SMBusTransferFlags::None)))
    {
        error = EINVAL;

        return false;
    }

    PciCommandIoGuard pciCommandIoGuard(adapter.PciPath);

    const int fd = ::open(adapter.DevicePath.c_str(), O_RDWR | O_CLOEXEC);

    if (fd < 0)
    {
        error = errno;

        return false;
    }

    if (::ioctl(fd, I2C_SLAVE_FORCE, packet.Address) < 0)
    {
        error = errno;
        ::close(fd);

        return false;
    }

    union i2c_smbus_data data {};
    i2c_smbus_ioctl_data request {};

    request.read_write = write ? I2C_SMBUS_WRITE : I2C_SMBUS_READ;
    request.command    = static_cast<std::uint8_t>(packet.Command);
    request.data       = &data;

    if (receiveByte)
    {
        request.size = I2C_SMBUS_BYTE;
    }
    else if (packet.AccessKind == SMBusTransferAccessKind::ProcessCallRead)
    {
        if (!write || packet.Length != sizeof(std::uint16_t))
        {
            error = EINVAL;
            ::close(fd);

            return false;
        }

        if (!adapter.IsBlackSharpI801)
        {
            error = EOPNOTSUPP;
            ::close(fd);

            return false;
        }

        std::memcpy(&data.word, packet.Data, sizeof(data.word));

        request.read_write = I2C_SMBUS_READ;
        request.size = I2C_SMBUS_PROC_CALL;
    }
    else if (packet.AccessKind != SMBusTransferAccessKind::Default)
    {
        error = EINVAL;
        ::close(fd);

        return false;
    }
    else if (packet.Length == sizeof(std::uint8_t))
    {
        data.byte    = packet.Data[0];
        request.size = I2C_SMBUS_BYTE_DATA;
    }
    else if (packet.Length == sizeof(std::uint16_t))
    {
        std::memcpy(&data.word, packet.Data, sizeof(data.word));

        if ((packet.Flags & SMBusTransferFlags::WordSwap) != 0)
        {
            data.word = static_cast<std::uint16_t>(
                (data.word >> 8) | (data.word << 8));
        }

        request.size = I2C_SMBUS_WORD_DATA;
    }
    else
    {
        data.block[0] = static_cast<std::uint8_t>(packet.Length);
        std::memcpy(data.block + 1, packet.Data, packet.Length);
        request.size = I2C_SMBUS_I2C_BLOCK_DATA;
    }

    auto status = ::ioctl(fd, I2C_SMBUS, &request);

    if (status < 0
     && packet.Length > sizeof(std::uint16_t)
     && packet.AccessKind == SMBusTransferAccessKind::Default)
    {
        data.block[0] = static_cast<std::uint8_t>(packet.Length);
        request.size  = I2C_SMBUS_BLOCK_DATA;
        status        = ::ioctl(fd, I2C_SMBUS, &request);
    }

    const auto transferError = errno;

    ::close(fd);

    if (status < 0)
    {
        error = transferError;

        return false;
    }

    if (!write)
    {
        if (packet.Length == sizeof(std::uint8_t))
        {
            packet.Data[0] = data.byte;
        }
        else if (packet.Length == sizeof(std::uint16_t))
        {
            auto value = data.word;

            if ((packet.Flags & SMBusTransferFlags::WordSwap) != 0)
            {
                value = static_cast<std::uint16_t>(
                    (value >> 8) | (value << 8));
            }

            std::memcpy(packet.Data, &value, sizeof(value));
        }
        else
        {
            const auto returnedLength = std::min<std::size_t>(
                data.block[0],
                packet.Length);

            if (returnedLength < packet.Length)
            {
                error = EIO;

                return false;
            }

            std::memcpy(packet.Data, data.block + 1, packet.Length);
        }
    }

    error = 0;

    return true;
}

/// <summary>
/// Selects the Linux I2C adapter associated with the request and executes the transfer.
/// </summary>
/// <param name="packet">The SMBus request and its reply data buffer.</param>
/// <param name="write">Whether the request was submitted as an SMBus write.</param>
/// <param name="error">Receives the Linux error code if the transfer fails.</param>
/// <returns>Whether the I2C adapter completed the transfer.</returns>
bool transfer_i2c_smbus(SMBusTransferPacket& packet, bool write, int& error)
{
    const auto adapters = discover_i2c_adapters();
    const auto adapter = std::find_if(
        adapters.begin(),
        adapters.end(),
        [&packet](const I2CAdapter& candidate)
        {
            return candidate.BusNumber == packet.Index;
        });

    if (adapter == adapters.end())
    {
        error = ENODEV;

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    return smbus_transfer(*adapter, packet, write, error);
}

/// <summary>
/// Dispatches an SMBus request to the controller identified by the packet index.
/// </summary>
/// <param name="input">The SMBus request packet.</param>
/// <param name="inputSize">The available input bytes.</param>
/// <param name="output">The reply buffer, required for reads and optional for writes.</param>
/// <param name="outputSize">The reply buffer capacity in bytes.</param>
/// <param name="write">Whether to write to the SMBus device.</param>
/// <param name="bytesReturned">Receives the reply packet size when the packet is copied.</param>
/// <param name="error">Receives the error code on failure.</param>
/// <returns>Whether the SMBus transfer succeeded.</returns>
bool handle_smbus_transfer(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    SMBusTransferPacket packet {};

    if (input == nullptr || inputSize < sizeof(packet))
    {
        error = EINVAL;

        return false;
    }

    if (!write && (output == nullptr || outputSize < sizeof(packet)))
    {
        error = ENOBUFS;

        return false;
    }

    std::memcpy(&packet, input, sizeof(packet));

    // Route tagged IMC indices to the direct PCI transport.
    if ((packet.Index & SkylakeIMCIndexFlag) != 0)
    {
        std::lock_guard<std::mutex> guard(g_accessMutex);

        if (!transfer_skylake_imc(packet, write, error))
        {
            return false;
        }
    }
    else if (!transfer_i2c_smbus(packet, write, error))
    {
        return false;
    }

    if (output != nullptr && outputSize >= sizeof(packet))
    {
        std::memcpy(output, &packet, sizeof(packet));
        bytesReturned = static_cast<std::uint32_t>(sizeof(packet));
    }
    return true;
}
