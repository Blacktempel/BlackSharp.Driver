// SPDX-License-Identifier: MPL-2.0

#if defined(__i386__) || defined(__x86_64__)

/// <summary>
/// Owns an MSR or perf descriptor used during legacy AMD clock calibration.
/// </summary>
class AmdCalibrationDescriptor
{
public:
    /// <summary>
    /// Stores the descriptor returned by the system call.
    /// </summary>
    /// <param name="descriptor">The open descriptor, or a negative value if opening failed.</param>
    explicit AmdCalibrationDescriptor(int descriptor) noexcept
        : _descriptor(descriptor)
    {
    }

    /// <summary>
    /// Closes the descriptor if it was opened.
    /// </summary>
    ~AmdCalibrationDescriptor()
    {
        if (_descriptor >= 0)
        {
            ::close(_descriptor);
        }
    }

    AmdCalibrationDescriptor(const AmdCalibrationDescriptor&) = delete;
    AmdCalibrationDescriptor& operator=(const AmdCalibrationDescriptor&) = delete;

    /// <summary>
    /// Returns the stored file descriptor.
    /// </summary>
    /// <returns>The descriptor, or a negative value if opening failed.</returns>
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
/// Checks whether the pinned processor advertises the original APERF MSR.
/// </summary>
/// <returns>True when CPUID reports the effective-frequency interface.</returns>
bool has_amd_calibration_aperf()
{
    constexpr unsigned int powerManagementLeaf = 0x00000006;
    constexpr unsigned int effectiveFrequencyMask = 1u << 0;

    unsigned int eax = 0;
    unsigned int ebx = 0;
    unsigned int ecx = 0;
    unsigned int edx = 0;

    return __get_cpuid(powerManagementLeaf, &eax, &ebx, &ecx, &edx)
        && (ecx & effectiveFrequencyMask) != 0;
}

/// <summary>
/// Checks whether the pinned processor advertises the AMD read-only APERF alias.
/// </summary>
/// <returns>True when CPUID reports the read-only effective-frequency interface.</returns>
bool has_amd_calibration_aperf_read_only()
{
    unsigned int eax = 0;
    unsigned int ebx = 0;
    unsigned int ecx = 0;
    unsigned int edx = 0;

    return __get_cpuid(AmdLegacyHardware::AmdLegacyAdvancedPowerManagementLeaf, &eax, &ebx, &ecx, &edx)
        && (edx & AmdLegacyHardware::AmdLegacyAperfReadOnlyCpuidMask) != 0;
}

/// <summary>
/// Keeps the calling thread active until the measurement deadline.
/// </summary>
/// <param name="deadline">The earliest completion time.</param>
/// <returns>The time observed at completion.</returns>
std::chrono::steady_clock::time_point wait_for_amd_calibration(std::chrono::steady_clock::time_point deadline)
{
    auto end = std::chrono::steady_clock::now();

    // Keep the pinned thread runnable.
    while (end < deadline)
    {
        _mm_pause();
        end = std::chrono::steady_clock::now();
    }

    return end;
}

/// <summary>
/// Reads the calling thread's accumulated CPU time.
/// </summary>
/// <param name="value">Receives the CPU time in nanoseconds.</param>
/// <returns>True when the thread CPU clock is available.</returns>
bool read_amd_calibration_thread_time(std::uint64_t& value)
{
    constexpr std::uint64_t nanosecondsPerSecond = 1000000000;
    timespec timestamp {};

    if (::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &timestamp) != 0)
    {
        return false;
    }

    value = static_cast<std::uint64_t>(timestamp.tv_sec) * nanosecondsPerSecond
          + static_cast<std::uint64_t>(timestamp.tv_nsec);

    return true;
}

/// <summary>
/// Samples a pinned processor's APERF and COFVID registers through a read-only MSR descriptor.
/// </summary>
/// <param name="msr">The open descriptor for the pinned processor.</param>
/// <param name="family">The decoded AMD processor family.</param>
/// <param name="duration">The minimum active sampling interval.</param>
/// <param name="packet">Receives cycle and COFVID values for a valid sample.</param>
/// <returns>True when APERF is available and the active sample is stable.</returns>
bool try_measure_amd_calibration_aperf(
    int msr,
    std::uint32_t family,
    std::chrono::microseconds duration,
    CpuClockMeasurementPacket& packet)
{
    using namespace AmdLegacyHardware;

    constexpr std::uint32_t aperfMsr = 0x000000E8;
    constexpr auto minimumAperfInterval = std::chrono::microseconds(MinimumAmdAperfCalibrationMicroseconds);

    if (duration < minimumAperfInterval)
    {
        return false;
    }

    const auto hasReadOnlyAperf = has_amd_calibration_aperf_read_only();
    const auto hasAperf         = has_amd_calibration_aperf();

    if (!hasReadOnlyAperf && !hasAperf)
    {
        return false;
    }

    int error = 0;

    if (family == 0x10)
    {
        std::uint64_t hardwareConfiguration = 0;

        // Family 10h requires the BIOS to select the core reference for effective-frequency counters.
        if (!read_binary_descriptor_at(msr, MsrAmdHardwareConfiguration, &hardwareConfiguration, sizeof(hardwareConfiguration), error)
         || (hardwareConfiguration & AmdLegacyTscFrequencySelectMask) == 0)
        {
            return false;
        }
    }

    std::uint64_t threadStart = 0;
    std::uint64_t threadEnd = 0;

    if (!read_binary_descriptor_at(msr, MsrAmdCofVidStatus, &packet.ReferenceStart, sizeof(packet.ReferenceStart), error)
     || !read_amd_calibration_thread_time(threadStart))
    {
        return false;
    }

    auto aperf       = hasReadOnlyAperf ? MsrAmdAperfReadOnly : aperfMsr;
    auto startBefore = std::chrono::steady_clock::now();

    if (!read_binary_descriptor_at(msr, aperf, &packet.CounterStart, sizeof(packet.CounterStart), error))
    {
        if (!hasReadOnlyAperf || !hasAperf)
        {
            return false;
        }

        // Use the original APERF MSR if the advertised read-only alias cannot be read.
        aperf       = aperfMsr;
        startBefore = std::chrono::steady_clock::now();

        if (!read_binary_descriptor_at(msr, aperf, &packet.CounterStart, sizeof(packet.CounterStart), error))
        {
            return false;
        }
    }

    const auto startAfter = std::chrono::steady_clock::now();
    const auto endBefore  = wait_for_amd_calibration(startAfter + duration);

    if (!read_binary_descriptor_at(msr, aperf, &packet.CounterEnd, sizeof(packet.CounterEnd), error))
    {
        return false;
    }

    const auto endAfter = std::chrono::steady_clock::now();

    if (!read_amd_calibration_thread_time(threadEnd)
     || !read_binary_descriptor_at(msr, MsrAmdCofVidStatus, &packet.ReferenceEnd, sizeof(packet.ReferenceEnd), error))
    {
        return false;
    }

    // Bound the uncertainty of the timestamp assigned to each APERF read.
    if (startAfter - startBefore > duration / 20 || endAfter - endBefore > duration / 20 || threadEnd < threadStart)
    {
        return false;
    }

    const auto start = startBefore + (startAfter - startBefore) / 2;
    const auto end   = endBefore   + (endAfter   - endBefore  ) / 2;

    const auto durationNanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
    const auto elapsedNanoseconds  = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    if (!AmdLegacyBusCalibration::IsValidAperfSample(packet, static_cast<std::uint64_t>(durationNanoseconds),
            static_cast<std::uint64_t>(elapsedNanoseconds), threadEnd - threadStart))
    {
        return false;
    }

    packet.ElapsedNanoseconds = static_cast<std::uint64_t>(elapsedNanoseconds);

    return true;
}

/// <summary>
/// Measures non-halted cycles and COFVID on a selected legacy AMD logical processor.
/// </summary>
/// <param name="packet">Selects the target and duration and receives the measurement.</param>
/// <param name="error">Receives the Linux error code on failure, or zero on success.</param>
/// <returns>True when the event covers a stable calibration interval.</returns>
bool handle_amd_legacy_bus_calibration(CpuClockMeasurementPacket& packet, int& error)
{
    using namespace AmdLegacyHardware;

    CpuInfo info;

    if (!query_cpu_info(packet.Target, info, error))
    {
        return false;
    }

    if (info.Vendor != CpuVendor::Amd || !IsAmdLegacyBusCalibrationFamily(info.Family))
    {
        error = ENOTSUP;

        return false;
    }

    const auto cpuNumber = static_cast<unsigned int>(packet.Target.Group) * 64u + packet.Target.Number;
    const auto msrPath   = std::string("/dev/cpu/") + std::to_string(cpuNumber) + "/msr";

    const AmdCalibrationDescriptor msr(::open(msrPath.c_str(), O_RDONLY | O_CLOEXEC));

    if (msr.get() < 0)
    {
        error = errno;

        return false;
    }

    AffinityGuard affinity;

    if (!affinity.pin(packet.Target, error))
    {
        return false;
    }

    packet.TimestampStart = 0;
    packet.TimestampEnd   = 0;

    const auto duration = std::chrono::microseconds(std::clamp(
        packet.DurationMicroseconds, MinimumAmdBusCalibrationMicroseconds, MaximumAmdBusCalibrationMicroseconds));

    if (try_measure_amd_calibration_aperf(msr.get(), info.Family, duration, packet))
    {
        return affinity.restore(error);
    }

    // Count the pinned thread's processor cycles in user and kernel mode through the kernel PMU scheduler.
    perf_event_attr attributes {};
    attributes.type        = PERF_TYPE_HARDWARE;
    attributes.size        = sizeof(attributes);
    attributes.config      = PERF_COUNT_HW_CPU_CYCLES;
    attributes.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
    attributes.disabled    = 1;
    attributes.pinned      = 1;
    attributes.exclude_hv  = 1;

    const AmdCalibrationDescriptor event(static_cast<int>(::syscall(
        __NR_perf_event_open, &attributes, 0, static_cast<int>(cpuNumber), -1, PERF_FLAG_FD_CLOEXEC)));

    if (event.get() < 0)
    {
        error = errno;

        return false;
    }

    if (!read_binary_descriptor_at(msr.get(), MsrAmdCofVidStatus, &packet.ReferenceStart, sizeof(packet.ReferenceStart), error))
    {
        return false;
    }

    if (::ioctl(event.get(), PERF_EVENT_IOC_ENABLE, 0) < 0)
    {
        error = errno;

        return false;
    }

    const auto start = std::chrono::steady_clock::now();
    const auto end   = wait_for_amd_calibration(start + duration);

    if (::ioctl(event.get(), PERF_EVENT_IOC_DISABLE, 0) < 0)
    {
        error = errno;

        return false;
    }

    if (!read_binary_descriptor_at(msr.get(), MsrAmdCofVidStatus, &packet.ReferenceEnd, sizeof(packet.ReferenceEnd), error))
    {
        return false;
    }

    AmdLegacyBusCalibration::PerfRead reading {};
    const auto readLength = ::read(event.get(), &reading, sizeof(reading));

    if (readLength != static_cast<ssize_t>(sizeof(reading)))
    {
        if (readLength < 0)
        {
            error = errno;
        }
        else
        {
            error = readLength == 0 ? EAGAIN : EIO;
        }

        return false;
    }

    if (!affinity.restore(error))
    {
        return false;
    }

    const auto durationNanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
    const auto elapsedNanoseconds  = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

    if (!AmdLegacyBusCalibration::IsValidSample(packet, reading,
            static_cast<std::uint64_t>(durationNanoseconds), static_cast<std::uint64_t>(elapsedNanoseconds)))
    {
        error = EAGAIN;

        return false;
    }

    // Use the perf counter's running time as the denominator for its cycle count.
    packet.CounterStart       = 0;
    packet.CounterEnd         = reading.Cycles;
    packet.ElapsedNanoseconds = reading.TimeRunning;
    error                     = 0;

    return true;
}

#endif
