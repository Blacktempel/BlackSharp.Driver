// SPDX-License-Identifier: MPL-2.0

template<typename T>
bool read_packet(
    const void* input,
    std::uint32_t inputSize,
    T& packet,
    int& error)
{
    if (input == nullptr || inputSize < sizeof(T))
    {
        error = EINVAL;

        return false;
    }

    std::memcpy(&packet, input, sizeof(T));

    if (packet.Size < sizeof(T) || packet.Version != 1)
    {
        error = EINVAL;

        return false;
    }

    return true;
}

template<typename T>
bool write_packet(
    const T& packet,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    if (output == nullptr || outputSize < sizeof(T))
    {
        error = ENOBUFS;

        return false;
    }

    std::memcpy(output, &packet, sizeof(T));
    bytesReturned = sizeof(T);
    error = 0;

    return true;
}

template<typename T>
bool validate_packet_output(
    void* output,
    std::uint32_t outputSize,
    int& error)
{
    if (output == nullptr || outputSize < sizeof(T))
    {
        error = ENOBUFS;

        return false;
    }

    return true;
}

bool add_overflows(std::uint64_t left, std::uint64_t right)
{
    return left > std::numeric_limits<std::uint64_t>::max() - right;
}

std::uint32_t clamp_timeout(std::uint32_t timeoutMicroseconds)
{
    if (timeoutMicroseconds == 0)
    {
        return DefaultTimeoutMicroseconds;
    }

    return std::min(timeoutMicroseconds, MaximumTimeoutMicroseconds);
}

void delay_microseconds(std::uint32_t microseconds)
{
    std::this_thread::sleep_for(std::chrono::microseconds(microseconds));
}

bool query_cpu_info(
    const CpuLogicalProcessorTarget& target,
    CpuInfo& info,
    int& error)
{
#if defined(__i386__) || defined(__x86_64__)
    AffinityGuard affinity;

    if (!affinity.pin(target, error))
    {
        return false;
    }

    unsigned int eax = 0;
    unsigned int ebx = 0;
    unsigned int ecx = 0;
    unsigned int edx = 0;

    __cpuid_count(0, 0, eax, ebx, ecx, edx);

    if (ebx == IntelVendorEbx && edx == IntelVendorEdx && ecx == IntelVendorEcx)
    {
        info.Vendor = CpuVendor::Intel;
    }
    else if (ebx == AmdVendorEbx && edx == AmdVendorEdx && ecx == AmdVendorEcx)
    {
        info.Vendor = CpuVendor::Amd;
    }

    __cpuid_count(1, 0, eax, ebx, ecx, edx);

    const auto baseFamily = (eax >> 8) & 0x0F;
    const auto baseModel  = (eax >> 4) & 0x0F;
    const auto extFamily  = (eax >> 20) & 0xFF;
    const auto extModel   = (eax >> 16) & 0x0F;

    info.Family = baseFamily == 0x0F ? baseFamily + extFamily : baseFamily;
    info.Model  = baseModel;

    if (baseFamily == 0x06 || baseFamily == 0x0F)
    {
        info.Model |= extModel << 4;
    }

    if (!affinity.restore(error))
    {
        return false;
    }

    error = 0;

    return true;
#else
    (void)target;
    (void)info;
    error = ENOTSUP;

    return false;
#endif
}

bool query_current_cpu_info(CpuInfo& info, int& error)
{
    const auto cpu = sched_getcpu();

    if (cpu < 0)
    {
        error = errno;

        return false;
    }

    const CpuLogicalProcessorTarget target
    {
        static_cast<std::uint16_t>(cpu / 64),
        static_cast<std::uint16_t>(cpu % 64),
    };

    return query_cpu_info(target, info, error);
}

bool read_pci_u16(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function,
    std::uint16_t offset,
    std::uint16_t& value,
    int& error)
{
    return read_binary_at(
        pci_config_path(segment, bus, device, function),
        offset,
        &value,
        sizeof(value),
        error);
}

bool read_pci_u32(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function,
    std::uint16_t offset,
    std::uint32_t& value,
    int& error)
{
    return read_binary_at(
        pci_config_path(segment, bus, device, function),
        offset,
        &value,
        sizeof(value),
        error);
}

bool write_pci_u32(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function,
    std::uint16_t offset,
    std::uint32_t value,
    int& error)
{
    return write_binary_at(
        pci_config_path(segment, bus, device, function),
        offset,
        &value,
        sizeof(value),
        error);
}

bool parse_pci_config_path(
    const std::string& configPath,
    std::uint8_t& bus,
    std::uint8_t& device,
    std::uint8_t& function)
{
    const auto name = std::filesystem::path(configPath).parent_path().filename().string();

    unsigned int segmentValue  = 0;
    unsigned int busValue      = 0;
    unsigned int deviceValue   = 0;
    unsigned int functionValue = 0;

    if (std::sscanf(
            name.c_str(),
            "%x:%x:%x.%x",
            &segmentValue,
            &busValue,
            &deviceValue,
            &functionValue) != 4
     || segmentValue != 0
     || busValue > 0xFF
     || deviceValue > 0x1F
     || functionValue > 7)
    {
        return false;
    }

    bus      = static_cast<std::uint8_t>(busValue);
    device   = static_cast<std::uint8_t>(deviceValue);
    function = static_cast<std::uint8_t>(functionValue);

    return true;
}

bool overlaps_system_memory(std::uint64_t address, std::uint64_t length)
{
    if (length == 0 || add_overflows(address, length))
    {
        return true;
    }

    std::ifstream stream("/proc/iomem");

    if (!stream)
    {
        return true;
    }

    const auto end = address + length;
    std::string line;

    while (std::getline(stream, line))
    {
        unsigned long long first = 0;
        unsigned long long last = 0;
        std::array<char, 256> description { 0 };

        if (std::sscanf(
                line.c_str(),
                " %llx-%llx : %255[^\n]",
                &first,
                &last,
                description.data()) != 3)
        {
            continue;
        }

        if (std::strstr(description.data(), "System RAM") == nullptr)
        {
            continue;
        }

        const auto rangeStart = static_cast<std::uint64_t>(first);
        const auto rangeEnd = static_cast<std::uint64_t>(last) + 1;

        if (address < rangeEnd && end > rangeStart)
        {
            return true;
        }
    }

    return false;
}

bool read_physical_block(
    std::uint64_t address,
    std::uint32_t length,
    void* output,
    int& error)
{
    if (output == nullptr
     || length == 0
     || add_overflows(address, length)
     || overlaps_system_memory(address, length))
    {
        error = EACCES;

        return false;
    }

    return read_binary_at("/dev/mem", address, output, length, error);
}

bool read_pmt_physical_block(
    std::uint64_t address,
    std::uint32_t length,
    void* output,
    int& error)
{
    if (output == nullptr
     || address == 0
     || length == 0
     || length > AmdPmtMaximumLength
     || add_overflows(address, length))
    {
        error = EINVAL;

        return false;
    }

    return read_binary_at("/dev/mem", address, output, length, error);
}

bool read_physical_u32(
    std::uint64_t address,
    std::uint32_t& value,
    int& error)
{
    return read_physical_block(address, sizeof(value), &value, error);
}

bool read_physical_u64(
    std::uint64_t address,
    std::uint64_t& value,
    int& error)
{
    return read_physical_block(address, sizeof(value), &value, error);
}

bool write_physical_u32(
    std::uint64_t address,
    std::uint32_t value,
    int& error)
{
    if (add_overflows(address, sizeof(value))
     || overlaps_system_memory(address, sizeof(value)))
    {
        error = EACCES;

        return false;
    }

    return write_binary_at("/dev/mem", address, &value, sizeof(value), error);
}

bool write_physical_u64(
    std::uint64_t address,
    std::uint64_t value,
    int& error)
{
    if (add_overflows(address, sizeof(value))
     || overlaps_system_memory(address, sizeof(value)))
    {
        error = EACCES;

        return false;
    }

    return write_binary_at("/dev/mem", address, &value, sizeof(value), error);
}

bool load_acpi_table(
    const char* name,
    std::uint32_t signature,
    std::vector<std::uint8_t>& table,
    int& error)
{
    const auto path = std::string("/sys/firmware/acpi/tables/") + name;
    std::ifstream stream(path, std::ios::binary | std::ios::ate);

    if (!stream)
    {
        error = errno != 0 ? errno : ENOENT;

        return false;
    }

    const auto length = stream.tellg();

    if (length < static_cast<std::streamoff>(AcpiTableHeaderLength)
     || length > static_cast<std::streamoff>(MaximumAcpiTableLength))
    {
        error = EBADMSG;

        return false;
    }

    table.resize(static_cast<std::size_t>(length));

    stream.seekg(0, std::ios::beg);

    stream.read(
        reinterpret_cast<char*>(table.data()),
        static_cast<std::streamsize>(table.size()));

    if (!stream)
    {
        error = EIO;

        return false;
    }

    std::uint32_t returnedSignature = 0;
    std::uint32_t declaredLength = 0;

    std::memcpy(&returnedSignature, table.data(), sizeof(returnedSignature));
    std::memcpy(&declaredLength, table.data() + 4, sizeof(declaredLength));

    if (returnedSignature != signature
     || declaredLength < AcpiTableHeaderLength
     || declaredLength > table.size())
    {
        error = EBADMSG;

        return false;
    }

    table.resize(declaredLength);
    error = 0;

    return true;
}
