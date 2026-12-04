// SPDX-License-Identifier: MPL-2.0

std::string pci_config_path(
    std::uint16_t segment,
    std::uint8_t bus,
    std::uint8_t device,
    std::uint8_t function)
{
    std::array<char, 64> path { 0 };

    std::snprintf(
        path.data(),
        path.size(),
        "/sys/bus/pci/devices/%04x:%02x:%02x.%x/config",
        static_cast<unsigned int>(segment),
        static_cast<unsigned int>(bus),
        static_cast<unsigned int>(device),
        static_cast<unsigned int>(function));

    return path.data();
}

std::string pci_config_path(std::uint64_t address)
{
    return pci_config_path(
        0,
        static_cast<std::uint8_t>((address >> 8) & 0xFFu),
        static_cast<std::uint8_t>((address >> 3) & 0x1Fu),
        static_cast<std::uint8_t>(address & 0x07u));
}

bool is_scalar_width(std::uint8_t width, bool allow64Bit = false)
{
    return width == 1
        || width == 2
        || width == 4
        || (allow64Bit && width == 8);
}

std::vector<std::string> discover_amd_host_bridges()
{
    std::vector<std::string> paths;
    const std::filesystem::path root("/sys/bus/pci/devices");

    if (!std::filesystem::exists(root))
    {
        return paths;
    }

    for (const auto& entry : std::filesystem::directory_iterator(root))
    {
        if (!entry.is_directory())
        {
            continue;
        }

        std::uint32_t vendor = 0;
        std::uint32_t deviceClass = 0;

        if (!parse_hex_file(entry.path() / "vendor", vendor)
         || !parse_hex_file(entry.path() / "class", deviceClass)
         || vendor != PciVendorIdentifiers::AmdVendorID
         || ((deviceClass >> 8) & 0xFFFFu) != 0x0600u)
        {
            continue;
        }

        paths.push_back((entry.path() / "config").string());
    }

    std::sort(paths.begin(), paths.end());

    return paths;
}

#if defined(__i386__) || defined(__x86_64__)
/// <summary>
/// Owns the calling thread's Dell SMI port permissions and saved processor affinity.
/// </summary>
class LinuxDellSmiAccess
{
public:
    /// <summary>
    /// Attempts to revoke port permissions still owned by this object.
    /// </summary>
    ~LinuxDellSmiAccess()
    {
        int error = 0;
        revoke_ports(error);
    }

    /// <summary>
    /// Binds the calling thread to logical processor zero.
    /// </summary>
    /// <param name="error">Receives a Linux affinity error.</param>
    /// <returns>Whether processor zero was selected.</returns>
    bool pin_processor_zero(int& error)
    {
        const CpuLogicalProcessorTarget target {};

        return _affinity.pin(target, error);
    }

    /// <summary>
    /// Grants the calling thread access to the Dell command and delay ports.
    /// </summary>
    /// <param name="error">Receives the first port-permission error.</param>
    /// <returns>Whether access to both ports was granted.</returns>
    bool grant_ports(int& error)
    {
        if (::ioperm(DellSmi::CommandPort, 1, 1) != 0)
        {
            error = errno;

            return false;
        }

        _commandPortGranted = true;

        if (::ioperm(DellSmi::DelayPort, 1, 1) != 0)
        {
            error = errno;
            int cleanupError = 0;

            revoke_ports(cleanupError);

            return false;
        }

        _delayPortGranted = true;

        return true;
    }

    /// <summary>
    /// Revokes each port permission owned by this object.
    /// </summary>
    /// <param name="error">Receives the first port-permission error.</param>
    /// <returns>Whether both port permissions were revoked.</returns>
    bool revoke_ports(int& error)
    {
        error = 0;

        if (_delayPortGranted)
        {
            if (::ioperm(DellSmi::DelayPort, 1, 0) != 0)
            {
                error = errno;
            }
            else
            {
                _delayPortGranted = false;
            }
        }

        if (_commandPortGranted)
        {
            if (::ioperm(DellSmi::CommandPort, 1, 0) != 0)
            {
                if (error == 0)
                {
                    error = errno;
                }
            }
            else
            {
                _commandPortGranted = false;
            }
        }

        return error == 0;
    }

    /// <summary>
    /// Restores the processor affinity saved by the processor-zero binding.
    /// </summary>
    /// <param name="error">Receives a Linux affinity error.</param>
    /// <returns>Whether the saved affinity was restored.</returns>
    bool restore_affinity(int& error)
    {
        return _affinity.restore(error);
    }

    /// <summary>
    /// Executes the Dell command-port sequence and records the returned registers and carry flag.
    /// </summary>
    /// <param name="registers">The firmware input and output register frame.</param>
    void invoke(DellSmi::Registers& registers)
    {
        unsigned char carry = 0;

        __asm__ volatile(
            "clc\n\t"
            "outb %%al, %[commandPort]\n\t"
            "outb %%al, %[delayPort]\n\t"
            "setc %[carry]"
            : "+a"(registers.Eax),
              "+b"(registers.Ebx),
              "+c"(registers.Ecx),
              "+d"(registers.Edx),
              "+S"(registers.Esi),
              "+D"(registers.Edi),
              [carry] "=qm"(carry)
            : [commandPort] "N"(DellSmi::CommandPort),
              [delayPort] "N"(DellSmi::DelayPort)
            : "memory", "cc");

        registers.Carry = carry;
    }

private:
    /// <summary>
    /// Retains the processor affinity replaced by the SMI transaction.
    /// </summary>
    AffinityGuard _affinity;

    /// <summary>
    /// Indicates that the command-port permission is owned by this object.
    /// </summary>
    bool _commandPortGranted = false;

    /// <summary>
    /// Indicates that the delay-port permission is owned by this object.
    /// </summary>
    bool _delayPortGranted = false;
};

/// <summary>
/// Stores the cached result of the Dell diagnostic signature probes.
/// </summary>
DellSmiTransport::PlatformState g_dellSmiPlatform = DellSmiTransport::PlatformState::Unknown;
#endif

/// <summary>
/// Executes an allowlisted Dell SMI transaction and copies its validated response to the packet.
/// </summary>
/// <param name="packet">The hardware-access request and response packet.</param>
/// <param name="error">Receives a validation, permission, affinity or firmware error.</param>
/// <returns>Whether the firmware transaction and access cleanup succeeded.</returns>
bool execute_smi_call(
    HAWKHardwareAccessPacket& packet,
    int& error)
{
#if defined(__i386__) || defined(__x86_64__)
    const auto smiPort = packet.Reserved2 != 0
        ? packet.Reserved2
        : DellSmi::CommandPort;

    const bool isWrite = packet.Operation == HAWKHardwareAccessOperation::Write;

    if ((packet.Operation != HAWKHardwareAccessOperation::Read && !isWrite)
     || packet.Address > DellSmi::MaximumCommand
     || packet.Offset > DellSmi::MaximumArgument
     || packet.Value > DellSmi::MaximumExtraValue
     || (packet.Length != 2 && packet.Length != 4)
     || smiPort != DellSmi::CommandPort
     || !DellSmi::IsSupportedCommand(static_cast<std::uint32_t>(packet.Address), isWrite))
    {
        error = EINVAL;

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    LinuxDellSmiAccess access;
    DellSmi::Registers registers {};

    if (!DellSmiTransport::execute(
        access,
        g_dellSmiPlatform,
        static_cast<std::uint32_t>(packet.Address),
        packet.Offset,
        static_cast<std::uint32_t>(packet.Value),
        isWrite,
        registers,
        error))
    {
        return false;
    }

    packet.Address   = registers.Eax;
    packet.Offset    = registers.Ebx;
    packet.Reserved2 = registers.Ecx;
    packet.Value     = (static_cast<std::uint64_t>(registers.Ebx) << 32) | registers.Eax;

    return true;
#else
    static_cast<void>(packet);
    error = ENOTSUP;

    return false;
#endif
}

bool access_hardware_packet(HAWKHardwareAccessPacket& packet, int& error)
{
    if (packet.Version != 1
     || packet.Size < sizeof(packet)
     || (packet.Length != 1
      && packet.Length != 2
      && packet.Length != 4
      && packet.Length != 8))
    {
        error = EINVAL;

        return false;
    }

    std::string path;
    std::uint64_t offset = 0;

    switch (packet.Space)
    {
        case HAWKHardwareAccessSpace::IoPort:
        {
            if (packet.Length == 8
             || packet.Address > std::numeric_limits<std::uint16_t>::max()
             || packet.Offset > std::numeric_limits<std::uint16_t>::max()
             || packet.Address + packet.Offset
                > std::numeric_limits<std::uint16_t>::max()
             || packet.Address + packet.Offset + packet.Length
                > static_cast<std::uint64_t>(
                    std::numeric_limits<std::uint16_t>::max()) + 1u)
            {
                error = EINVAL;

                return false;
            }

            path   = "/dev/port";
            offset = packet.Address + packet.Offset;
        } break;
        case HAWKHardwareAccessSpace::PciConfiguration:
        {
            if (packet.Offset > 4096u
             || packet.Length > 4096u - packet.Offset)
            {
                error = EINVAL;

                return false;
            }

            path   = pci_config_path(packet.Address);
            offset = packet.Offset;
        } break;
        case HAWKHardwareAccessSpace::PhysicalMemory:
        {
            if (packet.Address
                > std::numeric_limits<std::uint64_t>::max() - packet.Offset)
            {
                error = EOVERFLOW;

                return false;
            }

            path   = "/dev/mem";
            offset = packet.Address + packet.Offset;
        } break;
        case HAWKHardwareAccessSpace::IndexedIoPort:
        {
            if ((packet.Length != 1 && packet.Length != 4)
             || packet.Address
                > static_cast<std::uint64_t>(
                    std::numeric_limits<std::uint16_t>::max()) + 1u
                  - (2u * packet.Length))
            {
                error = EINVAL;

                return false;
            }

            std::lock_guard<std::mutex> guard(g_accessMutex);

            const auto indexLength = static_cast<std::size_t>(packet.Length);

            if (!write_binary_at(
                    "/dev/port",
                    packet.Address,
                    &packet.Offset,
                    indexLength,
                    error))
            {
                return false;
            }

            if (packet.Operation == HAWKHardwareAccessOperation::Read)
            {
                packet.Value = 0;

                return read_binary_at(
                    "/dev/port",
                    packet.Address + indexLength,
                    &packet.Value,
                    indexLength,
                    error);
            }

            return write_binary_at(
                "/dev/port",
                packet.Address + indexLength,
                &packet.Value,
                indexLength,
                error);
        }
        case HAWKHardwareAccessSpace::SmiCall:
            return execute_smi_call(packet, error);
        default:
        {
            error = 0;

            return false;
        }
    }

    if (packet.Operation == HAWKHardwareAccessOperation::Read)
    {
        packet.Value = 0;

        return read_binary_at(
            path,
            offset,
            &packet.Value,
            packet.Length,
            error);
    }

    if (packet.Operation == HAWKHardwareAccessOperation::Write)
    {
        return write_binary_at(
            path,
            offset,
            &packet.Value,
            packet.Length,
            error);
    }

    error = EINVAL;

    return false;
}

bool handle_hardware_access(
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
            sizeof(HAWKHardwareAccessPacket),
            error))
    {
        return false;
    }

    auto& packet = *static_cast<HAWKHardwareAccessPacket*>(output);

    if (!access_hardware_packet(packet, error))
    {
        return false;
    }

    bytesReturned = sizeof(packet);

    return true;
}

bool handle_amd_fch(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuAmdFchPacket packet { 0 };

    if (input == nullptr || inputSize < sizeof(packet))
    {
        error = EINVAL;

        return false;
    }

    std::memcpy(&packet, input, sizeof(packet));

    const auto expectedOperation = write
        ? CpuRegisterOperation::Write
        : CpuRegisterOperation::Read;

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Operation != expectedOperation
     || !is_scalar_width(packet.Width)
     || packet.Register > AmdFchMmioLength
     || packet.Width > AmdFchMmioLength - packet.Register)
    {
        error = EINVAL;

        return false;
    }

    packet.Value = write ? packet.Value : 0;
    const auto address = AmdFchMmioBase + packet.Register;

    const auto succeeded = write
        ? write_binary_at(
            "/dev/mem",
            address,
            &packet.Value,
            packet.Width,
            error)
        : read_binary_at(
            "/dev/mem",
            address,
            &packet.Value,
            packet.Width,
            error);

    if (!succeeded)
    {
        return false;
    }

    if (!write)
    {
        if (output == nullptr || outputSize < sizeof(packet))
        {
            error = ENOBUFS;

            return false;
        }

        std::memcpy(output, &packet, sizeof(packet));
        bytesReturned = sizeof(packet);
    }

    return true;
}

bool handle_amd_pci_config_read(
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
            sizeof(CpuAmdPciConfigPacket),
            error))
    {
        return false;
    }

    auto& packet = *static_cast<CpuAmdPciConfigPacket*>(output);

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Device > 31
     || packet.Function > 7
     || !is_scalar_width(packet.Width)
     || packet.Offset > 4096
     || packet.Width > 4096 - packet.Offset)
    {
        error = EINVAL;

        return false;
    }

    const auto configPath = pci_config_path(
        0,
        packet.Bus,
        packet.Device,
        packet.Function);
    std::uint32_t vendor = 0;

    if (!parse_hex_file(
            std::filesystem::path(configPath).parent_path() / "vendor",
            vendor)
     || vendor != PciVendorIdentifiers::AmdVendorID)
    {
        error = ENODEV;

        return false;
    }

    packet.Value = 0;

    if (!read_binary_at(
            configPath,
            packet.Offset,
            &packet.Value,
            packet.Width,
            error))
    {
        return false;
    }

    bytesReturned = sizeof(packet);

    return true;
}

bool handle_intel_mchbar_read(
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
            sizeof(CpuIntelMchbarReadPacket),
            error))
    {
        return false;
    }

    auto& packet = *static_cast<CpuIntelMchbarReadPacket*>(output);

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Device > 31
     || packet.Function > 7
     || (packet.Width != 4 && packet.Width != 8)
     || packet.BarRegister > 0xFC
     || (packet.BarRegister % sizeof(std::uint32_t)) != 0)
    {
        error = EINVAL;

        return false;
    }

    const auto configPath = pci_config_path(
        packet.Segment,
        packet.Bus,
        packet.Device,
        packet.Function);
    std::uint32_t vendor = 0;

    if (!parse_hex_file(
            std::filesystem::path(configPath).parent_path() / "vendor",
            vendor)
     || vendor != PciVendorIdentifiers::IntelVendorID)
    {
        error = ENODEV;

        return false;
    }

    std::uint32_t barLow = 0;

    if (!read_binary_at(
            configPath,
            packet.BarRegister,
            &barLow,
            sizeof(barLow),
            error)
     || (barLow & 1u) == 0)
    {
        if (error == 0)
        {
            error = ENODEV;
        }

        return false;
    }

    std::uint64_t baseAddress = barLow;

    if (packet.BarRegister == 0x48)
    {
        std::uint32_t barHigh = 0;

        if (!read_binary_at(
                configPath,
                packet.BarRegister + sizeof(barLow),
                &barHigh,
                sizeof(barHigh),
                error))
        {
            return false;
        }

        baseAddress |= static_cast<std::uint64_t>(barHigh) << 32;
    }

    baseAddress &= ~0x7FFFull;

    if (baseAddress == 0
     || baseAddress > std::numeric_limits<std::uint64_t>::max()
                      - packet.RegisterOffset)
    {
        error = EINVAL;

        return false;
    }

    packet.Value = 0;

    if (!read_binary_at(
            "/dev/mem",
            baseAddress + packet.RegisterOffset,
            &packet.Value,
            packet.Width,
            error))
    {
        return false;
    }

    bytesReturned = sizeof(packet);

    return true;
}

bool handle_cpuid(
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
            sizeof(CpuCpuidPacket),
            error))
    {
        return false;
    }

    auto& packet = *static_cast<CpuCpuidPacket*>(output);

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Target.Number >= 64)
    {
        error = EINVAL;

        return false;
    }

#if defined(__i386__) || defined(__x86_64__)
    AffinityGuard affinity;

    if (!affinity.pin(packet.Target, error))
    {
        return false;
    }

    __cpuid_count(
        packet.Leaf,
        packet.Subleaf,
        packet.Eax,
        packet.Ebx,
        packet.Ecx,
        packet.Edx);

    if (!affinity.restore(error))
    {
        return false;
    }

    bytesReturned = sizeof(packet);
    error = 0;

    return true;
#else
    error = 0;

    return false;
#endif
}

#if defined(__i386__) || defined(__x86_64__)
bool handle_amd_legacy_bus_calibration(CpuClockMeasurementPacket& packet, int& error);
#endif

bool handle_clock_measurement(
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
            sizeof(CpuClockMeasurementPacket),
            error))
    {
        return false;
    }

    auto& packet = *static_cast<CpuClockMeasurementPacket*>(output);

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Target.Number >= 64)
    {
        error = EINVAL;

        return false;
    }

#if defined(__i386__) || defined(__x86_64__)
    if (packet.Kind == CpuClockMeasurementKind::AmdLegacyBusCalibration)
    {
        if (!handle_amd_legacy_bus_calibration(packet, error))
        {
            return false;
        }

        bytesReturned = sizeof(packet);

        return true;
    }

    if (packet.Kind != CpuClockMeasurementKind::TimestampCounter
     && packet.Kind != CpuClockMeasurementKind::AperfMperf
     && packet.Kind != CpuClockMeasurementKind::IntelLastLevelCacheMisses)
    {
        error = 0;

        return false;
    }

    const auto cpuNumber =
        static_cast<unsigned int>(packet.Target.Group) * 64u
      + static_cast<unsigned int>(packet.Target.Number);

    if (packet.Kind == CpuClockMeasurementKind::IntelLastLevelCacheMisses)
    {
        // Let the kernel PMU scheduler own the event; direct MSR programming would conflict with perf.
        perf_event_attr attributes = {};
        attributes.type = PERF_TYPE_HARDWARE;
        attributes.size = sizeof(attributes);
        attributes.config = PERF_COUNT_HW_CACHE_MISSES;
        attributes.disabled = 1;
        attributes.exclude_hv = 1;

        const auto descriptor = static_cast<int>(::syscall(
            __NR_perf_event_open,
            &attributes,
            -1,
            static_cast<int>(cpuNumber),
            -1,
            PERF_FLAG_FD_CLOEXEC));

        if (descriptor < 0)
        {
            error = errno;
            return false;
        }

        if (::ioctl(descriptor, PERF_EVENT_IOC_RESET , 0) < 0
         || ::ioctl(descriptor, PERF_EVENT_IOC_ENABLE, 0) < 0)
        {
            error = errno;
            ::close(descriptor);
            return false;
        }

        const auto duration = std::max(
            MinimumClockDurationMicroseconds,
            std::min(MaximumClockDurationMicroseconds, packet.DurationMicroseconds));

        const auto start = std::chrono::steady_clock::now();

        std::this_thread::sleep_for(std::chrono::microseconds(duration));

        const auto end = std::chrono::steady_clock::now();
        const auto disableResult = ::ioctl(descriptor, PERF_EVENT_IOC_DISABLE, 0);
        const auto disableError = errno;

        std::uint64_t count = 0;

        const auto readLength = ::read(descriptor, &count, sizeof(count));
        const auto readError = errno;

        ::close(descriptor);

        if (disableResult < 0 || readLength != sizeof(count))
        {
            error = disableResult < 0 ? disableError : readLength < 0 ? readError : EIO;
            return false;
        }

        packet.TimestampStart = 0;
        packet.TimestampEnd = 0;
        packet.CounterStart = 0;
        packet.CounterEnd = count;
        packet.ReferenceStart = 0;
        packet.ReferenceEnd = 0;
        packet.ElapsedNanoseconds = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());

        bytesReturned = sizeof(packet);

        error = 0;

        return true;
    }

    const auto msrPath =
        std::string("/dev/cpu/")
      + std::to_string(cpuNumber)
      + "/msr";

    AffinityGuard affinity;

    if (!affinity.pin(packet.Target, error))
    {
        return false;
    }

    const auto duration = std::max(
        MinimumClockDurationMicroseconds,
        std::min(
            MaximumClockDurationMicroseconds,
            packet.DurationMicroseconds));

    packet.CounterStart   = 0;
    packet.CounterEnd     = 0;
    packet.ReferenceStart = 0;
    packet.ReferenceEnd   = 0;

    if (packet.Kind == CpuClockMeasurementKind::AperfMperf
     && (!read_binary_at(
            msrPath,
            0xE8,
            &packet.CounterStart,
            sizeof(packet.CounterStart),
            error)
      || !read_binary_at(
            msrPath,
            0xE7,
            &packet.ReferenceStart,
            sizeof(packet.ReferenceStart),
            error)))
    {
        return false;
    }

    const auto monotonicStart = std::chrono::steady_clock::now();
    _mm_lfence();
    packet.TimestampStart = __rdtsc();

    std::this_thread::sleep_for(std::chrono::microseconds(duration));

    _mm_lfence();
    packet.TimestampEnd = __rdtsc();
    const auto monotonicEnd = std::chrono::steady_clock::now();

    if (packet.Kind == CpuClockMeasurementKind::AperfMperf
     && (!read_binary_at(
            msrPath,
            0xE8,
            &packet.CounterEnd,
            sizeof(packet.CounterEnd),
            error)
      || !read_binary_at(
            msrPath,
            0xE7,
            &packet.ReferenceEnd,
            sizeof(packet.ReferenceEnd),
            error)))
    {
        return false;
    }

    packet.ElapsedNanoseconds = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            monotonicEnd - monotonicStart).count());

    if (!affinity.restore(error))
    {
        return false;
    }

    bytesReturned = sizeof(packet);
    error = 0;

    return true;
#else
    error = 0;

    return false;
#endif
}

/// <summary>
/// Reads a validated batch from one logical processor's read-only MSR descriptor.
/// </summary>
bool handle_msr_read_batch(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuMsrReadBatchHeader header {};

    if (input == nullptr || inputSize < sizeof(header))
    {
        error = EINVAL;

        return false;
    }

    std::memcpy(&header, input, sizeof(header));

    if (header.Version != 1
     || header.Target.Number >= 64
     || header.Count == 0
     || header.Count > CpuMsrReadBatchMaximumCount)
    {
        error = EINVAL;

        return false;
    }

    const auto entrySize = header.Count * sizeof(CpuMsrReadResult);
    const auto size = sizeof(header) + entrySize;

    if (header.Size != size || inputSize != size)
    {
        error = EINVAL;

        return false;
    }

    if (output == nullptr || outputSize < size)
    {
        error = ENOBUFS;

        return false;
    }

    CpuMsrReadResult entries[CpuMsrReadBatchMaximumCount];
    std::memcpy(entries, static_cast<const std::uint8_t*>(input) + sizeof(header), entrySize);

    const auto cpuNumber = static_cast<unsigned int>(header.Target.Group) * 64u + header.Target.Number;

    const auto path = std::string("/dev/cpu/") + std::to_string(cpuNumber) + "/msr";
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);

    if (fd < 0)
    {
        error = errno;

        return false;
    }

    // Read each register through the kernel MSR interface and keep the status of each read.
    for (std::uint32_t index = 0; index < header.Count; ++index)
    {
        auto& entry = entries[index];

        std::uint64_t value = 0;
        int readError = 0;

        const auto succeeded = read_binary_descriptor_at(fd, entry.Register, &value, sizeof(value), readError);

        entry.StatusCode = readError;
        entry.Value = succeeded ? value : 0;
    }

    ::close(fd);

    std::memcpy(output, &header, sizeof(header));
    std::memcpy(static_cast<std::uint8_t*>(output) + sizeof(header), entries, entrySize);

    bytesReturned = static_cast<std::uint32_t>(size);
    error = 0;

    return true;
}

bool handle_msr(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuMsrPacket packet { 0 };

    if (input == nullptr || inputSize < sizeof(packet))
    {
        error = EINVAL;

        return false;
    }

    std::memcpy(&packet, input, sizeof(packet));

    if (packet.Size < sizeof(packet)
     || packet.Version != 1
     || packet.Target.Number >= 64)
    {
        error = EINVAL;

        return false;
    }

    const auto cpuNumber =
        static_cast<unsigned int>(packet.Target.Group) * 64u
      + static_cast<unsigned int>(packet.Target.Number);

    const auto path =
        std::string("/dev/cpu/")
      + std::to_string(cpuNumber)
      + "/msr";

    const auto succeeded = write
        ? write_binary_at(
            path,
            packet.Register,
            &packet.Value,
            sizeof(packet.Value),
            error)
        : read_binary_at(
            path,
            packet.Register,
            &packet.Value,
            sizeof(packet.Value),
            error);

    if (!succeeded)
    {
        return false;
    }

    if (!write)
    {
        if (output == nullptr || outputSize < sizeof(packet))
        {
            error = ENOBUFS;

            return false;
        }

        std::memcpy(output, &packet, sizeof(packet));
        bytesReturned = sizeof(packet);
    }

    return true;
}
