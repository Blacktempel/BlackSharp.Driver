// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Locates the PCI functions enumerated by Linux.
/// </summary>
const std::filesystem::path SkylakeIMCPCIDevicesPath("/sys/bus/pci/devices");

/// <summary>
/// Separates direct IMC controller indices from Linux I2C bus numbers.
/// </summary>
constexpr std::uint32_t SkylakeIMCIndexFlag = 1u << 31;

/// <summary>
/// Identifies one IMC channel by its canonical PCI function path and channel number.
/// </summary>
struct SkylakeIMCAdapter
{
    /// <summary>
    /// Retains the PCI function path, including its domain.
    /// </summary>
    std::filesystem::path PCIPath;

    /// <summary>
    /// Selects a register bank within the IMC.
    /// </summary>
    unsigned int Channel;
};

/// <summary>
/// Retains index assignments for previously identified IMC channels under the native access mutex.
/// </summary>
std::vector<SkylakeIMCAdapter> g_skylakeIMCAdapters;

/// <summary>
/// Owns one open PCI function directory or configuration descriptor.
/// </summary>
class SkylakeIMCDescriptor
{
public:
    /// <summary>
    /// Takes ownership of an open descriptor.
    /// </summary>
    /// <param name="descriptor">The open descriptor, or a negative value when opening failed.</param>
    explicit SkylakeIMCDescriptor(int descriptor) noexcept
        : _descriptor(descriptor)
    {
    }

    /// <summary>
    /// Closes the owned descriptor.
    /// </summary>
    ~SkylakeIMCDescriptor()
    {
        if (_descriptor >= 0)
        {
            ::close(_descriptor);
        }
    }

    SkylakeIMCDescriptor(const SkylakeIMCDescriptor&) = delete;

    SkylakeIMCDescriptor& operator=(const SkylakeIMCDescriptor&) = delete;

    /// <summary>
    /// Gets the stored file descriptor.
    /// </summary>
    /// <returns>The file descriptor, or a negative value if opening failed.</returns>
    int get() const noexcept
    {
        return _descriptor;
    }

private:
    /// <summary>
    /// Stores the descriptor closed by this object.
    /// </summary>
    int _descriptor;
};

/// <summary>
/// Checks whether the pinned PCI function has a bound kernel driver.
/// </summary>
/// <param name="directory">The open PCI function directory.</param>
/// <param name="error">Receives the Linux error code if the device is bound or the check fails.</param>
/// <returns>Whether the kernel driver link is absent.</returns>
bool check_skylake_imc_unbound(int directory, int& error)
{
    struct stat status {};

    if (::fstatat(directory, "driver", &status, AT_SYMLINK_NOFOLLOW) == 0)
    {
        error = EBUSY;

        return false;
    }

    if (errno != ENOENT)
    {
        error = errno;

        return false;
    }

    return true;
}

/// <summary>
/// Checks for existing Linux I2C adapters under the PCI function.
/// </summary>
/// <param name="pciPath">The canonical PCI function directory.</param>
/// <param name="error">Receives the Linux error code if direct access cannot be used.</param>
/// <returns>Whether enumeration succeeded and found no attached I2C adapter.</returns>
bool check_skylake_imc_adapter_ownership(const std::filesystem::path& pciPath, int& error)
{
    std::error_code directoryError;

    auto entry = std::filesystem::directory_iterator(pciPath, directoryError);
    const auto end = std::filesystem::directory_iterator();

    // Scan the PCI function's children for a registered I2C adapter.
    for (; !directoryError && entry != end; entry.increment(directoryError))
    {
        if (entry->path().filename().string().rfind("i2c-", 0) == 0)
        {
            error = EBUSY;

            return false;
        }
    }

    if (directoryError)
    {
        error = directoryError.value();

        return false;
    }

    return true;
}

/// <summary>
/// Distinguishes a PCI access error from a DIMM failing to acknowledge an SMBus request.
/// </summary>
/// <param name="error">The error returned by a PCI file operation.</param>
/// <returns>The PCI error, with SMBus no-device codes mapped to an I/O error.</returns>
int skylake_imc_pci_error(int error)
{
    if (error == ENODEV || error == ENXIO || error == EREMOTEIO)
    {
        return EIO;
    }

    return error;
}

/// <summary>
/// Reads a complete register from the pinned PCI configuration descriptor.
/// </summary>
/// <param name="config">The open PCI configuration descriptor.</param>
/// <param name="offset">The register offset in bytes.</param>
/// <param name="value">Receives the little-endian PCI register value.</param>
/// <param name="error">Receives the Linux error code if the read fails.</param>
/// <returns>Whether the complete register was read.</returns>
bool read_skylake_imc_register(int config, std::uint32_t offset, std::uint32_t& value, int& error)
{
    std::uint8_t data[sizeof(value)] {};

    if (!read_binary_descriptor_at(config, offset, data, sizeof(data), error))
    {
        error = skylake_imc_pci_error(error);

        return false;
    }

    value = static_cast<std::uint32_t>(data[0])
          | (static_cast<std::uint32_t>(data[1]) << 8u)
          | (static_cast<std::uint32_t>(data[2]) << 16u)
          | (static_cast<std::uint32_t>(data[3]) << 24u);

    return true;
}

/// <summary>
/// Opens the PCI configuration of an unbound Skylake IMC and verifies its device identity.
/// </summary>
/// <param name="pciPath">The canonical PCI function directory.</param>
/// <param name="directory">The open PCI function directory.</param>
/// <param name="error">Receives the Linux error when the controller cannot be opened.</param>
/// <returns>An owned configuration descriptor on success, or a negative value on failure.</returns>
int open_skylake_imc_config(const std::filesystem::path& pciPath, int directory, int& error)
{
    if (!check_skylake_imc_unbound(directory, error)
     || !check_skylake_imc_adapter_ownership(pciPath, error))
    {
        return -1;
    }

    const int config = ::openat(directory, "config", O_RDWR | O_CLOEXEC | O_NOFOLLOW);

    if (config < 0)
    {
        error = errno;

        return -1;
    }

    std::uint32_t identity = 0;

    // Read the PCI identity DWORD and check the kernel driver binding.
    if (!read_skylake_imc_register(config, 0, identity, error)
     || !check_skylake_imc_unbound(directory, error))
    {
        ::close(config);

        return -1;
    }

    // Reject a vendor or device ID that does not match the Skylake IMC.
    if (static_cast<std::uint16_t>(identity) != PciVendorIdentifiers::IntelVendorID
     || (identity >> 16u) != SMBusSkylakeIMCHardware::PCIDeviceID)
    {
        error = EOPNOTSUPP;
        ::close(config);

        return -1;
    }

    return config;
}

/// <summary>
/// Looks up or assigns a stable driver index for a discovered PCI function and channel.
/// </summary>
/// <param name="pciPath">The canonical PCI function directory.</param>
/// <param name="channel">The IMC channel number.</param>
/// <returns>The tagged index identifying this direct IMC channel.</returns>
std::uint32_t get_skylake_imc_index(const std::filesystem::path& pciPath, unsigned int channel)
{
    const auto existing = std::find_if(
        g_skylakeIMCAdapters.begin(),
        g_skylakeIMCAdapters.end(),
        [&pciPath, channel](const SkylakeIMCAdapter& adapter)
        {
            return adapter.PCIPath == pciPath && adapter.Channel == channel;
        });

    const auto index = static_cast<std::uint32_t>(existing - g_skylakeIMCAdapters.begin());

    if (existing == g_skylakeIMCAdapters.end())
    {
        g_skylakeIMCAdapters.push_back({ pciPath, channel });
    }

    return SkylakeIMCIndexFlag | index;
}

/// <summary>
/// Enumerates accessible Skylake IMC channels in PCI address order.
/// </summary>
/// <returns>Identification packets for channels whose mailbox registers can be read.</returns>
std::vector<SMBusIdentificationResult> discover_skylake_imc_adapters()
{
    std::vector<std::filesystem::path> pciPaths;
    std::error_code directoryError;

    auto entry = std::filesystem::directory_iterator(SkylakeIMCPCIDevicesPath, directoryError);
    const auto end = std::filesystem::directory_iterator();

    // Collect canonical paths for PCI functions with the Skylake IMC vendor and device IDs.
    for (; !directoryError && entry != end; entry.increment(directoryError))
    {
        std::uint32_t vendorID = 0;
        std::uint32_t deviceID = 0;

        if (parse_hex_file(entry->path() / "vendor", vendorID)
         && vendorID == PciVendorIdentifiers::IntelVendorID
         && parse_hex_file(entry->path() / "device", deviceID)
         && deviceID == SMBusSkylakeIMCHardware::PCIDeviceID)
        {
            std::error_code pathError;
            const auto pciPath = std::filesystem::canonical(entry->path(), pathError);

            if (!pathError)
            {
                pciPaths.push_back(pciPath);
            }
        }
    }

    std::sort(
        pciPaths.begin(),
        pciPaths.end(),
        [](const auto& left, const auto& right)
        {
            return left.filename() < right.filename();
        });

    std::vector<SMBusIdentificationResult> results;
    std::lock_guard<std::mutex> guard(g_accessMutex);

    // Open each matching unbound PCI function and collect its available SMBus channels.
    for (const auto& pciPath : pciPaths)
    {
        std::uint32_t pciAddress = 0;

        if (!parse_pci_address(pciPath.filename().string(), pciAddress))
        {
            continue;
        }

        const SkylakeIMCDescriptor directory(::open(pciPath.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW));
        int error = 0;

        if (directory.get() < 0)
        {
            continue;
        }

        const SkylakeIMCDescriptor config(open_skylake_imc_config(pciPath, directory.get(), error));

        if (config.get() < 0)
        {
            continue;
        }

        const auto read = [&config](std::uint32_t offset, std::uint32_t& value, int& readError)
        {
            return read_skylake_imc_register(config.get(), offset, value, readError);
        };

        // Probe each channel's register bank and append a descriptor on success.
        for (unsigned int channel = 0; channel < SMBusSkylakeIMCHardware::ChannelCount; ++channel)
        {
            if (!SkylakeImcTransport::probe(channel, read, error))
            {
                continue;
            }

            SMBusIdentificationResult result {};

            result.Descriptor.Type     = SMBusType::SkylakeIMC;
            result.Descriptor.VendorID = PciVendorIdentifiers::IntelVendorID;
            result.Descriptor.DeviceID = SMBusSkylakeIMCHardware::PCIDeviceID;
            result.PCIAddress          = pciAddress;
            result.IsIOEnabled         = true;
            result.DriverIndex         = get_skylake_imc_index(pciPath, channel);

            std::snprintf(result.Descriptor.Name, sizeof(result.Descriptor.Name), "Skylake IMC SMBus %u", channel);
            results.push_back(result);
        }
    }

    return results;
}

/// <summary>
/// Executes one SMBus packet through a previously identified direct Skylake IMC channel.
/// </summary>
/// <param name="packet">The SMBus request and its reply data buffer.</param>
/// <param name="write">Whether the request was submitted as an SMBus write.</param>
/// <param name="error">Receives the Linux error code if the transfer fails.</param>
/// <returns>Whether the direct Skylake IMC transfer succeeded.</returns>
bool transfer_skylake_imc(SMBusTransferPacket& packet, bool write, int& error)
{
    const auto index = packet.Index & ~SkylakeIMCIndexFlag;

    if (index >= g_skylakeIMCAdapters.size())
    {
        error = EOPNOTSUPP;

        return false;
    }

    const auto& adapter = g_skylakeIMCAdapters[index];
    const SkylakeIMCDescriptor directory(::open(adapter.PCIPath.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW));

    if (directory.get() < 0)
    {
        error = skylake_imc_pci_error(errno);

        return false;
    }

    const SkylakeIMCDescriptor config(open_skylake_imc_config(adapter.PCIPath, directory.get(), error));

    if (config.get() < 0)
    {
        error = skylake_imc_pci_error(error);

        return false;
    }

    const auto read = [&config](std::uint32_t offset, std::uint32_t& value, int& readError)
    {
        return read_skylake_imc_register(config.get(), offset, value, readError);
    };

    const auto writeRegister = [&config, &directory](std::uint32_t offset, std::uint32_t value, int& writeError)
    {
        // Reject the register write if a kernel driver is bound.
        if (!check_skylake_imc_unbound(directory.get(), writeError))
        {
            writeError = skylake_imc_pci_error(writeError);

            return false;
        }

        const std::uint8_t data[sizeof(value)] =
        {
            static_cast<std::uint8_t>(value),
            static_cast<std::uint8_t>(value >> 8u),
            static_cast<std::uint8_t>(value >> 16u),
            static_cast<std::uint8_t>(value >> 24u),
        };

        const auto count = ::pwrite(config.get(), data, sizeof(data), static_cast<off_t>(offset));

        if (count != static_cast<ssize_t>(sizeof(data)))
        {
            writeError = count < 0 ? skylake_imc_pci_error(errno) : EIO;

            return false;
        }

        return true;
    };

    return SkylakeImcTransport::transfer(adapter.Channel, packet, write, read, writeRegister, error);
}
