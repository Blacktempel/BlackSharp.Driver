// SPDX-License-Identifier: MPL-2.0

bool copy_input_to_output(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::size_t requiredSize,
    int& error)
{
    if (input == nullptr
     || output == nullptr
     || inputSize < requiredSize
     || outputSize < requiredSize)
    {
        error = EINVAL;

        return false;
    }

    if (input != output)
    {
        std::memcpy(output, input, requiredSize);
    }

    return true;
}

bool parse_hex_file(const std::filesystem::path& path, std::uint32_t& value)
{
    std::ifstream stream(path);
    std::string text;

    if (!stream || !(stream >> text))
    {
        return false;
    }

    try
    {
        value = static_cast<std::uint32_t>(std::stoul(text, nullptr, 0));

        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::string read_text_file(const std::filesystem::path& path)
{
    std::ifstream stream(path);
    std::string text;

    if (!stream)
    {
        return {};
    }

    std::getline(stream, text);

    return text;
}

std::filesystem::path find_pci_parent(std::filesystem::path path)
{
    std::error_code ec;

    path = std::filesystem::weakly_canonical(path, ec);

    while (!path.empty() && path != path.root_path())
    {
        if (std::filesystem::exists(path / "vendor", ec)
         && std::filesystem::exists(path / "device", ec)
         && std::filesystem::exists(path / "class" , ec))
        {
            return path;
        }

        path = path.parent_path();
    }

    return {};
}

bool parse_pci_address(
    const std::string& name,
    std::uint32_t& address)
{
    unsigned int domain   = 0;
    unsigned int bus      = 0;
    unsigned int device   = 0;
    unsigned int function = 0;

    if (std::sscanf(
            name.c_str(),
            "%x:%x:%x.%x",
            &domain,
            &bus,
            &device,
            &function) != 4)
    {
        return false;
    }

    address = ((bus & 0xFFu) << 8)
            | ((device & 0x1Fu) << 3)
            | (function & 0x07u);

    return true;
}

/// <summary>
/// Reads exactly the requested number of bytes at an offset on an open descriptor.
/// </summary>
bool read_binary_descriptor_at(
    int fd,
    std::uint64_t offset,
    void* data,
    std::size_t length,
    int& error)
{
    const auto count = ::pread(fd, data, length, static_cast<off_t>(offset));

    if (count != static_cast<ssize_t>(length))
    {
        error = count < 0 ? errno : EIO;

        return false;
    }

    return true;
}

bool read_binary_at(
    const std::string& path,
    std::uint64_t offset,
    void* data,
    std::size_t length,
    int& error)
{
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);

    if (fd < 0)
    {
        error = errno;

        return false;
    }

    const auto succeeded = read_binary_descriptor_at(fd, offset, data, length, error);
    ::close(fd);

    return succeeded;
}

bool write_binary_at(
    const std::string& path,
    std::uint64_t offset,
    const void* data,
    std::size_t length,
    int& error)
{
    const int fd = ::open(path.c_str(), O_WRONLY | O_CLOEXEC);

    if (fd < 0)
    {
        error = errno;

        return false;
    }

    const auto count = ::pwrite(fd, data, length, static_cast<off_t>(offset));
    const auto writeError = errno;

    ::close(fd);

    if (count != static_cast<ssize_t>(length))
    {
        error = count < 0 ? writeError : EIO;

        return false;
    }

    return true;
}

class PciCommandIoGuard
{
public:
    explicit PciCommandIoGuard(const std::string& pciPath)
        : _configPath(pciPath + "/config")
    {
        int ignoredError = 0;

        if (!read_binary_at(
                _configPath,
                0x04,
                &_original,
                sizeof(_original),
                ignoredError)
         || (_original & 0x0001u) != 0)
        {
            return;
        }

        const auto enabled = static_cast<std::uint16_t>(_original | 0x0001u);

        _modified = write_binary_at(
            _configPath,
            0x04,
            &enabled,
            sizeof(enabled),
            ignoredError);
    }

    ~PciCommandIoGuard()
    {
        if (!_modified)
        {
            return;
        }

        int ignoredError = 0;

        write_binary_at(
            _configPath,
            0x04,
            &_original,
            sizeof(_original),
            ignoredError);
    }

    PciCommandIoGuard(const PciCommandIoGuard&) = delete;
    PciCommandIoGuard& operator=(const PciCommandIoGuard&) = delete;

private:
    std::string   _configPath;
    std::uint16_t _original = 0;
    bool          _modified = false;
};
