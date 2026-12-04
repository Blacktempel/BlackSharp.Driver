// SPDX-License-Identifier: MPL-2.0

using namespace NvidiaGpuHardware;

/// <summary>
/// Owns a validated, page-aligned mapping of a PCI resource file.
/// </summary>
class MappedPciResource
{
public:
    /// <summary>
    /// Checks the requested range against the sysfs PCI resource size and maps it with the requested access mode.
    /// </summary>
    /// <param name="path">The sysfs resource file to map.</param>
    /// <param name="offset">The byte offset within the PCI resource.</param>
    /// <param name="length">The requested mapping length in bytes.</param>
    /// <param name="writable">Whether writes to the mapped range are required.</param>
    /// <param name="error">Receives validation or operating-system errors.</param>
    MappedPciResource(
        const std::string& path,
        std::uint64_t offset,
        std::size_t length,
        bool writable,
        int& error)
    {
        const auto pageSizeValue = ::sysconf(_SC_PAGESIZE);

        if (pageSizeValue <= 0
         || length == 0
         || offset > std::numeric_limits<std::uint64_t>::max() - length)
        {
            error = EINVAL;

            return;
        }

        const auto pageSize = static_cast<std::uint64_t>(pageSizeValue);
        const auto pageMask = pageSize - 1u;

        if ((pageSize & pageMask) != 0)
        {
            error = EINVAL;

            return;
        }

        const auto alignedOffset = offset & ~pageMask;
        const auto delta         = offset - alignedOffset;

        if (delta > std::numeric_limits<std::size_t>::max() - length)
        {
            error = EOVERFLOW;

            return;
        }

        _mappingLength = static_cast<std::size_t>(delta) + length;

        _file = ::open(
            path.c_str(),
            (writable ? O_RDWR : O_RDONLY) | O_CLOEXEC);

        if (_file < 0)
        {
            error = errno;

            return;
        }

        struct stat resourceStat { 0 };

        if (::fstat(_file, &resourceStat) != 0)
        {
            error = errno;

            return;
        }

        if (resourceStat.st_size <= 0
         || offset + length > static_cast<std::uint64_t>(resourceStat.st_size))
        {
            error = ERANGE;

            return;
        }

        const auto protections = writable
            ? PROT_READ | PROT_WRITE
            : PROT_READ;

        _mapping = ::mmap(
            nullptr,
            _mappingLength,
            protections,
            MAP_SHARED,
            _file,
            static_cast<off_t>(alignedOffset));

        if (_mapping == MAP_FAILED)
        {
            _mapping = nullptr;
            error    = errno;

            return;
        }

        _data = static_cast<volatile std::uint8_t*>(_mapping) + delta;
    }

    /// <summary>
    /// Prevents two instances from owning the same mapping.
    /// </summary>
    MappedPciResource(const MappedPciResource&) = delete;

    /// <summary>
    /// Prevents assignment of mapping ownership.
    /// </summary>
    MappedPciResource& operator=(const MappedPciResource&) = delete;

    /// <summary>
    /// Releases the mapping and its resource file.
    /// </summary>
    ~MappedPciResource()
    {
        if (_mapping != nullptr)
        {
            ::munmap(_mapping, _mappingLength);
        }

        if (_file >= 0)
        {
            ::close(_file);
        }
    }

    /// <summary>
    /// Returns the mapped range at the caller-requested offset.
    /// </summary>
    volatile std::uint8_t* data() const
    {
        return _data;
    }

    /// <summary>
    /// Reports whether the resource was opened and mapped successfully.
    /// </summary>
    bool valid() const
    {
        return _data != nullptr;
    }

private:
    /// <summary>
    /// Owns the opened PCI resource file descriptor.
    /// </summary>
    int                    _file          = -1;

    /// <summary>
    /// Stores the page-aligned mapping address returned by mmap.
    /// </summary>
    void*                  _mapping       = nullptr;

    /// <summary>
    /// Tracks the complete page-aligned mapping length for munmap.
    /// </summary>
    std::size_t            _mappingLength = 0;

    /// <summary>
    /// Points to the requested offset within the mapping.
    /// </summary>
    volatile std::uint8_t* _data          = nullptr;
};

/// <summary>
/// Recognizes chip variants with the supported GB20x memory-temperature layout.
/// </summary>
/// <param name="chip">The chip identifier decoded from PMC_BOOT_0.</param>
/// <returns>Whether the chip uses the allowlisted register layout.</returns>
bool is_nvidia_gb20x_chip(std::uint32_t chip)
{
    switch (chip)
    {
        case 0x1B2:
        case 0x1B3:
        case 0x1B5:
        case 0x1B6:
        case 0x1B7:
            return true;
        default:
            return false;
    }
}

/// <summary>
/// Checks a fixed hardware-address allow-list without allocating memory.
/// </summary>
/// <typeparam name="Length">The compile-time number of allowed values.</typeparam>
/// <param name="values">The hardware values accepted by this backend.</param>
/// <param name="value">The requested value to validate.</param>
/// <returns>Whether the value is present in the allow-list.</returns>
template <std::size_t Length>
bool contains_gpu_value(
    const std::uint8_t (&values)[Length],
    std::uint8_t value)
{
    return std::find(
        std::begin(values),
        std::end(values),
        value) != std::end(values);
}

/// <summary>
/// Confirms that the requested sysfs PCI function is an NVIDIA display controller.
/// </summary>
bool validate_nvidia_pci_device(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function,
    std::string& devicePath,
    int& error)
{
    devicePath = pci_config_path(segment, bus, device, function);
    devicePath = std::filesystem::path(devicePath).parent_path().string();

    std::uint32_t vendor = 0;
    std::uint32_t deviceClass = 0;

    if (!parse_hex_file(
            std::filesystem::path(devicePath) / "vendor",
            vendor)
     || !parse_hex_file(
            std::filesystem::path(devicePath) / "class",
            deviceClass))
    {
        error = ENODEV;

        return false;
    }

    if (vendor != NvidiaVendorID
     || ((deviceClass >> 16) & 0xFFu) != 0x03u)
    {
        error = ENODEV;

        return false;
    }

    return true;
}

/// <summary>
/// Reads an ordered 32-bit value from a validated GPU MMIO mapping.
/// </summary>
std::uint32_t read_gpu_u32(volatile std::uint8_t* address)
{
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    const auto value = *reinterpret_cast<volatile std::uint32_t*>(address);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);

    return value;
}

/// <summary>
/// Reads an ordered byte from a validated GPU MMIO mapping.
/// </summary>
std::uint8_t read_gpu_u8(volatile std::uint8_t* address)
{
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    const auto value = *address;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);

    return value;
}

/// <summary>
/// Writes an ordered byte to a validated GPU MMIO mapping.
/// </summary>
void write_gpu_u8(
    volatile std::uint8_t* address,
    std::uint8_t value)
{
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    *address = value;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

/// <summary>
/// Busy-waits for the short delay required by bit-banged GPU I2C transactions.
/// </summary>
void delay_gpu_i2c(std::uint32_t microseconds)
{
    const auto end =
        std::chrono::steady_clock::now()
      + std::chrono::microseconds(microseconds);

    while (std::chrono::steady_clock::now() < end)
    {
#if defined(__i386__) || defined(__x86_64__)
        _mm_pause();
#else
        std::this_thread::yield();
#endif
    }
}

/// <summary>
/// Polls the GPU I2C clock level up to the supplied attempt count, delaying one microsecond between reads.
/// </summary>
bool wait_gpu_i2c_clock(
    volatile std::uint8_t* control,
    std::uint8_t dataLevel,
    std::uint32_t timeout)
{
    write_gpu_u8(
        control,
        static_cast<std::uint8_t>((dataLevel << 1) | 5));
    delay_gpu_i2c(1);

    for (std::uint32_t i = 0; i < timeout; ++i)
    {
        if ((read_gpu_u8(control) & 1u) != 0)
        {
            return true;
        }

        delay_gpu_i2c(1);
    }

    return false;
}

/// <summary>
/// Transfers one clocked bit through the selected GPU I2C controller.
/// </summary>
bool transfer_gpu_i2c_bit(
    volatile std::uint8_t* control,
    std::uint8_t dataLevel,
    std::uint32_t timeout)
{
    const auto command =
        static_cast<std::uint8_t>((dataLevel | 2u) << 1);

    write_gpu_u8(control, command);
    delay_gpu_i2c(1);

    const auto result = wait_gpu_i2c_clock(control, dataLevel, timeout);

    delay_gpu_i2c(5);
    write_gpu_u8(control, command);
    delay_gpu_i2c(5);

    return result;
}

/// <summary>
/// Generates the start condition for a bit-banged GPU I2C transfer.
/// </summary>
bool start_gpu_i2c(volatile std::uint8_t* control)
{
    if (!wait_gpu_i2c_clock(control, 1, 0x226))
    {
        return false;
    }

    write_gpu_u8(control, 5);
    delay_gpu_i2c(5);
    write_gpu_u8(control, 4);
    delay_gpu_i2c(5);

    return true;
}

/// <summary>
/// Generates the stop condition for a bit-banged GPU I2C transfer.
/// </summary>
void stop_gpu_i2c(volatile std::uint8_t* control)
{
    write_gpu_u8(control, 4);
    delay_gpu_i2c(1);
    write_gpu_u8(control, 5);
    delay_gpu_i2c(5);
    write_gpu_u8(control, 7);
    delay_gpu_i2c(5);
}

/// <summary>
/// Writes one I2C byte and checks the device acknowledgement.
/// </summary>
bool write_gpu_i2c_byte(
    volatile std::uint8_t* control,
    std::uint8_t value)
{
    for (int bit = 7; bit >= 0; --bit)
    {
        if (!transfer_gpu_i2c_bit(
                control,
                static_cast<std::uint8_t>((value >> bit) & 1u),
                0x28))
        {
            return false;
        }
    }

    write_gpu_u8(control, 6);
    delay_gpu_i2c(1);

    const auto clockReady =
        wait_gpu_i2c_clock(control, 1, 5);
    bool acknowledged = false;

    if (clockReady)
    {
        for (std::uint32_t i = 0; i < 8; ++i)
        {
            delay_gpu_i2c(5);

            if ((read_gpu_u8(control) & 2u) == 0)
            {
                acknowledged = true;
                break;
            }
        }
    }

    write_gpu_u8(control, 6);
    delay_gpu_i2c(5);

    return clockReady && acknowledged;
}

/// <summary>
/// Samples one I2C data bit from the GPU controller.
/// </summary>
bool read_gpu_i2c_bit(
    volatile std::uint8_t* control,
    std::uint8_t& value)
{
    const auto result =
        wait_gpu_i2c_clock(control, 1, 5);

    delay_gpu_i2c(5);
    value = static_cast<std::uint8_t>((read_gpu_u8(control) >> 1) & 1u);

    write_gpu_u8(control, 6);
    delay_gpu_i2c(5);

    return result;
}

/// <summary>
/// Reads one I2C byte and emits the requested acknowledgement state.
/// </summary>
bool read_gpu_i2c_byte(
    volatile std::uint8_t* control,
    bool lastByte,
    std::uint8_t& value)
{
    value = 0;

    write_gpu_u8(control, 6);
    delay_gpu_i2c(1);

    for (int bit = 7; bit >= 0; --bit)
    {
        std::uint8_t currentBit = 0;

        if (!read_gpu_i2c_bit(control, currentBit))
        {
            return false;
        }

        value = static_cast<std::uint8_t>(value | (currentBit << bit));
    }

    return transfer_gpu_i2c_bit(
        control,
        lastByte ? 1 : 0,
        0x28);
}

/// <summary>
/// Sends a seven-bit I2C target address with the selected transfer direction.
/// </summary>
bool send_gpu_i2c_address(
    volatile std::uint8_t* control,
    std::uint8_t address)
{
    if (!start_gpu_i2c(control))
    {
        return false;
    }

    if (write_gpu_i2c_byte(control, address))
    {
        return true;
    }

    stop_gpu_i2c(control);

    return false;
}

/// <summary>
/// Reads one allowlisted register from a bit-banged NVIDIA I2C route.
/// </summary>
bool read_gpu_i2c_register(
    volatile std::uint8_t* control,
    std::uint8_t deviceAddress,
    std::uint8_t registerAddress,
    std::uint8_t& value)
{
    const auto writeAddress = static_cast<std::uint8_t>(deviceAddress << 1);

    bool result = false;

    if (send_gpu_i2c_address(control, writeAddress))
    {
        if (write_gpu_i2c_byte(control, registerAddress)
         && send_gpu_i2c_address(
                control,
                static_cast<std::uint8_t>(writeAddress | 1u)))
        {
            result = read_gpu_i2c_byte(
                control,
                true,
                value);
        }

        stop_gpu_i2c(control);
    }

    return result;
}

/// <summary>
/// Validates a NVIDIA thermal request and returns six raw channel registers.
/// </summary>
bool handle_nvidia_thermal_register_read(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    if (!copy_input_to_output(
            input,
            inputSize,
            output,
            outputSize,
            sizeof(NvidiaGpuThermalRegisterPacket),
            error))
    {
        return false;
    }

    auto& packet =
        *static_cast<NvidiaGpuThermalRegisterPacket*>(output);

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Device >= 32
     || packet.Function >= 8
     || packet.Reserved != 0)
    {
        error = EINVAL;

        return false;
    }

    std::string devicePath;

    if (!validate_nvidia_pci_device(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            devicePath,
            error))
    {
        return false;
    }

    const auto resourcePath = (std::filesystem::path(devicePath) / "resource0").string();

    MappedPciResource boot(
        resourcePath,
        NvidiaPmcBoot0Offset,
        sizeof(std::uint32_t),
        false,
        error);

    if (!boot.valid())
    {
        return false;
    }

    const auto boot0 = read_gpu_u32(boot.data());

    const auto chip =
        (boot0 >> NvidiaPmcBoot0ChipShift)
      & NvidiaPmcBoot0ChipMask;

    if (!is_nvidia_gb20x_chip(chip))
    {
        error = ENOTSUP;

        return false;
    }

    MappedPciResource thermal(
        resourcePath,
        NvidiaThermalMmioBase,
        NvidiaThermalChannelCount * sizeof(std::uint32_t),
        false,
        error);

    if (!thermal.valid())
    {
        return false;
    }

    for (std::uint32_t i = 0; i < NvidiaThermalChannelCount; ++i)
    {
        packet.HotSpotRaw[i] = read_gpu_u32(thermal.data() + i * sizeof(std::uint32_t));
    }

    bytesReturned = sizeof(packet);

    return true;
}

/// <summary>
/// Validates an NVIDIA adapter and reads its allowlisted memory-temperature window without writing to hardware.
/// </summary>
/// <param name="input">Contains the requested PCI address and packet contract.</param>
/// <param name="inputSize">Specifies the input capacity in bytes.</param>
/// <param name="output">Receives the topology and logical temperature slots.</param>
/// <param name="outputSize">Specifies the output capacity in bytes.</param>
/// <param name="bytesReturned">Receives the size of a successfully populated packet.</param>
/// <param name="error">Receives the native error when the request fails.</param>
/// <returns>Whether the adapter and topology were valid and the packet was populated.</returns>
/// <summary>
/// Validates a NVIDIA memory-temperature request and decodes supported sensor groups.
/// </summary>
bool handle_nvidia_memory_temperature_read(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    if (!copy_input_to_output(
            input,
            inputSize,
            output,
            outputSize,
            sizeof(NvidiaGpuMemoryTemperaturePacket),
            error))
    {
        return false;
    }

    auto& packet = *static_cast<NvidiaGpuMemoryTemperaturePacket*>(output);

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Device >= 32
     || packet.Function >= 8
     || packet.Reserved0 != 0
     || packet.Reserved1 != 0)
    {
        error = EINVAL;

        return false;
    }

    packet.Topology = 0;
    packet.SensorCount = NvidiaGpuMemoryTemperature::SensorCount;

    std::fill(std::begin(packet.Temperatures), std::end(packet.Temperatures),
        NvidiaGpuMemoryTemperature::UnavailableTemperature);

    std::string devicePath;

    if (!validate_nvidia_pci_device(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            devicePath,
            error))
    {
        return false;
    }

    const auto resourcePath = (std::filesystem::path(devicePath) / "resource0").string();

    // Verify the chip family before mapping the separate memory-temperature window.
    MappedPciResource boot(resourcePath, NvidiaPmcBoot0Offset, sizeof(std::uint32_t), false, error);

    if (!boot.valid())
    {
        return false;
    }

    const auto chip = (read_gpu_u32(boot.data()) >> NvidiaPmcBoot0ChipShift) & NvidiaPmcBoot0ChipMask;

    if (!NvidiaGpuMemoryTemperature::IsSupportedChip(chip))
    {
        error = ENOTSUP;

        return false;
    }

    // MappedPciResource checks resource capacity and opens both mappings with O_RDONLY and PROT_READ.
    MappedPciResource temperatures(resourcePath,
        NvidiaGpuMemoryTemperature::MmioBase, NvidiaGpuMemoryTemperature::MmioSize, false, error);

    if (!temperatures.valid())
    {
        return false;
    }

    if (!NvidiaGpuMemoryTemperature::TryRead(
            [&temperatures](std::uint32_t offset)
            {
                return read_gpu_u32(temperatures.data() + offset);
            },
            packet.Topology,
            packet.Temperatures))
    {
        error = EIO;

        return false;
    }

    bytesReturned = sizeof(packet);

    return true;
}

/// <summary>
/// Validates and executes one allowlisted NVIDIA GPU I2C register read.
/// </summary>
bool handle_nvidia_i2c_read(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    if (!copy_input_to_output(
            input,
            inputSize,
            output,
            outputSize,
            sizeof(NvidiaGpuI2CReadPacket),
            error))
    {
        return false;
    }

    auto& packet = *static_cast<NvidiaGpuI2CReadPacket*>(output);

    const auto registerAllowed =
        contains_gpu_value(
            NvidiaI2CRegisterAddresses,
            packet.RegisterAddress)
     || (packet.RegisterAddress >= NvidiaI2CRegisterRangeStart
      && packet.RegisterAddress <= NvidiaI2CRegisterRangeEnd);

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Device >= 32
     || packet.Function >= 8
     || packet.Route >= NvidiaI2CControllerCount
     || !contains_gpu_value(
            NvidiaI2CDeviceAddresses,
            packet.DeviceAddress)
     || !registerAllowed
     || packet.Reserved0 != 0
     || packet.Reserved1 != 0
     || packet.Reserved2 != 0)
    {
        error = EINVAL;

        return false;
    }

    packet.Value = 0;

    std::string devicePath;

    if (!validate_nvidia_pci_device(
            packet.Segment,
            packet.Bus,
            packet.Device,
            packet.Function,
            devicePath,
            error))
    {
        return false;
    }

    const auto resourcePath =
        (std::filesystem::path(devicePath) / "resource0").string();
    std::lock_guard<std::mutex> guard(g_accessMutex);
    MappedPciResource resource(
        resourcePath,
        0,
        NvidiaI2CMmioSize,
        true,
        error);

    if (!resource.valid())
    {
        return false;
    }

    const auto boot0 = read_gpu_u32(resource.data() + NvidiaPmcBoot0Offset);

    const auto chip =
        (boot0 >> NvidiaPmcBoot0ChipShift)
      & NvidiaPmcBoot0ChipMask;

    if (chip < 0x50)
    {
        error = ENOTSUP;

        return false;
    }

    auto control =
        resource.data()
      + NvidiaI2CControllerOffset
      + packet.Route * NvidiaI2CControllerStride;

    if (!read_gpu_i2c_register(
            control,
            packet.DeviceAddress,
            packet.RegisterAddress,
            packet.Value))
    {
        error = EIO;

        return false;
    }

    bytesReturned = sizeof(packet);

    return true;
}
