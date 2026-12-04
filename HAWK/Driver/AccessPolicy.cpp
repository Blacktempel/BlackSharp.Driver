// SPDX-License-Identifier: MPL-2.0

#include <AccessPolicy.h>

#include <EmbeddedController/DellSmi.h>
#include <HardwareAccessPorts.h>

#ifndef HAWK_ENABLE_UNRESTRICTED_HARDWARE_ACCESS
/// <summary>
/// Keeps raw hardware access restricted to explicitly allowlisted resources unless a trusted build opts out.
/// </summary>
#define HAWK_ENABLE_UNRESTRICTED_HARDWARE_ACCESS 0
#endif

#ifndef HAWK_ENABLE_PHYSICAL_MEMORY_ACCESS
/// <summary>
/// Disables generic physical-memory reads unless a trusted build explicitly enables them.
/// </summary>
#define HAWK_ENABLE_PHYSICAL_MEMORY_ACCESS 0
#endif

#ifndef HAWK_ENABLE_PHYSICAL_MEMORY_WRITES
/// <summary>
/// Disables generic physical-memory writes unless a trusted build explicitly enables them.
/// </summary>
#define HAWK_ENABLE_PHYSICAL_MEMORY_WRITES 0
#endif

#ifndef HAWK_ENABLE_PCI_CONFIG_WRITES
/// <summary>
/// Disables generic PCI configuration writes unless a trusted build explicitly enables them.
/// </summary>
#define HAWK_ENABLE_PCI_CONFIG_WRITES 0
#endif

#ifndef HAWK_ENABLE_UNRESTRICTED_SMBUS_WRITES
/// <summary>
/// Restricts SMBus writes to known safe device/register combinations unless a trusted build opts out.
/// </summary>
#define HAWK_ENABLE_UNRESTRICTED_SMBUS_WRITES 0
#endif

namespace
{
    using namespace HardwareAccessPorts;

    /// <summary>
    /// Defines the byte length of the legacy PCI configuration space exposed by the policy.
    /// </summary>
    constexpr uint32 PciConfigurationSpaceSize = 0x100;

    /// <summary>
    /// Limits packed PCI bus/device/function addresses to the 16-bit encoding accepted by HAWK.
    /// </summary>
    constexpr uint32 MaximumPackedPciAddress   = 0xFFFF;

    /// <summary>
    /// Marks the first JEDEC SPD EEPROM address accepted by the SMBus policy.
    /// </summary>
    constexpr uint16 MemorySpdAddressBegin                     = 0x50;

    /// <summary>
    /// Marks the last JEDEC SPD EEPROM address accepted by the SMBus policy.
    /// </summary>
    constexpr uint16 MemorySpdAddressEnd                       = 0x57;

    /// <summary>
    /// Marks the first memory temperature-sensor address accepted by the SMBus policy.
    /// </summary>
    constexpr uint16 MemoryTemperatureAddressBegin             = 0x18;

    /// <summary>
    /// Marks the last memory temperature-sensor address accepted by the SMBus policy.
    /// </summary>
    constexpr uint16 MemoryTemperatureAddressEnd               = 0x1F;

    /// <summary>
    /// Selects DDR4 SPD page zero through the JEDEC page-address device.
    /// </summary>
    constexpr uint16 Ddr4SpdPageSelectAddress0                 = 0x36;

    /// <summary>
    /// Selects DDR4 SPD page one through the JEDEC page-address device.
    /// </summary>
    constexpr uint16 Ddr4SpdPageSelectAddress1                 = 0x37;

    /// <summary>
    /// Selects the active DDR5 SPD hub page.
    /// </summary>
    constexpr uint16 Ddr5SpdPageSelectRegister                 = 0x0B;

    /// <summary>
    /// Limits SPD5118 page selection to MR11 bits 2:0; bit 3 changes the addressing mode.
    /// </summary>
    constexpr uint8  Ddr5SpdMaximumPage                        = 0x07;

    /// <summary>
    /// Marks the first address in the secondary DDR5 PMIC range.
    /// </summary>
    constexpr uint16 Ddr5PmicSecondAddressBegin                = 0x40;

    /// <summary>
    /// Marks the last address in the secondary DDR5 PMIC range.
    /// </summary>
    constexpr uint16 Ddr5PmicSecondAddressEnd                  = 0x47;

    /// <summary>
    /// Marks the first address in the primary DDR5 PMIC range.
    /// </summary>
    constexpr uint16 Ddr5PmicFirstAddressBegin                 = 0x48;

    /// <summary>
    /// Marks the last address in the primary DDR5 PMIC range.
    /// </summary>
    constexpr uint16 Ddr5PmicFirstAddressEnd                   = 0x4F;

    /// <summary>
    /// Marks the first address in the tertiary DDR5 PMIC range.
    /// </summary>
    constexpr uint16 Ddr5PmicThirdAddressBegin                 = 0x60;

    /// <summary>
    /// Marks the last address in the tertiary DDR5 PMIC range.
    /// </summary>
    constexpr uint16 Ddr5PmicThirdAddressEnd                   = 0x67;

    /// <summary>
    /// Selects the DDR5 PMIC power telemetry channel.
    /// </summary>
    constexpr uint16 Ddr5PmicPowerSelectRegister               = 0x1A;

    /// <summary>
    /// Selects the DDR5 PMIC current or power-meter telemetry channel.
    /// </summary>
    constexpr uint16 Ddr5PmicCurrentOrPowerMeterSelectRegister = 0x1B;

    /// <summary>
    /// Configures the DDR5 PMIC telemetry ADC.
    /// </summary>
    constexpr uint16 Ddr5PmicAdcConfigurationRegister          = 0x30;

    /// <summary>
    /// Accepts only scalar widths implemented by the raw hardware access dispatcher.
    /// </summary>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedHardwareAccessLength(uint8 length)
    {
        return length == sizeof(uint8)
            || length == sizeof(uint16)
            || length == sizeof(uint32)
            || length == sizeof(uint64);
    }

    /// <summary>
    /// Recognizes the standard Super I/O configuration index/data port pairs.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsKnownSuperIoPort(uint16 port)
    {
        switch (port)
        {
            case SuperIoPrimaryIndexPort:
            case SuperIoPrimaryDataPort:
            case SuperIoSecondaryIndexPort:
            case SuperIoSecondaryDataPort:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Recognizes the primary and secondary ACPI embedded-controller command/data port pairs.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsKnownAcpiEcPort(uint16 port)
    {
        switch (port)
        {
            case AcpiEcPrimaryDataPort:
            case AcpiEcPrimaryCommandStatusPort:
            case AcpiEcSecondaryDataPort:
            case AcpiEcSecondaryCommandStatusPort:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Recognizes vendor mailbox ports used for embedded-controller communication.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsKnownEcMailboxPort(uint16 port)
    {
        switch (port)
        {
            case SuperIoLegacyLowIndexPort:
            case GigabyteEcMailboxStatusPort:
            case AsusEcMailboxCommandLowPort:
            case AsusEcMailboxCommandMiddlePort:
            case AsusEcMailboxCommandHighPort:
            case AsusEcMailboxDataPort:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Recognizes fixed vendor runtime ports that are safe to expose to the controlled access path.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsKnownSuperIoRuntimePort(uint16 port)
    {
        switch (port)
        {
            case NuvotonEsioPagePort:
            case NuvotonEsioIndexPort:
            case NuvotonEsioDataPort:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Accepts only JEDEC SPD EEPROM, memory-temperature, and DDR5 PMIC address ranges.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedMemoryModuleSmbusAddress(uint16 address)
    {
        return (address >= MemorySpdAddressBegin && address <= MemorySpdAddressEnd)
            || (address >= MemoryTemperatureAddressBegin && address <= MemoryTemperatureAddressEnd)
            || address == Ddr4SpdPageSelectAddress0
            || address == Ddr4SpdPageSelectAddress1;
    }

    /// <summary>
    /// Determines whether an SMBus address belongs to any supported DDR5 PMIC range.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsDdr5PmicAddress(uint16 address)
    {
        return (address >= Ddr5PmicFirstAddressBegin  && address <= Ddr5PmicFirstAddressEnd)
            || (address >= Ddr5PmicSecondAddressBegin && address <= Ddr5PmicSecondAddressEnd)
            || (address >= Ddr5PmicThirdAddressBegin  && address <= Ddr5PmicThirdAddressEnd);
    }

    /// <summary>
    /// Allows only the DDR5 PMIC selector writes needed to read telemetry.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedDdr5PmicTelemetryWrite(const SMBusTransferPacket& packet)
    {
        // Permit only selector/configuration bytes needed to expose read-only PMIC telemetry channels.
        if (packet.AccessKind != SMBusTransferAccessKind::Default
         || packet.Flags != SMBusTransferFlags::None
         || packet.Length != sizeof(uint8)
         || !IsDdr5PmicAddress(packet.Address))
        {
            return false;
        }

        return packet.Command == Ddr5PmicPowerSelectRegister
            || packet.Command == Ddr5PmicCurrentOrPowerMeterSelectRegister
            || packet.Command == Ddr5PmicAdcConfigurationRegister;
    }

    /// <summary>
    /// Validates the constrained process-call shape used to select a DDR5 SPD hub page.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedDdr5SpdPageProcessCall(const SMBusTransferPacket& packet)
    {
        // DDR5 SPD page selection is an allowlisted process-call shape with a zero high argument byte.
        return packet.AccessKind == SMBusTransferAccessKind::ProcessCallRead
            && packet.Flags == SMBusTransferFlags::None
            && packet.Length == sizeof(uint16)
            && packet.Address >= MemorySpdAddressBegin
            && packet.Address <= MemorySpdAddressEnd
            && packet.Command == Ddr5SpdPageSelectRegister
            && packet.Data[0] <= Ddr5SpdMaximumPage
            && packet.Data[1] == 0;
    }

    /// <summary>
    /// Applies width, overflow, address-range, direction, and build-time policy checks to a physical-memory request.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsPhysicalMemoryOperationAllowed(const HAWKHardwareAccessPacket& packet)
    {
        // Validate scalar width and checked effective address even when a compile-time unrestricted mode is enabled.
        if (!IsSupportedHardwareAccessLength(packet.Length)
         || DriverAccessPolicy::AddWouldOverflow(packet.Address, packet.Offset))
        {
            return false;
        }

#if HAWK_ENABLE_UNRESTRICTED_HARDWARE_ACCESS
        return true;
#elif HAWK_ENABLE_PHYSICAL_MEMORY_ACCESS
        if (packet.Operation == HAWKHardwareAccessOperation::Read)
        {
            return true;
        }

#if HAWK_ENABLE_PHYSICAL_MEMORY_WRITES
        return packet.Operation == HAWKHardwareAccessOperation::Write;
#else
        return false;
#endif
#else
        return false;
#endif
    }
}

namespace DriverAccessPolicy
{
    using namespace HardwareAccessPorts;

    /// <inheritdoc/>
    NTSTATUS ValidateIoctlAccess(PIRP irp, ACCESS_MASK requiredAccess)
    {
        return IoValidateDeviceIoControlAccess(irp, requiredAccess);
    }

    /// <inheritdoc/>
    NTSTATUS ValidateHardwareAccessIoctl(PIRP irp, HAWKHardwareAccessOperation operation)
    {
        // Translate protocol direction into the access right granted when the caller opened the control device.
        if (operation == HAWKHardwareAccessOperation::Read)
        {
            return ValidateIoctlAccess(irp, FILE_READ_ACCESS);
        }

        if (operation == HAWKHardwareAccessOperation::Write)
        {
            return ValidateIoctlAccess(irp, FILE_WRITE_ACCESS);
        }

        return STATUS_INVALID_PARAMETER;
    }

    /// <inheritdoc/>
    bool AddWouldOverflow(uint64 value, uint32 offset)
    {
        return value + offset < value;
    }

    /// <inheritdoc/>
    bool IsIoPortAccessAllowed(uint16 port, uint8 length, HAWKHardwareAccessOperation operation)
    {
        // Validate the complete port range before applying the narrower production allowlist.
        if (!IsSafeIoPortRange(port, length))
        {
            return false;
        }

#if HAWK_ENABLE_UNRESTRICTED_HARDWARE_ACCESS
        UNREFERENCED_PARAMETER(port);
        UNREFERENCED_PARAMETER(length);
        UNREFERENCED_PARAMETER(operation);

        return true;
#else
        if (length != sizeof(uint8))
        {
            return false;
        }

        // Raw writes to Super I/O selectors would bypass chip identity, bank, and register policy enforced elsewhere.
        const auto isSuperIoPort            = IsKnownSuperIoPort(port) || IsKnownSuperIoRuntimePort(port);
        const auto aliasesSuperIoConfigPort = port == SuperIoLegacyLowIndexPort;
        const auto isSupportedPort          = isSuperIoPort || IsKnownAcpiEcPort(port) || IsKnownEcMailboxPort(port);

        if (!isSupportedPort)
        {
            return false;
        }

        if (operation == HAWKHardwareAccessOperation::Read)
        {
            return true;
        }

        // Raw SuperIO writes would allow a caller to enter configuration mode
        // and modify arbitrary logical-device resources outside the driver policy.
        // The Gigabyte mailbox data port also aliases the 0x3F0 SuperIO port.
        return operation == HAWKHardwareAccessOperation::Write
            && !isSuperIoPort
            && !aliasesSuperIoConfigPort;
#endif
    }

    /// <inheritdoc/>
    bool IsIndexedIoPortAccessAllowed(uint16 indexPort, uint8 length, HAWKHardwareAccessOperation operation)
    {
        // Indexed operations cover both selector and data registers; validate their combined window.
        const uint32 portWindowLength = length == sizeof(uint8)
                                      ? 2u
                                      : length == sizeof(uint32) ? 2u * sizeof(uint32) : 0u;

        if (!IsSafeIoPortRange(indexPort, portWindowLength))
        {
            return false;
        }

#if HAWK_ENABLE_UNRESTRICTED_HARDWARE_ACCESS
        UNREFERENCED_PARAMETER(indexPort);
        UNREFERENCED_PARAMETER(length);
        UNREFERENCED_PARAMETER(operation);

        return true;
#else
        if (length != sizeof(uint8))
        {
            return false;
        }

        const auto isSuperIoPort = indexPort == SuperIoPrimaryIndexPort
                                || indexPort == SuperIoSecondaryIndexPort;

        if (operation == HAWKHardwareAccessOperation::Read)
        {
            return isSuperIoPort || indexPort == DellBiosMailboxIndexPort;
        }

        // Indexed SuperIO writes are equivalent to unrestricted configuration
        // or runtime register writes. The BIOS mailbox remains a separate,
        // explicitly allowlisted transport.
        return operation == HAWKHardwareAccessOperation::Write
            && indexPort == DellBiosMailboxIndexPort;
#endif
    }

    /// <inheritdoc/>
    bool IsPhysicalMemoryAccessAllowed(const HAWKHardwareAccessPacket& packet)
    {
        return IsPhysicalMemoryOperationAllowed(packet);
    }

    /// <inheritdoc/>
    bool IsSupportedSmbusWrite(const SMBusTransferPacket& packet)
    {
#if HAWK_ENABLE_UNRESTRICTED_HARDWARE_ACCESS || HAWK_ENABLE_UNRESTRICTED_SMBUS_WRITES
        UNREFERENCED_PARAMETER(packet);

        return true;
#else
        // Production writes are limited to memory-module protocols whose exact packet shapes are validated here.
        if (packet.Length == 0 || packet.Length > SMBUS_TRANSFER_MAX_LENGTH)
        {
            return false;
        }

        if (packet.AccessKind == SMBusTransferAccessKind::ProcessCallRead)
        {
            return IsSupportedDdr5SpdPageProcessCall(packet);
        }

        return packet.AccessKind == SMBusTransferAccessKind::Default
            && (IsSupportedMemoryModuleSmbusAddress(packet.Address)
             || IsSupportedDdr5PmicTelemetryWrite(packet));
#endif
    }

    /// <inheritdoc/>
    bool IsPciConfigurationAccessAllowed(const HAWKHardwareAccessPacket& packet)
    {
#if HAWK_ENABLE_UNRESTRICTED_HARDWARE_ACCESS
        UNREFERENCED_PARAMETER(packet);

        return true;
#else
        // Bound packed BDF, offset, and width to the conventional PCI configuration-space window.
        if (packet.Address > MaximumPackedPciAddress
         || packet.Offset >= PciConfigurationSpaceSize
         || packet.Length > PciConfigurationSpaceSize - packet.Offset)
        {
            return false;
        }

        if (packet.Operation == HAWKHardwareAccessOperation::Read)
        {
            return packet.Length == sizeof(uint8)
                || packet.Length == sizeof(uint16)
                || packet.Length == sizeof(uint32);
        }

#if HAWK_ENABLE_PCI_CONFIG_WRITES
        return packet.Operation == HAWKHardwareAccessOperation::Write
            && (packet.Length == sizeof(uint8) || packet.Length == sizeof(uint16) || packet.Length == sizeof(uint32));
#else
        return false;
#endif
#endif
    }

    /// <inheritdoc/>
    bool IsSupportedSmiPort(uint32 port)
    {
        return port == DellSmi::CommandPort;
    }

    /// <inheritdoc/>
    bool IsSupportedSmiCommand(uint32 command, bool isWrite)
    {
        // Only Dell telemetry/fan commands with known register conventions may enter firmware through SMI.
        return DellSmi::IsSupportedCommand(command, isWrite);
    }
}
