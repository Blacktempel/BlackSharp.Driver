// SPDX-License-Identifier: MPL-2.0

#include <EmbeddedController/EmbeddedControllerAccess.h>

#include <Device.h>
#include <Driver/HardwareAccessSynchronization.h>
#include <HardwareAccessPorts.h>
#include <IOCTL.h>
#include <PciVendorIdentifiers.h>
#include <SuperIO/SuperIOConstants.h>
#include <SuperIO/SuperIOHelpers.h>

using namespace PciConfiguration;

using PciVendorIdentifiers::AmdVendorID;
using PciVendorIdentifiers::IntelVendorID;

namespace
{
    /// <summary>
    /// PCI configuration offset containing revision and class-code bytes.
    /// </summary>
    constexpr uint32 PciClassRevisionOffset = 0x08;

    /// <summary>
    /// PCI base-class code for bridge devices.
    /// </summary>
    constexpr uint8  PciIsaBridgeBaseClass  = 0x06;

    /// <summary>
    /// PCI subclass code identifying an ISA bridge.
    /// </summary>
    constexpr uint8  PciIsaBridgeSubClass   = 0x01;

    /// <summary>
    /// Restricts chipset bridge access to the legacy segment implemented by the packed PCI helpers.
    /// </summary>
    constexpr uint16 SupportedPciSegment    = 0;

    /// <summary>
    /// Restricts fixed chipset coordinates to the root PCI bus.
    /// </summary>
    constexpr uint8  SupportedPciBus        = 0;

    /// <summary>
    /// Conventional PCI device number of Intel's LPC/ISA bridge.
    /// </summary>
    constexpr uint8  IntelLpcDevice         = 31;

    /// <summary>
    /// Conventional PCI function number of Intel's LPC/ISA bridge.
    /// </summary>
    constexpr uint8  IntelLpcFunction       = 0;

    /// <summary>
    /// Conventional PCI device number of AMD's LPC/ISA bridge.
    /// </summary>
    constexpr uint8  AmdLpcDevice           = 20;

    /// <summary>
    /// Conventional PCI function number of AMD's LPC/ISA bridge.
    /// </summary>
    constexpr uint8  AmdLpcFunction         = 3;

    /// <summary>
    /// Intel LPC configuration offset containing the EC mailbox MMIO base.
    /// </summary>
    constexpr uint32 IntelEcMailboxBarConfigOffset        = 0xA8;

    /// <summary>
    /// Intel LPC configuration offset containing the CS1/GIR1 indexed-I/O base.
    /// </summary>
    constexpr uint32 IntelCs1Gir1ConfigOffset             = 0xAC;

    /// <summary>
    /// Clears control bits from the encoded CS1/GIR1 index-port base.
    /// </summary>
    constexpr uint32 IntelCs1Gir1IndexPortMask            = 0xFFFC;

    /// <summary>
    /// Locates the water-leak sensor index port within the CS1/GIR1 window.
    /// </summary>
    constexpr uint32 IntelCs1Gir1WaterLeakIndexPortOffset = 0x18;

    /// <summary>
    /// Selects the water-leak sensor register through the CS1/GIR1 index port.
    /// </summary>
    constexpr uint8  IntelCs1Gir1WaterLeakIndex           = 0x30;

    /// <summary>
    /// Intel LPC configuration offset containing the firmware telemetry MMIO base.
    /// </summary>
    constexpr uint32 IntelFirmwareBarConfigOffset         = 0x98;

    /// <summary>
    /// Maximum accepted Intel firmware MMIO window length, in bytes.
    /// </summary>
    constexpr uint32 IntelMmioRegionLength                = 0x10000;

    /// <summary>
    /// AMD LPC configuration offset containing the embedded-controller decode-enable bit.
    /// </summary>
    constexpr uint32 AmdEcControlConfigOffset  = 0x48;

    /// <summary>
    /// AMD LPC configuration offset containing the low half of the EC MMIO base.
    /// </summary>
    constexpr uint32 AmdEcBaseLowConfigOffset  = 0x60;

    /// <summary>
    /// AMD LPC configuration offset containing the high half of the EC MMIO base.
    /// </summary>
    constexpr uint32 AmdEcBaseHighConfigOffset = 0x62;

    /// <summary>
    /// AMD LPC control bit enabling the embedded-controller MMIO window.
    /// </summary>
    constexpr uint32 AmdEcControlEnableMask    = 0x20;

    /// <summary>
    /// Byte length of one ITE host-to-RAM MMIO window.
    /// </summary>
    constexpr uint32 IteH2RamMmioRegionLength = 0x1000;

    /// <summary>
    /// Super I/O configuration index ports considered when discovering an ITE H2RAM window.
    /// </summary>
    constexpr uint16 IteH2RamConfigPorts[] =
    {
        HardwareAccessPorts::SuperIoPrimaryIndexPort,
        HardwareAccessPorts::SuperIoSecondaryIndexPort,
    };

    /// <summary>
    /// Identifies the ITE IT5570 H2RAM layout.
    /// </summary>
    constexpr uint16 IteH2RamChipIDIt5570               = 0x5570;

    /// <summary>
    /// Identifies the ITE IT5571 H2RAM layout.
    /// </summary>
    constexpr uint16 IteH2RamChipIDIt5571               = 0x5571;

    /// <summary>
    /// Identifies the ITE IT8695 H2RAM layout.
    /// </summary>
    constexpr uint16 IteH2RamChipIDIt8695               = 0x8695;

    /// <summary>
    /// Identifies the ITE IT8733 H2RAM layout.
    /// </summary>
    constexpr uint16 IteH2RamChipIDIt8733               = 0x8733;

    /// <summary>
    /// Identifies the ITE IT8790 H2RAM layout.
    /// </summary>
    constexpr uint16 IteH2RamChipIDIt8790               = 0x8790;

    /// <summary>
    /// Selects the ITE logical device that exposes host-to-RAM configuration.
    /// </summary>
    constexpr uint8  IteH2RamLogicalDevice              = 0x0F;

    /// <summary>
    /// ITE configuration register containing the high MMIO base nibble and enable state.
    /// </summary>
    constexpr uint8  IteH2RamConfigRegisterHigh         = 0xF5;

    /// <summary>
    /// ITE configuration register containing the middle MMIO base byte.
    /// </summary>
    constexpr uint8  IteH2RamConfigRegisterMiddle       = 0xF6;

    /// <summary>
    /// Selector used to read the remaining high MMIO base bits on supported ITE devices.
    /// </summary>
    constexpr uint8  IteH2RamConfigRegisterHighSelector = 0xFC;

    /// <summary>
    /// Extracts the MMIO base bits stored in the high configuration register.
    /// </summary>
    constexpr uint8  IteH2RamHighRegisterMask           = 0xF0;

    /// <summary>
    /// Extracts the MMIO base bits returned by the high-address selector.
    /// </summary>
    constexpr uint8  IteH2RamHighSelectorMask           = 0x0F;

    /// <summary>
    /// Locates the GIGABYTE controller enable byte inside the secondary ITE H2RAM window.
    /// </summary>
    constexpr uint32 GigabyteIteControllerEnableOffset = 0x947;

    /// <summary>
    /// Defines the invalid open-bus value rejected by the GIGABYTE controller protocol.
    /// </summary>
    constexpr uint8  GigabyteIteControllerInvalidValue = 0xFF;

    /// <summary>
    /// Defines the AMD ISA bridge register offsets used to expose the secondary ITE H2RAM window.
    /// </summary>
    constexpr uint32 AmdIsaBridgeDecodeEnableOffset = 0x48;
    constexpr uint32 AmdIsaBridgeMemoryRangeOffset  = 0x60;
    constexpr uint32 AmdIsaBridgeRomRangeOffset     = 0x6C;

    /// <summary>
    /// Defines the AMD ISA bridge memory decode enable bit.
    /// </summary>
    constexpr uint32 AmdIsaBridgeDecodeEnableMask = 0x20;

    /// <summary>
    /// Defines the Intel ISA bridge register offsets used to expose the secondary ITE H2RAM window.
    /// </summary>
    constexpr uint32 IntelIsaBridgeBiosDecodeOffset  = 0xD8;
    constexpr uint32 IntelIsaBridgeMemoryRangeOffset = 0x98;

    /// <summary>
    /// Defines the Intel generic memory range enable bit.
    /// </summary>
    constexpr uint32 IntelIsaBridgeMemoryRangeEnableMask = 0x01;

    /// <summary>
    /// Identifies the file object that exclusively owns the GIGABYTE controller state snapshot.
    /// </summary>
    PFILE_OBJECT g_GigabyteIteControllerOwner = nullptr;

    /// <summary>
    /// Stores the raw controller byte captured when the current GIGABYTE session was acquired.
    /// </summary>
    uint8 g_GigabyteIteControllerOriginalValue = 0;

    /// <summary>
    /// Stores the last controller byte confirmed for the active GIGABYTE session.
    /// </summary>
    uint8 g_GigabyteIteControllerCurrentValue = 0;

    /// <summary>
    /// Records whether a GIGABYTE controller state snapshot is active.
    /// </summary>
    bool g_GigabyteIteControllerSessionActive = false;

    /// <summary>
    /// Defines the supported ISA bridge configuration layouts.
    /// </summary>
    enum class IsaBridgeConfigurationKind : uint8
    {
        Unknown = 0,
        Intel,
        Amd,
    };

    /// <summary>
    /// Stores an exact ISA bridge configuration snapshot for one short-lived H2RAM transaction.
    /// </summary>
    struct IsaBridgeConfiguration
    {
        /// <summary>
        /// Identifies the kind of ISA bridge configuration.
        /// </summary>
        IsaBridgeConfigurationKind Kind;

        /// <summary>
        /// Identifies the ISA bridge PCI function whose decode registers were captured.
        /// </summary>
        uint32                     PciAddress;

        /// <summary>
        /// Preserves the vendor-specific decode-enable or BIOS-decode register.
        /// </summary>
        uint32                     First;

        /// <summary>
        /// Preserves the vendor-specific generic memory-range register.
        /// </summary>
        uint32                     Second;

        /// <summary>
        /// Preserves AMD's ROM-range register; unused for Intel snapshots.
        /// </summary>
        uint32                     Third;
    };

    /// <summary>
    /// Legacy EC telemetry offset for the System 7/Pump channel.
    /// </summary>
    constexpr uint32 EcFanSystem7PumpLegacyOffset    = 0x000C0A;

    /// <summary>
    /// Legacy EC telemetry offset for the System 8/Pump channel.
    /// </summary>
    constexpr uint32 EcFanSystem8PumpLegacyOffset    = 0x000C0C;

    /// <summary>
    /// Current EC telemetry offset for the System 7/Pump channel.
    /// </summary>
    constexpr uint32 EcFanSystem7PumpOffset          = 0x000C10;

    /// <summary>
    /// Current EC telemetry offset for the System 8/Pump channel.
    /// </summary>
    constexpr uint32 EcFanSystem8PumpOffset          = 0x000C12;

    /// <summary>
    /// EC telemetry offset for the DDR cooling channel.
    /// </summary>
    constexpr uint32 EcFanDdrOffset                  = 0x000C14;

    /// <summary>
    /// AMD EC telemetry offset for the legacy System 7/Pump channel.
    /// </summary>
    constexpr uint32 AmdEcFanSystem7PumpLegacyOffset = 0x010C0A;

    /// <summary>
    /// AMD EC telemetry offset for the legacy System 8/Pump channel.
    /// </summary>
    constexpr uint32 AmdEcFanSystem8PumpLegacyOffset = 0x010C0C;

    /// <summary>
    /// AMD EC telemetry offset for the current System 7/Pump channel.
    /// </summary>
    constexpr uint32 AmdEcFanSystem7PumpOffset       = 0x010C10;

    /// <summary>
    /// AMD EC telemetry offset for the current System 8/Pump channel.
    /// </summary>
    constexpr uint32 AmdEcFanSystem8PumpOffset       = 0x010C12;

    /// <summary>
    /// AMD EC telemetry offset for the DDR cooling channel.
    /// </summary>
    constexpr uint32 AmdEcFanDdrOffset               = 0x010C14;

    /// <summary>
    /// AMD EC telemetry offset for the M.2 cooling channel.
    /// </summary>
    constexpr uint32 AmdEcFanM2Offset                = 0x010C16;

    /// <summary>
    /// First allowlisted byte of Intel's low firmware telemetry range.
    /// </summary>
    constexpr uint32 IntelFirmwareLowDataOffsetStart           = 0x400;

    /// <summary>
    /// Last allowlisted byte of Intel's low firmware telemetry range.
    /// </summary>
    constexpr uint32 IntelFirmwareLowDataOffsetEnd             = 0x442;

    /// <summary>
    /// First allowlisted byte of Intel's server temperature range.
    /// </summary>
    constexpr uint32 IntelFirmwareServerTemperatureOffsetStart = 0x502;

    /// <summary>
    /// Last allowlisted byte of Intel's server temperature range.
    /// </summary>
    constexpr uint32 IntelFirmwareServerTemperatureOffsetEnd   = 0x507;

    /// <summary>
    /// First allowlisted byte of Intel's server fan range.
    /// </summary>
    constexpr uint32 IntelFirmwareServerFanOffsetStart         = 0x508;

    /// <summary>
    /// Last allowlisted byte of Intel's server fan range.
    /// </summary>
    constexpr uint32 IntelFirmwareServerFanOffsetEnd           = 0x50A;

    /// <summary>
    /// First allowlisted byte of Intel's server voltage range.
    /// </summary>
    constexpr uint32 IntelFirmwareServerVoltageOffsetStart     = 0x510;

    /// <summary>
    /// Last allowlisted byte of Intel's server voltage range.
    /// </summary>
    constexpr uint32 IntelFirmwareServerVoltageOffsetEnd       = 0x51A;

    /// <summary>
    /// Determines whether the packet header satisfies the required constraints.
    /// </summary>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="version">The version used by the operation.</param>
    /// <param name="requiredSize">The required size used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsPacketHeaderValid(uint32 size, uint32 version, uint32 requiredSize)
    {
        return size >= requiredSize && version == EMBEDDED_CONTROLLER_ACCESS_VERSION;
    }

    /// <summary>
    /// Validates that a buffered I/O request supplies the minimum input and output packet sizes.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="requiredInput">The required input used by the operation.</param>
    /// <param name="requiredOutput">The required output used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateBuffer(void* buffer, uint32 inputLength, uint32 outputLength, uint32 requiredInput, uint32 requiredOutput)
    {
        if (buffer == nullptr)
        {
            return STATUS_INVALID_PARAMETER;
        }

        if (inputLength < requiredInput || outputLength < requiredOutput)
        {
            return STATUS_BUFFER_TOO_SMALL;
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Determines whether adding two unsigned physical-address values would overflow.
    /// </summary>
    /// <param name="left">The left used by the operation.</param>
    /// <param name="right">The right used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool AddOverflows(uint64 left, uint64 right)
    {
        return left + right < left;
    }

    /// <summary>
    /// Determines whether a scalar hardware access width is supported.
    /// </summary>
    /// <param name="width">The width used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedWidth(uint8 width)
    {
        return width == sizeof(uint8)
            || width == sizeof(uint16)
            || width == sizeof(uint32)
            || width == sizeof(uint64);
    }

    /// <summary>
    /// Determines whether a scalar access fits completely inside a region of the specified length.
    /// </summary>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="width">The width used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool FitsRegion(uint32 offset, uint8 width, uint32 length)
    {
        // Check the starting offset before subtraction so the upper-bound calculation cannot underflow.
        return IsSupportedWidth(width)
            && length != 0
            && offset <= length
            && width <= length - offset;
    }

    /// <summary>
    /// Determines whether a scalar access fits completely inside a half-open register range.
    /// </summary>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="width">The width used by the operation.</param>
    /// <param name="start">The start used by the operation.</param>
    /// <param name="end">The end used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool FitsRange(uint32 offset, uint8 width, uint32 start, uint32 end)
    {
        return IsSupportedWidth(width)
            && start < end
            && offset >= start
            && offset <= end
            && width <= end - offset;
    }

    /// <summary>
    /// Recognizes the board-independent fan and pump offsets shared by supported EC layouts.
    /// </summary>
    /// <param name="offset">The offset used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    constexpr bool IsCommonEcFanOffset(uint32 offset)
    {
        return offset == EcFanSystem7PumpLegacyOffset
            || offset == EcFanSystem8PumpLegacyOffset
            || offset == EcFanSystem7PumpOffset
            || offset == EcFanSystem8PumpOffset
            || offset == EcFanDdrOffset;
    }

    /// <summary>
    /// Recognizes the fan and pump bytes exposed through the ITE H2RAM window.
    /// </summary>
    /// <param name="offset">The offset used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    constexpr bool IsIteH2RamFanOffset(uint32 offset)
    {
        return offset == EcFanSystem7PumpLegacyOffset
            || offset == EcFanSystem8PumpLegacyOffset
            || offset == EcFanSystem7PumpOffset
            || offset == EcFanSystem8PumpOffset;
    }

    /// <summary>
    /// Recognizes the fan, pump, DDR, and M.2 bytes exposed by the supported AMD EC window.
    /// </summary>
    /// <param name="offset">The offset used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    constexpr bool IsAmdEcFanOffset(uint32 offset)
    {
        return offset == AmdEcFanSystem7PumpLegacyOffset
            || offset == AmdEcFanSystem8PumpLegacyOffset
            || offset == AmdEcFanSystem7PumpOffset
            || offset == AmdEcFanSystem8PumpOffset
            || offset == AmdEcFanDdrOffset
            || offset == AmdEcFanM2Offset;
    }

    /// <summary>
    /// Determines whether an Intel firmware-window byte offset belongs to an allowlisted sensor range.
    /// </summary>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="width">The width used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelFirmwareReadAllowed(uint32 offset, uint8 width)
    {
        return width == sizeof(uint8)
            && (FitsRange(offset, width, IntelFirmwareLowDataOffsetStart          , IntelFirmwareLowDataOffsetEnd          )
            ||  FitsRange(offset, width, IntelFirmwareServerTemperatureOffsetStart, IntelFirmwareServerTemperatureOffsetEnd)
            ||  FitsRange(offset, width, IntelFirmwareServerFanOffsetStart        , IntelFirmwareServerFanOffsetEnd        )
            ||  FitsRange(offset, width, IntelFirmwareServerVoltageOffsetStart    , IntelFirmwareServerVoltageOffsetEnd    ));
    }

    /// <summary>
    /// Determines whether the requested transport, register offset, and width form an allowlisted EC read.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsMmioRegisterReadAllowed(const EmbeddedControllerMmioReadPacket& packet)
    {
        // Each transport exposes a different register layout; approve its exact offset and width before discovery.
        switch (packet.Kind)
        {
            case EmbeddedControllerMmioReadKind::IntelPciBar:
                return packet.Width == sizeof(uint16) && IsCommonEcFanOffset(packet.RegisterOffset);
            case EmbeddedControllerMmioReadKind::IteH2Ram:
                return packet.Width == sizeof(uint16) && IsIteH2RamFanOffset(packet.RegisterOffset);
            case EmbeddedControllerMmioReadKind::IntelFirmwareBar:
                return IsIntelFirmwareReadAllowed(packet.RegisterOffset, packet.Width);
            case EmbeddedControllerMmioReadKind::AmdPciConfigRange:
                return packet.Width == sizeof(uint16) && IsAmdEcFanOffset(packet.RegisterOffset);
            case EmbeddedControllerMmioReadKind::IntelCs1Gir1IndexedIo:
            {
                return packet.Width == sizeof(uint8)
                    && packet.RegisterOffset == ((IntelCs1Gir1WaterLeakIndexPortOffset << 8) | IntelCs1Gir1WaterLeakIndex);
            }
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether a proposed device mapping overlaps physical system RAM.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool OverlapsSystemMemory(uint64 address, uint32 length)
    {
        // Embedded-controller MMIO must not alias ordinary RAM, even when firmware reports a plausible address.
        const uint64 end = address + length;

        if (length == 0 || end < address)
        {
            return true;
        }

        // If the RAM inventory is unavailable, fail closed rather than map unknown physical memory as a device.
        auto ranges = MmGetPhysicalMemoryRanges();

        if (ranges == nullptr)
        {
            return true;
        }

        bool overlaps = false;

        // Compare the requested EC mapping with every physical RAM range reported by the kernel.
        for (PPHYSICAL_MEMORY_RANGE range = ranges; range->NumberOfBytes.QuadPart != 0; ++range)
        {
            const auto   rangeStart  = static_cast<uint64>(range->BaseAddress.QuadPart);
            const auto   rangeLength = static_cast<uint64>(range->NumberOfBytes.QuadPart);
            const uint64 rangeEnd    = rangeStart + rangeLength;

            if (rangeEnd < rangeStart || (address < rangeEnd && end > rangeStart))
            {
                overlaps = true;
                break;
            }
        }

        // MmGetPhysicalMemoryRanges transfers ownership of this snapshot to the caller.
        ExFreePool(ranges);

        return overlaps;
    }

    /// <summary>
    /// Converts the validated packet bus/device/function tuple into the driver's packed PCI address.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>The value produced by PCI address from packet.</returns>
    uint32 PciAddressFromPacket(const EmbeddedControllerMmioReadPacket& packet)
    {
        return PciBusDevFunc(packet.Bus, packet.Device, packet.Function);
    }

    /// <summary>
    /// Validates a fixed PCI function as the expected ISA bridge.
    /// </summary>
    /// <param name="pciAddress">The trusted PCI address used by the operation.</param>
    /// <param name="expectedVendor">The expected vendor used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidatePciHostControllerAddress(uint32 pciAddress, uint16 expectedVendor)
    {
        uint16     vendor     = 0xFFFF;

        // Read the immutable vendor identifier before interpreting any device-specific bridge registers.
        auto       status     = Device::ReadPciConfigUInt16(pciAddress, VendorIDOffset, vendor);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (vendor != expectedVendor)
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint32 classRevision = 0;

        // Verify that the fixed BDF is an ISA bridge, not merely another function from the same vendor.
        status = Device::ReadPciConfigUInt32(pciAddress, PciClassRevisionOffset, classRevision);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto baseClass = static_cast<uint8>(classRevision >> 24);
        const auto subClass  = static_cast<uint8>(classRevision >> 16);

        return baseClass == PciIsaBridgeBaseClass && subClass == PciIsaBridgeSubClass
             ? STATUS_SUCCESS
             : STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Validates that a request targets the expected PCI host bridge function and vendor.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="expectedVendor">The expected vendor used by the operation.</param>
    /// <param name="expectedDevice">The expected device used by the operation.</param>
    /// <param name="expectedFunction">The expected function used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidatePciHostController(
        const EmbeddedControllerMmioReadPacket& packet,
        uint16 expectedVendor,
        uint8 expectedDevice,
        uint8 expectedFunction)
    {
        // Restrict resolution to the expected LPC/ISA bridge so an unrelated PCI BAR cannot be reinterpreted as EC
        // MMIO.
        if (packet.Segment  != SupportedPciSegment
         || packet.Bus      != SupportedPciBus
         || packet.Device   != expectedDevice
         || packet.Function != expectedFunction)
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Construct the BDF only after segment, bus, device, and function meet the transport contract.
        return ValidatePciHostControllerAddress(PciAddressFromPacket(packet), expectedVendor);
    }

    /// <summary>
    /// Maps and reads one allowlisted scalar value from device physical memory.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="width">The width used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadPhysicalValue(uint64 address, uint8 width, uint64& value)
    {
        // Keep the EC-specific address checks before using the shared scalar MMIO accessor.
        value = 0;

        if (!IsSupportedWidth(width) || AddOverflows(address, width) || OverlapsSystemMemory(address, width))
        {
            return STATUS_ACCESS_DENIED;
        }

        HAWKHardwareAccessPacket packet = {};
        packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
        packet.Operation = HAWKHardwareAccessOperation::Read;
        packet.Length    = width;
        packet.Address   = address;

        const auto status = Device::AccessPhysicalMemory(packet);

        if (NT_SUCCESS(status))
        {
            value = packet.Value;
        }

        return status;
    }

    /// <summary>
    /// Writes one byte to a validated device MMIO address and verifies the result.
    /// </summary>
    /// <param name="address">The physical device address used by the operation.</param>
    /// <param name="value">The byte value to write.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WritePhysicalByte(uint64 address, uint8 value)
    {
        if (AddOverflows(address, sizeof(uint8)) || OverlapsSystemMemory(address, sizeof(uint8)))
        {
            return STATUS_ACCESS_DENIED;
        }

        PHYSICAL_ADDRESS physicalAddress = { 0 };
        physicalAddress.QuadPart         = static_cast<LONGLONG>(address);

        // Map only the single byte that the allowlisted controller operation may modify.
        auto mapping = MmMapIoSpace(physicalAddress, sizeof(uint8), MmNonCached);

        if (mapping == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        auto registerAddress = reinterpret_cast<volatile UCHAR*>(mapping);

        // Perform one ordered byte write to the controller register.
        WRITE_REGISTER_UCHAR(registerAddress, value);

        // Read the same hardware register back so callers know the decoder accepted the new value.
        const auto verifiedValue = READ_REGISTER_UCHAR(registerAddress);

        // The controller register is never retained as a long-lived kernel mapping.
        MmUnmapIoSpace(mapping, sizeof(uint8));

        return verifiedValue == value ? STATUS_SUCCESS : STATUS_IO_DEVICE_ERROR;
    }

    /// <summary>
    /// Writes and verifies one PCI configuration register.
    /// </summary>
    /// <param name="pciAddress">The trusted PCI address used by the operation.</param>
    /// <param name="offset">The register offset used by the operation.</param>
    /// <param name="value">The exact register value to write.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WritePciConfigUInt32Verified(uint32 pciAddress, uint32 offset, uint32 value)
    {
        // Program the complete bridge register rather than partially modifying shared decode state.
        auto status = Device::WritePciConfigUInt32(pciAddress, offset, value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint32 verifiedValue = 0;

        // Confirm that the chipset committed the requested configuration value.
        status = Device::ReadPciConfigUInt32(pciAddress, offset, verifiedValue);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        return verifiedValue == value ? STATUS_SUCCESS : STATUS_IO_DEVICE_ERROR;
    }

    /// <summary>
    /// Retains the first failure while allowing all restoration writes to be attempted.
    /// </summary>
    /// <param name="candidate">The latest operation status.</param>
    /// <param name="aggregate">The aggregate restoration status.</param>
    void RecordFirstFailure(NTSTATUS candidate, NTSTATUS& aggregate)
    {
        if (NT_SUCCESS(aggregate) && !NT_SUCCESS(candidate))
        {
            aggregate = candidate;
        }
    }

    /// <summary>
    /// Captures the exact supported ISA bridge configuration before a temporary H2RAM decode change.
    /// </summary>
    /// <param name="configuration">Receives the captured configuration.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS CaptureIsaBridgeConfiguration(IsaBridgeConfiguration& configuration)
    {
        RtlZeroMemory(&configuration, sizeof(configuration));

        const auto intelPciAddress = PciBusDevFunc(SupportedPciBus, IntelLpcDevice, IntelLpcFunction);

        auto status = ValidatePciHostControllerAddress(intelPciAddress, IntelVendorID);

        if (NT_SUCCESS(status))
        {
            configuration.Kind       = IsaBridgeConfigurationKind::Intel;
            configuration.PciAddress = intelPciAddress;

            // Capture Intel's fixed-decode bitmap before changing the H2RAM window.
            status = Device::ReadPciConfigUInt32(
                intelPciAddress,
                IntelIsaBridgeBiosDecodeOffset,
                configuration.First);

            if (NT_SUCCESS(status))
            {
                // Capture Intel's generic memory-range decoder for exact restoration.
                status = Device::ReadPciConfigUInt32(
                    intelPciAddress,
                    IntelIsaBridgeMemoryRangeOffset,
                    configuration.Second);
            }

            return status;
        }

        if (status != STATUS_NOT_SUPPORTED)
        {
            return status;
        }

        const auto amdPciAddress = PciBusDevFunc(SupportedPciBus, AmdLpcDevice, AmdLpcFunction);

        status = ValidatePciHostControllerAddress(amdPciAddress, AmdVendorID);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        configuration.Kind       = IsaBridgeConfigurationKind::Amd;
        configuration.PciAddress = amdPciAddress;

        // Capture AMD's global decode-enable state before touching either range register.
        status = Device::ReadPciConfigUInt32(
            amdPciAddress,
            AmdIsaBridgeDecodeEnableOffset,
            configuration.First);

        if (NT_SUCCESS(status))
        {
            // Capture the AMD memory-range boundaries for exact restoration.
            status = Device::ReadPciConfigUInt32(
                amdPciAddress,
                AmdIsaBridgeMemoryRangeOffset,
                configuration.Second);
        }

        if (NT_SUCCESS(status))
        {
            // Capture the companion ROM-range decoder that participates in the temporary window.
            status = Device::ReadPciConfigUInt32(
                amdPciAddress,
                AmdIsaBridgeRomRangeOffset,
                configuration.Third);
        }

        return status;
    }

    /// <summary>
    /// Resolves the Intel fixed decode bit that covers a physical H2RAM base.
    /// </summary>
    /// <param name="baseAddress">The physical H2RAM base address.</param>
    /// <returns>The fixed decode bit, or zero when the address cannot be represented safely.</returns>
    uint32 GetIntelIsaBridgeDecodeMask(uint64 baseAddress)
    {
        if (baseAddress > MAXUINT32)
        {
            return 0;
        }

        const auto base = static_cast<uint32>(baseAddress);

        switch (base & 0xFFF00000u)
        {
            case 0xFF400000u: return 0x0001;
            case 0xFF500000u: return 0x0002;
            case 0xFF600000u: return 0x0004;
            case 0xFF700000u: return 0x0008;
            case 0xFF000000u: return 0x0001;
            case 0xFF100000u: return 0x0002;
            case 0xFF200000u: return 0x0004;
            case 0xFF300000u: return 0x0008;
        }

        switch (base & 0xFFF80000u)
        {
            case 0xFFC00000u: return 0x0100;
            case 0xFFC80000u: return 0x0200;
            case 0xFFD00000u: return 0x0400;
            case 0xFFD80000u: return 0x0800;
            case 0xFFE00000u: return 0x1000;
            case 0xFFE80000u: return 0x2000;
            case 0xFFF00000u: return 0x4000;
            case 0xFFF80000u: return 0x8000;
            case 0xFF800000u: return 0x0100;
            case 0xFF880000u: return 0x0200;
            case 0xFF900000u: return 0x0400;
            case 0xFF980000u: return 0x0800;
            case 0xFFA00000u: return 0x1000;
            case 0xFFA80000u: return 0x2000;
            case 0xFFB00000u: return 0x4000;
            case 0xFFB80000u: return 0x8000;
        }

        if ((base & 0xFFFF0000u) == 0x000E0000u)
        {
            return 0x0040;
        }

        if ((base & 0xFFFF0000u) == 0x000F0000u)
        {
            return 0x0080;
        }

        return 0;
    }

    /// <summary>
    /// Temporarily configures the supported ISA bridge to decode the secondary ITE H2RAM window.
    /// </summary>
    /// <param name="configuration">The captured bridge configuration.</param>
    /// <param name="baseAddress">The trusted secondary ITE H2RAM base.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS EnableSecondaryIteH2RamDecode(
        const IsaBridgeConfiguration& configuration,
        uint64 baseAddress)
    {
        if (baseAddress > MAXUINT32)
        {
            return STATUS_NOT_SUPPORTED;
        }

        const auto rangeStart = static_cast<uint32>(baseAddress >> 16);

        if (rangeStart > MAXUINT16 - 1)
        {
            return STATUS_NOT_SUPPORTED;
        }

        const auto rangeEnd = rangeStart + 1;

        switch (configuration.Kind)
        {
            case IsaBridgeConfigurationKind::Intel:
            {
                const auto decodeMask = GetIntelIsaBridgeDecodeMask(baseAddress);

                if (decodeMask == 0)
                {
                    return STATUS_NOT_SUPPORTED;
                }

                // Disable the generic range before changing either decoder register, then enable the final range.
                auto status = WritePciConfigUInt32Verified(
                    configuration.PciAddress,
                    IntelIsaBridgeMemoryRangeOffset,
                    configuration.Second & ~IntelIsaBridgeMemoryRangeEnableMask);

                if (NT_SUCCESS(status))
                {
                    status = WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        IntelIsaBridgeBiosDecodeOffset,
                        configuration.First & ~decodeMask);
                }

                if (NT_SUCCESS(status))
                {
                    status = WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        IntelIsaBridgeMemoryRangeOffset,
                        (rangeStart << 16) | IntelIsaBridgeMemoryRangeEnableMask);
                }

                return status;
            }
            case IsaBridgeConfigurationKind::Amd:
            {
                // Disable decoding while the two range registers are changed, then enable their final value.
                auto status = WritePciConfigUInt32Verified(
                    configuration.PciAddress,
                    AmdIsaBridgeDecodeEnableOffset,
                    configuration.First & ~AmdIsaBridgeDecodeEnableMask);

                if (NT_SUCCESS(status))
                {
                    status = WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        AmdIsaBridgeMemoryRangeOffset,
                        (rangeEnd << 16) | rangeStart);
                }

                if (NT_SUCCESS(status))
                {
                    status = WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        AmdIsaBridgeRomRangeOffset,
                        0xFFFF0000u | rangeEnd);
                }

                if (NT_SUCCESS(status))
                {
                    status = WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        AmdIsaBridgeDecodeEnableOffset,
                        configuration.First | AmdIsaBridgeDecodeEnableMask);
                }

                return status;
            }
            default:
                return STATUS_NOT_SUPPORTED;
        }
    }

    /// <summary>
    /// Restores an exact ISA bridge configuration snapshot.
    /// </summary>
    /// <param name="configuration">The bridge configuration to restore.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS RestoreIsaBridgeConfiguration(const IsaBridgeConfiguration& configuration)
    {
        NTSTATUS status = STATUS_SUCCESS;

        switch (configuration.Kind)
        {
            case IsaBridgeConfigurationKind::Intel:
            {
                RecordFirstFailure(
                    WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        IntelIsaBridgeMemoryRangeOffset,
                        configuration.Second & ~IntelIsaBridgeMemoryRangeEnableMask),
                    status);

                RecordFirstFailure(
                    WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        IntelIsaBridgeBiosDecodeOffset,
                        configuration.First),
                    status);

                RecordFirstFailure(
                    WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        IntelIsaBridgeMemoryRangeOffset,
                        configuration.Second),
                    status);
            } break;
            case IsaBridgeConfigurationKind::Amd:
            {
                RecordFirstFailure(
                    WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        AmdIsaBridgeDecodeEnableOffset,
                        configuration.First & ~AmdIsaBridgeDecodeEnableMask),
                    status);

                RecordFirstFailure(
                    WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        AmdIsaBridgeMemoryRangeOffset,
                        configuration.Second),
                    status);

                RecordFirstFailure(
                    WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        AmdIsaBridgeRomRangeOffset,
                        configuration.Third),
                    status);

                RecordFirstFailure(
                    WritePciConfigUInt32Verified(
                        configuration.PciAddress,
                        AmdIsaBridgeDecodeEnableOffset,
                        configuration.First),
                    status);
            } break;
            default:
                return STATUS_INVALID_DEVICE_STATE;
        }

        return status;
    }

    /// <summary>
    /// Resolves and validates an Intel EC MMIO base from the trusted LPC bridge BAR.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="barConfigOffset">The BAR config offset used by the operation.</param>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ResolveIntelMmioBase(
        const EmbeddedControllerMmioReadPacket& packet,
        uint32 barConfigOffset,
        uint64& baseAddress,
        uint32& length)
    {
        // Both Intel transports derive their trusted base from the validated LPC bridge.
        auto status = ValidatePciHostController(packet, IntelVendorID, IntelLpcDevice, IntelLpcFunction);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // User mode supplies only the BAR selector; PCI configuration supplies the physical address.
        uint32 rawBase = 0;

        // Read the BAR directly from PCI configuration; user mode cannot supply a physical address.
        status = Device::ReadPciConfigUInt32(PciAddressFromPacket(packet), barConfigOffset, rawBase);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (rawBase == 0 || rawBase == 0xFFFFFFFF || (rawBase & 0x1) == 0)
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Clear enable and attribute bits by applying the controller's 64-KiB alignment mask.
        baseAddress = rawBase & 0xFFFF0000ull;
        length      = IntelMmioRegionLength;

        return baseAddress != 0 ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Selects and reads the allowlisted Intel CS1GIR1 indexed-I/O register.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <param name="resolvedBaseAddress">The resolved base address used by the operation.</param>
    /// <param name="resolvedLength">The resolved length used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadIntelCs1Gir1IndexedByte(
        const EmbeddedControllerMmioReadPacket& packet,
        uint64& value,
        uint64& resolvedBaseAddress,
        uint32& resolvedLength)
    {
        // CS1GIR1 is an indexed I/O pair discovered through PCI configuration rather than an MMIO region.
        value               = 0;
        resolvedBaseAddress = 0;
        resolvedLength      = 0;

        if (packet.Width != sizeof(uint8))
        {
            return STATUS_INVALID_PARAMETER;
        }

        if ((packet.RegisterOffset & 0xFF000000u) != 0)
        {
            return STATUS_INVALID_PARAMETER;
        }

        const auto index = static_cast<uint8>(packet.RegisterOffset & 0xFF);

        const uint32 indexPortOffset = (packet.RegisterOffset >> 8) & 0xFFFF;

        if (index != IntelCs1Gir1WaterLeakIndex
         || indexPortOffset != IntelCs1Gir1WaterLeakIndexPortOffset)
        {
            return STATUS_INVALID_PARAMETER;
        }

        auto status = ValidatePciHostController(packet, IntelVendorID, IntelLpcDevice, IntelLpcFunction);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint16 rawBase = 0;

        // Resolve the chipset-owned index-port base from PCI configuration.
        status = Device::ReadPciConfigUInt16(PciAddressFromPacket(packet), IntelCs1Gir1ConfigOffset, rawBase);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Strip BAR flags, add the only allowed selector-window offset, and validate the adjacent data port.
        const uint32 indexPort = (rawBase & IntelCs1Gir1IndexPortMask) + indexPortOffset;

        if (rawBase == 0
         || rawBase == 0xFFFF
         || !HardwareAccessPorts::IsSafeIoPortRange(indexPort, 2))
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint8 byteValue = 0;

        // The caller holds the embedded-controller lock across selector write and data read, making the pair atomic.
        status = Device::WriteIoPortUInt8(static_cast<uint16>(indexPort), index);

        if (NT_SUCCESS(status))
        {
            // Read the adjacent data port after selecting the allowlisted water-leak register.
            status = Device::ReadIoPortUInt8(static_cast<uint16>(indexPort + 1), byteValue);
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        value               = byteValue;
        resolvedBaseAddress = indexPort;
        resolvedLength      = 2;

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Resolves and validates the AMD EC MMIO window described by LPC bridge configuration registers.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ResolveAmdMmioBase(const EmbeddedControllerMmioReadPacket& packet, uint64& baseAddress, uint32& length)
    {
        // AMD splits the EC window across low/high PCI registers and gates decoding with a control bit.
        auto status = ValidatePciHostController(packet, AmdVendorID, AmdLpcDevice, AmdLpcFunction);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto pciAddress = PciAddressFromPacket(packet);
        uint32     control    = 0;

        // Read the decode-control register before trusting the advertised EC range.
        status = Device::ReadPciConfigUInt32(pciAddress, AmdEcControlConfigOffset, control);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // A populated range is not accessible until firmware has enabled EC decoding.
        if ((control & AmdEcControlEnableMask) == 0)
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint16 baseLow  = 0;
        uint16 baseHigh = 0;

        // Read the lower 64-KiB page number of the EC window.
        status = Device::ReadPciConfigUInt16(pciAddress, AmdEcBaseLowConfigOffset, baseLow);

        if (NT_SUCCESS(status))
        {
            // Read the exclusive upper page number that completes the decoded EC window.
            status = Device::ReadPciConfigUInt16(pciAddress, AmdEcBaseHighConfigOffset, baseHigh);
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (baseLow == 0 || baseHigh == 0 || baseHigh <= baseLow)
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Registers describe a 64-KiB-granular half-open range [baseLow, baseHigh).
        baseAddress = static_cast<uint64>(baseLow) << 16;
        length      = static_cast<uint32>(baseHigh - baseLow) << 16;

        return length != 0 ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Reads and combines the two ITE Super I/O chip-identification registers.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <returns>The value produced by read ITE config chip ID.</returns>
    uint16 ReadIteConfigChipID(uint16 configIndexPort)
    {
        return static_cast<uint16>((static_cast<uint16>(ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDHigh)) << 8) | ReadConfigByte(configIndexPort, NuvotonConfigRegisterDeviceIDLow));
    }

    /// <summary>
    /// Recognizes ITE devices whose initial H2RAM mapping format can be decoded safely.
    /// </summary>
    /// <param name="chipID">The chip ID used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIteH2RamInitialChipID(uint16 chipID)
    {
        return chipID == IteH2RamChipIDIt8733
            || chipID == IteH2RamChipIDIt8695
            || chipID == IteH2RamChipIDIt8790;
    }

    /// <summary>
    /// Recognizes every ITE device accepted by the GIGABYTE H2RAM session implementation.
    /// </summary>
    /// <param name="chipID">The chip ID used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIteH2RamSupportedChipID(uint16 chipID)
    {
        return IsIteH2RamInitialChipID(chipID)
            || chipID == IteH2RamChipIDIt5570
            || chipID == IteH2RamChipIDIt5571;
    }

    /// <summary>
    /// Decodes an ITE H2RAM physical base from generation-specific configuration fields.
    /// </summary>
    /// <param name="chipID">The chip ID used by the operation.</param>
    /// <param name="highRegister">The high register used by the operation.</param>
    /// <param name="middleRegister">The middle register used by the operation.</param>
    /// <param name="highSelector">The high selector used by the operation.</param>
    /// <returns>The value produced by build ITE H2RAM base address.</returns>
    uint64 BuildIteH2RamBaseAddress(uint16 chipID, uint8 highRegister, uint8 middleRegister, uint8 highSelector)
    {
        // ITE generations encode the upper address bits differently despite sharing the same logical device registers.
        const uint32 high     = highRegister & IteH2RamHighRegisterMask;
        const uint32 middle   = middleRegister;
        const uint32 selector = highSelector & IteH2RamHighSelectorMask;

        uint32 upperWord = 0;

        if (chipID == IteH2RamChipIDIt8695)
        {
            upperWord = ((selector + 0xF0u) << 8) + middle;
        }
        else if (chipID == IteH2RamChipIDIt5570 || chipID == IteH2RamChipIDIt5571)
        {
            upperWord = (((selector & 0x01u) + 0xFEu) << 8) + middle;
        }
        else
        {
            upperWord = 0xFF00u + middle;
        }

        return static_cast<uint64>(((upperWord << 8) + high) << 8);
    }

    /// <summary>
    /// Attempts to resolve ITE H2RAM base at port.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <param name="resolvedChipID">Optionally receives the detected chip ID.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryResolveIteH2RamBaseAtPort(uint16 configIndexPort, uint64& baseAddress, uint16* resolvedChipID = nullptr)
    {
        // Some chips expose their ID before configuration entry; others require the legacy ITE unlock sequence.
        baseAddress = 0;

        if (resolvedChipID != nullptr)
        {
            *resolvedChipID = 0;
        }

        auto chipID            = ReadIteConfigChipID(configIndexPort);
        bool enteredConfigMode = false;

        if (!IsIteH2RamInitialChipID(chipID))
        {
            EnterIteSuperIoConfigLegacy(configIndexPort);

            enteredConfigMode = true;
            chipID            = ReadIteConfigChipID(configIndexPort);
        }

        if (!IsIteH2RamSupportedChipID(chipID))
        {
            if (enteredConfigMode)
            {
                ExitIteSuperIoConfig(configIndexPort);
            }

            return false;
        }

        // Preserve the selected logical device because configuration space is firmware-shared global state.
        const auto oldLogicalDeviceNumber = ReadConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect);

        WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, IteH2RamLogicalDevice);

        // Read all address components while H2RAM is selected, then restore the prior selection before returning.
        const auto highRegister   = static_cast<uint8>(ReadConfigByte(configIndexPort, IteH2RamConfigRegisterHigh) & IteH2RamHighRegisterMask);
        const auto middleRegister =                    ReadConfigByte(configIndexPort, IteH2RamConfigRegisterMiddle);
        const auto highSelector   = static_cast<uint8>(ReadConfigByte(configIndexPort, IteH2RamConfigRegisterHighSelector) & IteH2RamHighSelectorMask);

        WriteConfigByte(configIndexPort, SuperIoRegisterLogicalDeviceSelect, oldLogicalDeviceNumber);

        if (enteredConfigMode)
        {
            ExitIteSuperIoConfig(configIndexPort);
        }

        baseAddress = BuildIteH2RamBaseAddress(chipID, highRegister, middleRegister, highSelector);

        if (resolvedChipID != nullptr)
        {
            *resolvedChipID = chipID;
        }

        return baseAddress != 0;
    }

    /// <summary>
    /// Probes the standard Super I/O configuration ports and resolves a supported ITE H2RAM MMIO window.
    /// </summary>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ResolveIteH2RamMmioBase(uint64& baseAddress, uint32& length)
    {
        // Probe only standard Super I/O ports rather than scanning arbitrary I/O space for a matching chip signature.
        for (uint32 i = 0; i < ARRAYSIZE(IteH2RamConfigPorts); ++i)
        {
            if (TryResolveIteH2RamBaseAtPort(IteH2RamConfigPorts[i], baseAddress))
            {
                length = IteH2RamMmioRegionLength;

                return STATUS_SUCCESS;
            }
        }

        return STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Resolves only the secondary ITE chip models used by the GIGABYTE controller path.
    /// </summary>
    /// <param name="baseAddress">Receives the trusted secondary H2RAM base address.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ResolveGigabyteIteControllerBase(uint64& baseAddress)
    {
        uint16 chipID = 0;

        if (!TryResolveIteH2RamBaseAtPort(
                HardwareAccessPorts::SuperIoSecondaryIndexPort,
                baseAddress,
                &chipID)
         || !IsIteH2RamInitialChipID(chipID)
         || !FitsRegion(GigabyteIteControllerEnableOffset, sizeof(uint8), IteH2RamMmioRegionLength)
         || AddOverflows(baseAddress, GigabyteIteControllerEnableOffset))
        {
            return STATUS_NOT_SUPPORTED;
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Reads or writes the single allowlisted GIGABYTE controller byte while restoring ISA bridge configuration.
    /// </summary>
    /// <param name="write">Whether to write the supplied byte.</param>
    /// <param name="value">Supplies the write value or receives the read value.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AccessGigabyteIteControllerByte(bool write, uint8& value)
    {
        uint64 baseAddress = 0;
        auto   status      = ResolveGigabyteIteControllerBase(baseAddress);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        IsaBridgeConfiguration configuration = { };

        status = CaptureIsaBridgeConfiguration(configuration);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = EnableSecondaryIteH2RamDecode(configuration, baseAddress);

        if (NT_SUCCESS(status))
        {
            const auto address = baseAddress + GigabyteIteControllerEnableOffset;

            if (write)
            {
                status = WritePhysicalByte(address, value);
            }
            else
            {
                uint64 readValue = 0;

                status = ReadPhysicalValue(address, sizeof(uint8), readValue);

                if (NT_SUCCESS(status))
                {
                    value = static_cast<uint8>(readValue);
                }
            }
        }

        // Restoring the exact bridge snapshot is mandatory even if the controller access itself failed.
        const auto restoreStatus = RestoreIsaBridgeConfiguration(configuration);

        return NT_SUCCESS(status) ? restoreStatus : status;
    }

    /// <summary>
    /// Restores the captured GIGABYTE controller state while synchronization is already held.
    /// </summary>
    /// <param name="clearRegardless">Whether to release ownership even if hardware restoration fails.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS RestoreGigabyteIteControllerSessionLocked(bool clearRegardless)
    {
        if (!g_GigabyteIteControllerSessionActive)
        {
            return STATUS_SUCCESS;
        }

        auto value  = g_GigabyteIteControllerOriginalValue;
        auto status = AccessGigabyteIteControllerByte(true, value);

        if (NT_SUCCESS(status) || clearRegardless)
        {
            g_GigabyteIteControllerOwner         = nullptr;
            g_GigabyteIteControllerOriginalValue = 0;
            g_GigabyteIteControllerCurrentValue  = 0;
            g_GigabyteIteControllerSessionActive = false;
        }

        return status;
    }
}

namespace EmbeddedControllerAccess
{
    /// <inheritdoc/>
    void CleanupSession(PFILE_OBJECT fileObject)
    {
        if (fileObject == nullptr || KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            return;
        }

        HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

        if (!superIoGuard.IsAcquired())
        {
            return;
        }

        HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!embeddedControllerGuard.IsAcquired())
        {
            return;
        }

        if (g_GigabyteIteControllerSessionActive && g_GigabyteIteControllerOwner == fileObject)
        {
            // Cleanup cannot be retried by this closing handle, so release the stale owner even on hardware failure.
            RestoreGigabyteIteControllerSessionLocked(true);
        }
    }

    /// <inheritdoc/>
    void Cleanup()
    {
        if (KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            return;
        }

        HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

        if (!superIoGuard.IsAcquired())
        {
            return;
        }

        HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!embeddedControllerGuard.IsAcquired())
        {
            return;
        }

        // Driver teardown has no surviving owner that could retry, so always clear the session after best-effort restore.
        RestoreGigabyteIteControllerSessionLocked(true);
    }

    /// <inheritdoc/>
    NTSTATUS HandleGigabyteIteControl(
        PFILE_OBJECT fileObject,
        void* buffer,
        uint32 inputLength,
        uint32 outputLength,
        uint64& information)
    {
        information = 0;

        auto status = ValidateBuffer(
            buffer,
            inputLength,
            outputLength,
            sizeof(GigabyteIteControllerPacket),
            sizeof(GigabyteIteControllerPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (fileObject == nullptr || KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            return STATUS_INVALID_DEVICE_STATE;
        }

        auto packet = static_cast<GigabyteIteControllerPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(GigabyteIteControllerPacket))
         || packet->Reserved != 0
         || (packet->Operation == GigabyteIteControllerOperation::SetEnabled && packet->Enabled > 1))
        {
            return STATUS_INVALID_PARAMETER;
        }

        // Lock Super I/O before the EC in the shared order so configuration and session updates stay serialized.
        HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

        if (!superIoGuard.IsAcquired())
        {
            return superIoGuard.Status();
        }

        HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!embeddedControllerGuard.IsAcquired())
        {
            return embeddedControllerGuard.Status();
        }

        // A session belongs to its file object; other handles cannot change or release its hardware state.
        switch (packet->Operation)
        {
            case GigabyteIteControllerOperation::Acquire:
            {
                // Reacquiring through the owner is idempotent; first acquisition snapshots the register for restore.
                if (g_GigabyteIteControllerSessionActive)
                {
                    if (g_GigabyteIteControllerOwner != fileObject)
                    {
                        return STATUS_SHARING_VIOLATION;
                    }
                }
                else
                {
                    uint8 value = 0;

                    status = AccessGigabyteIteControllerByte(false, value);

                    if (!NT_SUCCESS(status))
                    {
                        return status;
                    }

                    if (value == GigabyteIteControllerInvalidValue)
                    {
                        return STATUS_DEVICE_NOT_CONNECTED;
                    }

                    g_GigabyteIteControllerOwner         = fileObject;
                    g_GigabyteIteControllerOriginalValue = value;
                    g_GigabyteIteControllerCurrentValue  = value;
                    g_GigabyteIteControllerSessionActive = true;
                }

                packet->Enabled         = g_GigabyteIteControllerCurrentValue != 0 ? 1 : 0;
                packet->OriginalEnabled = g_GigabyteIteControllerOriginalValue != 0 ? 1 : 0;
                packet->SessionActive   = 1;
            } break;
            case GigabyteIteControllerOperation::SetEnabled:
            {
                if (!g_GigabyteIteControllerSessionActive || g_GigabyteIteControllerOwner != fileObject)
                {
                    return STATUS_INVALID_DEVICE_STATE;
                }

                auto value = packet->Enabled;

                status = AccessGigabyteIteControllerByte(true, value);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                g_GigabyteIteControllerCurrentValue = value;
                packet->OriginalEnabled             = g_GigabyteIteControllerOriginalValue != 0 ? 1 : 0;
                packet->SessionActive               = 1;
            } break;
            case GigabyteIteControllerOperation::Release:
            {
                if (!g_GigabyteIteControllerSessionActive)
                {
                    packet->Enabled         = 0;
                    packet->OriginalEnabled = 0;
                    packet->SessionActive   = 0;
                    break;
                }

                if (g_GigabyteIteControllerOwner != fileObject)
                {
                    return STATUS_SHARING_VIOLATION;
                }

                // Keep the original state available until the restore succeeds and ownership can be released.
                const auto originalValue = g_GigabyteIteControllerOriginalValue;

                status = RestoreGigabyteIteControllerSessionLocked(false);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                packet->Enabled         = originalValue != 0 ? 1 : 0;
                packet->OriginalEnabled = originalValue != 0 ? 1 : 0;
                packet->SessionActive   = 0;
            } break;
            default:
                return STATUS_INVALID_PARAMETER;
        }

        // Return the complete session snapshot only after the requested operation has succeeded.
        information = sizeof(GigabyteIteControllerPacket);

        return STATUS_SUCCESS;
    }

    /// <inheritdoc/>
    NTSTATUS HandleMmioRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Validate ABI and the transport-specific register allowlist before performing discovery or mapping memory.
        information = 0;

        NTSTATUS status = ValidateBuffer(
            buffer,
            inputLength,
            outputLength,
            sizeof(EmbeddedControllerMmioReadPacket),
            sizeof(EmbeddedControllerMmioReadPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<EmbeddedControllerMmioReadPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(EmbeddedControllerMmioReadPacket))
         || !IsSupportedWidth(packet->Width))
        {
            return STATUS_INVALID_PARAMETER;
        }

        if (!IsMmioRegisterReadAllowed(*packet))
        {
            return STATUS_ACCESS_DENIED;
        }

        // ITE discovery touches Super I/O configuration before the shared EC/MMIO transaction lock. Other transports
        // use a no-op first guard so every path follows the documented lock order.
        HardwareAccessSynchronization::Guard superIoGuard(
            packet->Kind == EmbeddedControllerMmioReadKind::IteH2Ram
                ? HardwareAccessSynchronization::Resource::SuperIo
                : HardwareAccessSynchronization::Resource::None);

        if (!superIoGuard.IsAcquired())
        {
            return superIoGuard.Status();
        }

        HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!embeddedControllerGuard.IsAcquired())
        {
            return embeddedControllerGuard.Status();
        }

        uint64 baseAddress = 0;
        uint32 length      = 0;

        // Resolve a trusted runtime base independently for each firmware transport; the final scalar read is shared.
        switch (packet->Kind)
        {
            case EmbeddedControllerMmioReadKind::IntelPciBar:
            {
                status = ResolveIntelMmioBase(*packet, IntelEcMailboxBarConfigOffset, baseAddress, length);

                if (NT_SUCCESS(status) && !FitsRegion(packet->RegisterOffset, packet->Width, length))
                {
                    status = STATUS_INVALID_PARAMETER;
                }
            } break;
            case EmbeddedControllerMmioReadKind::IntelFirmwareBar:
            {
                status = ResolveIntelMmioBase(*packet, IntelFirmwareBarConfigOffset, baseAddress, length);

                if (NT_SUCCESS(status) && !FitsRegion(packet->RegisterOffset, packet->Width, length))
                {
                    status = STATUS_INVALID_PARAMETER;
                }
            } break;
            case EmbeddedControllerMmioReadKind::AmdPciConfigRange:
            {
                status = ResolveAmdMmioBase(*packet, baseAddress, length);

                if (NT_SUCCESS(status) && !FitsRegion(packet->RegisterOffset, packet->Width, length))
                {
                    status = STATUS_INVALID_PARAMETER;
                }
            } break;
            case EmbeddedControllerMmioReadKind::IteH2Ram:
            {
                if (packet->Segment  != 0
                 || packet->Bus      != 0
                 || packet->Device   != 0
                 || packet->Function != 0)
                {
                    status = STATUS_NOT_SUPPORTED;
                    break;
                }

                status = ResolveIteH2RamMmioBase(baseAddress, length);

                if (NT_SUCCESS(status) && !FitsRegion(packet->RegisterOffset, packet->Width, length))
                {
                    status = STATUS_INVALID_PARAMETER;
                }
            } break;
            case EmbeddedControllerMmioReadKind::IntelCs1Gir1IndexedIo:
            {
                // This branch performs indexed I/O directly and therefore returns before the MMIO mapping path.
                uint64 value = 0;

                status = ReadIntelCs1Gir1IndexedByte(*packet, value, baseAddress, length);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                packet->Value               = value;
                packet->ResolvedBaseAddress = baseAddress;
                packet->ResolvedLength      = length;
                information                 = sizeof(EmbeddedControllerMmioReadPacket);

                return STATUS_SUCCESS;
            }
            default:
                return STATUS_INVALID_PARAMETER;
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Validate the discovered region and base-relative addition once more before passing a physical address onward.
        if (length == 0
         || AddOverflows(baseAddress, length)
         || AddOverflows(baseAddress, packet->RegisterOffset))
        {
            return STATUS_ACCESS_DENIED;
        }

        uint64 value = 0;

        // Only the checked base plus allowlisted offset reaches the generic physical-memory accessor.
        status = ReadPhysicalValue(baseAddress + packet->RegisterOffset, packet->Width, value);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        packet->Value               = value;
        packet->ResolvedBaseAddress = baseAddress;
        packet->ResolvedLength      = length;
        information                 = sizeof(EmbeddedControllerMmioReadPacket);

        return STATUS_SUCCESS;
    }
}
