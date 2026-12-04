// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Mirrors the shared HAWK device and function-range identifiers for Linux control dispatch.
/// </summary>
constexpr std::uint32_t HawkDeviceType    = HAWK_DEVICE_TYPE;
constexpr std::uint32_t HawkCoreBase      = HAWK_IOCTL_CORE_BASE;
constexpr std::uint32_t HawkCpuBase       = HAWK_IOCTL_CPU_BASE;
constexpr std::uint32_t HawkEcBase        = HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE;
constexpr std::uint32_t HawkMainboardBase = HAWK_IOCTL_MAINBOARD_CHIP_BASE;
constexpr std::uint32_t HawkSmbusBase     = HAWK_IOCTL_SMBUS_BASE;
constexpr std::uint32_t HawkGpuBase       = HAWK_IOCTL_GPU_BASE;

/// <summary>
/// Encodes the buffered transfer method in a Windows-compatible control code.
/// </summary>
constexpr std::uint32_t MethodBuffered    = 0;

/// <summary>
/// Encodes the read-access bit in a Windows-compatible control code.
/// </summary>
constexpr std::uint32_t FileReadAccess    = 0x0001;

/// <summary>
/// Encodes the write-access bit in a Windows-compatible control code.
/// </summary>
constexpr std::uint32_t FileWriteAccess   = 0x0002;

/// <summary>
/// Preserves the Windows-sized-response error expected by managed callers.
/// </summary>
constexpr std::uint32_t ErrorMoreData     = 234;

/// <summary>
/// Locates the shared AMD FCH MMIO aperture used by the Linux backend.
/// </summary>
constexpr std::uint64_t AmdFchMmioBase    = AmdCommonHardware::AmdFchAcpiMmioBase;

/// <summary>
/// Defines the byte length of the shared AMD FCH MMIO aperture.
/// </summary>
constexpr std::uint32_t AmdFchMmioLength  = AmdCommonHardware::AmdFchMmioLength;

/// <summary>
/// Selects the shared AMD SMN address register.
/// </summary>
constexpr std::uint32_t AmdSmnAddress     = AmdCommonHardware::AmdSmnAddressOffset;

/// <summary>
/// Selects the shared AMD SMN data register.
/// </summary>
constexpr std::uint32_t AmdSmnData        = AmdCommonHardware::AmdSmnDataOffset;

/// <summary>
/// Rejects clock-measurement requests shorter than one millisecond.
/// </summary>
constexpr std::uint32_t MinimumClockDurationMicroseconds = 1000;

/// <summary>
/// Defines the maximum clock-measurement duration of one hundred milliseconds.
/// </summary>
constexpr std::uint32_t MaximumClockDurationMicroseconds = 100000;

/// <summary>
/// Encodes HAWK control codes for the Linux backend.
/// </summary>
constexpr std::uint32_t ctl_code(
    std::uint32_t deviceType,
    std::uint32_t function,
    std::uint32_t method,
    std::uint32_t access)
{
    return (deviceType << 16)
         | (access << 14)
         | (function << 2)
         | method;
}

constexpr std::uint32_t IoctlGetVersion = ctl_code(
    HawkDeviceType,
    HawkCoreBase + 0x01,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlHardwareAccess = ctl_code(
    HawkDeviceType,
    HawkCoreBase + 0x03,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlCpuAmdFchRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x00,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuAmdFchWrite = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x01,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlCpuAmdPciConfigRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x02,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuAmdSmnRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x05,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuAmdSmnWrite = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x06,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlCpuCpuid = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x08,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuIntelMchbarRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x0F,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuMeasureClock = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x15,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlCpuReadMsr = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x18,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuWriteMsr = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x1B,
    MethodBuffered,
    FileWriteAccess);

/// <summary>
/// Selects a read-only MSR batch for one logical processor.
/// </summary>
constexpr std::uint32_t IoctlCpuReadMsrBatch = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x1E,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlSmbusRead = ctl_code(
    HawkDeviceType,
    HawkSmbusBase + 0x00,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlEcMmioRead = ctl_code(
    HawkDeviceType,
    HawkEcBase + 0x00,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlEcCommand = ctl_code(
    HawkDeviceType,
    HawkEcBase + 0x01,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlEcGigabyteIteControl = ctl_code(
    HawkDeviceType,
    HawkEcBase + 0x02,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlIPMIRead = ctl_code(
    HawkDeviceType,
    HawkEcBase + 0x04,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlEcLenovoLegionControl = ctl_code(
    HawkDeviceType,
    HawkEcBase + 0x05,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

/// <summary>
/// Selects the H13SRA-TF BMC SPD page read.
/// </summary>
constexpr std::uint32_t IoctlIPMIH13SraSpdRead = ctl_code(
    HawkDeviceType,
    HawkEcBase + 0x06,
    MethodBuffered,
    FileReadAccess);

/// <summary>
/// Selects the H13SRA-TF BMC SPD hub thermal register read.
/// </summary>
constexpr std::uint32_t IoctlIPMIH13SraSpdThermalRead = ctl_code(
    HawkDeviceType,
    HawkEcBase + 0x07,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlMainboardDetect = ctl_code(
    HawkDeviceType,
    HawkMainboardBase + 0x00,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlMainboardIdentify = ctl_code(
    HawkDeviceType,
    HawkMainboardBase + 0x01,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlMainboardRegister = ctl_code(
    HawkDeviceType,
    HawkMainboardBase + 0x02,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

/// <summary>
/// Selects a read from an allowlisted Super I/O configuration register.
/// </summary>
constexpr std::uint32_t IoctlMainboardConfigurationRead = ctl_code(
    HawkDeviceType,
    HawkMainboardBase + 0x03,
    MethodBuffered,
    FileReadAccess);

/// <summary>
/// Selects the exact-chip Nuvoton runtime-lock control request.
/// </summary>
constexpr std::uint32_t IoctlMainboardConfigurationControl = ctl_code(
    HawkDeviceType,
    HawkMainboardBase + 0x04,
    MethodBuffered,
    FileWriteAccess);

/// <summary>
/// Selects live validation and registration of a Super I/O transport.
/// </summary>
constexpr std::uint32_t IoctlMainboardTransportRegister = ctl_code(
    HawkDeviceType,
    HawkMainboardBase + 0x05,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlSmbusIdentify = ctl_code(
    HawkDeviceType,
    HawkSmbusBase + 0x01,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlSmbusWrite = ctl_code(
    HawkDeviceType,
    HawkSmbusBase + 0x02,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlGpuNvidiaThermalRegistersRead = ctl_code(
    HawkDeviceType,
    HawkGpuBase + 0x00,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlGpuNvidiaI2CRead = ctl_code(
    HawkDeviceType,
    HawkGpuBase + 0x01,
    MethodBuffered,
    FileReadAccess);

/// <summary>
/// Selects the read-only request for individual NVIDIA memory-chip temperatures.
/// </summary>
constexpr std::uint32_t IoctlGpuNvidiaMemoryTemperatureRead = ctl_code(
    HawkDeviceType,
    HawkGpuBase + 0x02,
    MethodBuffered,
    FileReadAccess);

/// <summary>
/// Selects the allowlisted AMD GPU telemetry request.
/// </summary>
constexpr std::uint32_t IoctlGpuAmdMemoryTemperatureRead = ctl_code(
    HawkDeviceType,
    HawkGpuBase + 0x03,
    MethodBuffered,
    FileReadAccess);

/// <summary>
/// Selects the Cedar GPU telemetry request.
/// </summary>
constexpr std::uint32_t IoctlGpuAmdCedarTelemetryRead = ctl_code(
    HawkDeviceType,
    HawkGpuBase + 0x04,
    MethodBuffered,
    FileReadAccess);

static_assert(sizeof(DriverVersion) == 12);
static_assert(sizeof(HAWKHardwareAccessPacket) == 40);

static_assert(sizeof(NvidiaGpuThermalRegisterPacket) == 40);
static_assert(sizeof(NvidiaGpuMemoryTemperaturePacket) == 216);
static_assert(offsetof(NvidiaGpuMemoryTemperaturePacket, Topology) == 16);
static_assert(offsetof(NvidiaGpuMemoryTemperaturePacket, Temperatures) == 24);
static_assert(sizeof(NvidiaGpuI2CReadPacket) == 20);

static_assert(sizeof(AmdGpuMemoryTemperaturePacket) == 124);
static_assert(offsetof(AmdGpuMemoryTemperaturePacket, TemperatureRawValues) == 28);

static_assert(sizeof(blacksharp_sio_configuration_read) == 20);
static_assert(offsetof(blacksharp_sio_configuration_read, value) == 16);
static_assert(sizeof(blacksharp_sio_configuration_control) == 20);
static_assert(sizeof(blacksharp_sio_transport_registration) == 60);

static_assert(sizeof(CpuCpuidPacket) == 36);
static_assert(sizeof(CpuMsrPacket) == 28);
static_assert(sizeof(CpuAmdFchPacket) == 16);
static_assert(sizeof(CpuAmdPciConfigPacket) == 20);
static_assert(sizeof(CpuAmdSmnPacket) == 24);
static_assert(sizeof(CpuClockMeasurementPacket) == 76);
static_assert(sizeof(CpuIntelMchbarReadPacket) == 32);

static_assert(sizeof(SMBusDescriptor) == 40);
static_assert(sizeof(SMBusIdentificationResult) == 56);
static_assert(sizeof(SMBusTransferPacket) == 44);

/// <summary>
/// Describes one Linux I2C adapter and the PCI identity used to select it safely.
/// </summary>
struct I2CAdapter
{
    /// <summary>
    /// Identifies the Linux bus number assigned to the adapter.
    /// </summary>
    unsigned int BusNumber = 0;

    /// <summary>
    /// Locates the corresponding /dev/i2c device.
    /// </summary>
    std::string  DevicePath;

    /// <summary>
    /// Locates the PCI device backing this adapter when known.
    /// </summary>
    std::string  PciPath;

    /// <summary>
    /// Stores the adapter name reported by the I2C subsystem.
    /// </summary>
    std::string  Name;

    /// <summary>
    /// Identifies the PCI vendor when a PCI device backs the adapter.
    /// </summary>
    std::uint16_t VendorID     = 0;

    /// <summary>
    /// Identifies the PCI device when a PCI device backs the adapter.
    /// </summary>
    std::uint16_t DeviceID     = 0;

    /// <summary>
    /// Stores the packed PCI bus/device/function address.
    /// </summary>
    std::uint32_t PciAddress   = 0;

    /// <summary>
    /// Retains the PCI command bits needed by SMBus access checks.
    /// </summary>
    std::uint16_t PciCommand   = 0;

    /// <summary>
    /// Reports whether the controller protects SPD writes.
    /// </summary>
    bool HasSpdWriteProtection = false;

    /// <summary>
    /// Distinguishes the BlackSharp i801 forwarding adapter from its parent.
    /// </summary>
    bool IsBlackSharpI801      = false;
};

static_assert(sizeof(blacksharp_mainboard_chip_info) == 44);
static_assert(offsetof(blacksharp_mainboard_chip_info, vendor) == 8);
static_assert(offsetof(blacksharp_mainboard_chip_info, runtime_index_port) == 28);

static_assert(sizeof(blacksharp_mainboard_register_access) == 24);
static_assert(offsetof(blacksharp_mainboard_register_access, operation) == 13);
static_assert(offsetof(blacksharp_mainboard_register_access, value) == 20);

static_assert(sizeof(blacksharp_ec_mmio_read) == 48);
static_assert(offsetof(blacksharp_ec_mmio_read, register_offset) == 20);
static_assert(offsetof(blacksharp_ec_mmio_read, value) == 24);

static_assert(sizeof(blacksharp_ec_command) == 20);
static_assert(offsetof(blacksharp_ec_command, operation) == 12);

static_assert(sizeof(blacksharp_gigabyte_ite_packet) == 16);
static_assert(offsetof(blacksharp_gigabyte_ite_packet, operation) == 8);
static_assert(offsetof(blacksharp_gigabyte_ite_packet, session_active) == 11);
static_assert(offsetof(blacksharp_gigabyte_ite_packet, reserved) == 12);

/// <summary>
/// Serializes privileged access that depends on mutable hardware selection state.
/// </summary>
std::mutex g_accessMutex;

/// <summary>
/// Temporarily binds a native backend call to one logical processor and restores the original affinity.
/// </summary>
class AffinityGuard
{
public:
    /// <summary>
    /// Saves the current affinity and binds the calling thread to the requested processor.
    /// </summary>
    /// <param name="target">The processor group and number to select.</param>
    /// <param name="error">Receives a validation or Linux affinity error.</param>
    /// <returns>Whether the requested affinity was established.</returns>
    bool pin(const CpuLogicalProcessorTarget& target, int& error)
    {
        const auto cpuNumber =
            static_cast<unsigned int>(target.Group) * 64u
          + static_cast<unsigned int>(target.Number);

        if (cpuNumber >= static_cast<unsigned int>(CPU_SETSIZE))
        {
            error = EINVAL;

            return false;
        }

        if (sched_getaffinity(0, sizeof(_original), &_original) != 0)
        {
            error = errno;

            return false;
        }

        cpu_set_t requested { 0 };
        CPU_ZERO(&requested);
        CPU_SET(cpuNumber, &requested);

        if (sched_setaffinity(0, sizeof(requested), &requested) != 0)
        {
            error = errno;

            return false;
        }

        _active = true;
        error   = 0;

        return true;
    }

    /// <summary>
    /// Restores the affinity saved by <see cref="pin"/>.
    /// </summary>
    /// <param name="error">Receives a Linux affinity error when restoration fails.</param>
    /// <returns>Whether the original affinity is active again.</returns>
    bool restore(int& error)
    {
        if (!_active)
        {
            return true;
        }

        if (sched_setaffinity(0, sizeof(_original), &_original) != 0)
        {
            error = errno;

            return false;
        }

        _active = false;

        return true;
    }

    /// <summary>
    /// Makes a best-effort restoration if the caller did not explicitly restore affinity.
    /// </summary>
    ~AffinityGuard()
    {
        if (_active)
        {
            sched_setaffinity(0, sizeof(_original), &_original);
        }
    }

    /// <summary>
    /// Creates a guard with no active processor binding.
    /// </summary>
    AffinityGuard() = default;

    /// <summary>
    /// Prevents duplicating ownership of a saved affinity mask.
    /// </summary>
    AffinityGuard(const AffinityGuard&) = delete;

    /// <summary>
    /// Prevents assigning ownership of a saved affinity mask.
    /// </summary>
    AffinityGuard& operator=(const AffinityGuard&) = delete;

private:
    /// <summary>
    /// Retains the calling thread's affinity before pinning.
    /// </summary>
    cpu_set_t _original { 0 };

    /// <summary>
    /// Indicates that the calling thread is currently pinned by this guard.
    /// </summary>
    bool      _active = false;
};
