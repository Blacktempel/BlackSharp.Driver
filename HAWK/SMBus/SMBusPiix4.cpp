// SPDX-License-Identifier: MPL-2.0

#include <SMBusPiix4.h>
#include <Device.h>
#include <Core.h>
#include <PciVendorIdentifiers.h>

using namespace PciConfiguration;

/// <summary>
/// Identifies the PIIX4 host-control transaction encoding.
/// </summary>
enum class Piix4HostProtocol : int32
{
    /// <summary>
    /// Host-control encoding for an SMBus quick transaction.
    /// </summary>
    Quick      = 0x00,

    /// <summary>
    /// Host-control encoding for an SMBus send/receive-byte transaction.
    /// </summary>
    Byte       = 0x04,

    /// <summary>
    /// Host-control encoding for an SMBus byte-data transaction.
    /// </summary>
    ByteData   = 0x08,

    /// <summary>
    /// Host-control encoding for an SMBus word-data transaction.
    /// </summary>
    WordData   = 0x0C,

    /// <summary>
    /// Host-control encoding for an SMBus block-data transaction.
    /// </summary>
    BlockData  = 0x14
};

/// <summary>
/// Host-control bit that aborts the active PIIX4 transaction.
/// </summary>
constexpr auto SMBHSTCNT_KILL  = (1 << 1);

/// <summary>
/// Host-control bit that starts the programmed PIIX4 transaction.
/// </summary>
constexpr auto SMBHSTCNT_START = (1 << 6);

/// <summary>
/// Host-status bit indicating that the final block byte is ready.
/// </summary>
constexpr auto SMBHSTSTS_LAST_BYTE = (1 << 7);

/// <summary>
/// Host-status bit reporting a controller failure.
/// </summary>
constexpr auto SMBHSTSTS_FAILED    = (1 << 4);

/// <summary>
/// Host-status bit reporting a bus collision or protocol error.
/// </summary>
constexpr auto SMBHSTSTS_BUS_ERR   = (1 << 3);

/// <summary>
/// Host-status bit reporting a target-device error or missing acknowledgement.
/// </summary>
constexpr auto SMBHSTSTS_DEV_ERR   = (1 << 2);

/// <summary>
/// Host-status bit reporting normal transaction completion.
/// </summary>
constexpr auto SMBHSTSTS_INTR      = (1 << 1);

/// <summary>
/// Host-status bit indicating that the controller is executing a transaction.
/// </summary>
constexpr auto SMBHSTSTS_HOST_BUSY = (1 << 0);

/// <summary>
/// Combines all write-one-to-clear completion and error bits handled by the transfer loop.
/// </summary>
constexpr auto PIIX4_STATUS_FLAGS        = SMBHSTSTS_LAST_BYTE | SMBHSTSTS_FAILED | SMBHSTSTS_BUS_ERR | SMBHSTSTS_DEV_ERR | SMBHSTSTS_INTR;

/// <summary>
/// Delay, in microseconds, between normal PIIX4 completion polls.
/// </summary>
constexpr auto PIIX4_TRANSACTION_WAIT_US = 250;

/// <summary>
/// Maximum number of normal PIIX4 completion polls.
/// </summary>
constexpr auto PIIX4_MAX_TIMEOUT         = 500;

/// <summary>
/// Delay, in microseconds, between controller-recovery polls.
/// </summary>
constexpr auto PIIX4_RECOVERY_WAIT_US    = 250;

/// <summary>
/// Maximum polls while waiting for an aborted PIIX4 transaction to become idle.
/// </summary>
constexpr auto PIIX4_RECOVERY_RETRIES    = 320;

/// <summary>
/// PCI configuration offset of the revision identifier.
/// </summary>
constexpr auto PCI_REVISION_ID = 0x08;

/// <summary>
/// Identifies the ATI SB600 SMBus controller.
/// </summary>
constexpr auto PCI_DEVICE_ATI_SB600   = 0x4385;

/// <summary>
/// Identifies the AMD Hudson-2 SMBus controller.
/// </summary>
constexpr auto PCI_DEVICE_AMD_HUDSON2 = 0x780B;

/// <summary>
/// Identifies the AMD KernCZ SMBus controller.
/// </summary>
constexpr auto PCI_DEVICE_AMD_KERNCZ  = 0x790B;

/// <summary>
/// Selects an AMD FCH power-management register on legacy southbridges.
/// </summary>
constexpr auto AMD_PM_INDEX_PORT          = 0xCD6;

/// <summary>
/// Transfers the AMD FCH power-management register selected through the index port.
/// </summary>
constexpr auto AMD_PM_DATA_PORT           = 0xCD7;

/// <summary>
/// Physical base of the AMD FCH power-management MMIO register window.
/// </summary>
constexpr auto AMD_FCH_PM_MMIO_BASE       = 0xFED80300ull;

/// <summary>
/// Byte length of the AMD FCH power-management MMIO register window.
/// </summary>
constexpr auto AMD_FCH_PM_MMIO_SIZE       = 8u;

/// <summary>
/// KernCZ power-management register controlling SMBus port ownership.
/// </summary>
constexpr auto AMD_FCH_PORT_SELECT_KERNCZ = 0x02;

/// <summary>
/// Alternate power-management register controlling SMBus port ownership.
/// </summary>
constexpr auto AMD_FCH_PORT_SELECT_ALT    = 0x2E;

/// <summary>
/// Legacy power-management register controlling SMBus port ownership.
/// </summary>
constexpr auto AMD_FCH_PORT_SELECT_LEGACY = 0x2C;

/// <summary>
/// Power-management register that selects the active SMBus port-control layout.
/// </summary>
constexpr auto AMD_FCH_PORT_SELECT_SOURCE = 0x2F;

/// <summary>
/// KernCZ bit field used to request the host SMBus port.
/// </summary>
constexpr auto AMD_FCH_PORT_MASK_KERNCZ   = 0x18;

/// <summary>
/// Legacy bit field used to request the host SMBus port.
/// </summary>
constexpr auto AMD_FCH_PORT_MASK_LEGACY   = 0x06;

/// <summary>
/// Value written to request ownership of the AMD FCH SMBus semaphore.
/// </summary>
constexpr auto AMD_FCH_SEMAPHORE_REQUEST  = 0x10;

/// <summary>
/// Value written to release ownership of the AMD FCH SMBus semaphore.
/// </summary>
constexpr auto AMD_FCH_SEMAPHORE_RELEASE  = 0x20;

/// <summary>
/// Delay, in microseconds, between AMD FCH semaphore polls.
/// </summary>
constexpr auto AMD_FCH_SEMAPHORE_WAIT_US  = 1000;

/// <summary>
/// Maximum polls while acquiring the AMD FCH SMBus semaphore.
/// </summary>
constexpr auto AMD_FCH_SEMAPHORE_RETRIES  = 500;

/// <summary>
/// PM register byte that enables SMBus and ASF I/O decoding.
/// </summary>
constexpr auto AMD_FCH_DECODE_REGISTER       = 0x00;

/// <summary>
/// PM register byte that determines the SMBus and ASF I/O bases.
/// </summary>
constexpr auto AMD_FCH_BASE_REGISTER         = 0x01;

/// <summary>
/// PM register byte that selects host mode for the ASF window.
/// </summary>
constexpr auto AMD_FCH_ASF_MODE_REGISTER     = 0x02;

/// <summary>
/// Bit enabling SMBus and ASF I/O decoding.
/// </summary>
constexpr auto AMD_FCH_SMBUS_DECODE_ENABLED  = 0x10;

/// <summary>
/// Bit enabling host transactions in the ASF window.
/// </summary>
constexpr auto AMD_FCH_ASF_HOST_ENABLED      = 0x01;

/// <summary>
/// Offset of the ASF listen address byte.
/// </summary>
constexpr auto AMD_FCH_ASF_LISTEN_REGISTER   = 0x09;

/// <summary>
/// Bit enabling ASF target transactions at the configured address.
/// </summary>
constexpr auto AMD_FCH_ASF_LISTEN_ENABLED    = 0x01;

/// <summary>
/// Offset of the ASF host and firmware semaphore byte.
/// </summary>
constexpr auto AMD_FCH_ASF_SEMAPHORE        = 0x14;

/// <summary>
/// Write-one request bit that reads back as set after the host acquires the ASF semaphore.
/// </summary>
constexpr auto AMD_FCH_ASF_REQUEST_HOST     = 0x01;

/// <summary>
/// Write-one bit that releases the ASF host semaphore.
/// </summary>
constexpr auto AMD_FCH_ASF_RELEASE_HOST     = 0x02;

/// <summary>
/// Selects an AMD integrated-management-controller mailbox register.
/// </summary>
constexpr auto AMD_IMC_INDEX_PORT           = 0x3E;

/// <summary>
/// Transfers the AMD IMC mailbox register selected through the index port.
/// </summary>
constexpr auto AMD_IMC_DATA_PORT            = 0x3F;

/// <summary>
/// AMD IMC mailbox register that receives the suspend or resume command.
/// </summary>
constexpr auto AMD_IMC_COMMAND_REGISTER     = 0x80;

/// <summary>
/// AMD IMC mailbox register that reports command completion.
/// </summary>
constexpr auto AMD_IMC_RESPONSE_REGISTER    = 0x82;

/// <summary>
/// AMD IMC mailbox register used to submit a command request.
/// </summary>
constexpr auto AMD_IMC_REQUEST_REGISTER     = 0x83;

/// <summary>
/// Request value that asks the AMD IMC to process its mailbox command registers.
/// </summary>
constexpr auto AMD_IMC_MAILBOX_COMMAND      = 0x96;

/// <summary>
/// Mailbox command that suspends firmware IMC access before a host SMBus transaction.
/// </summary>
constexpr auto AMD_IMC_SUSPEND_REQUEST      = 0xB4;

/// <summary>
/// Mailbox command that resumes firmware IMC access after a host SMBus transaction.
/// </summary>
constexpr auto AMD_IMC_RESUME_REQUEST       = 0xB5;

/// <summary>
/// Mailbox response indicating successful IMC command completion.
/// </summary>
constexpr auto AMD_IMC_SUCCESS_RESPONSE     = 0xFA;

/// <summary>
/// Delay, in microseconds, between AMD IMC response polls.
/// </summary>
constexpr auto AMD_IMC_RESPONSE_WAIT_US     = 1000;

/// <summary>
/// Maximum polls while waiting for an AMD IMC mailbox response.
/// </summary>
constexpr auto AMD_IMC_RESPONSE_RETRIES     = 500;

/// <summary>
/// PCI device number of the AMD function that controls IMC notifications.
/// </summary>
constexpr auto AMD_IMC_PCI_DEVICE           = 0x14;

/// <summary>
/// PCI function number of the AMD function that controls IMC notifications.
/// </summary>
constexpr auto AMD_IMC_PCI_FUNCTION         = 0x03;

/// <summary>
/// PCI configuration offset of the AMD IMC notification-enable bit.
/// </summary>
constexpr auto AMD_IMC_PCI_CONTROL_REGISTER = 0x40;

/// <summary>
/// PCI control bit indicating that firmware IMC notifications are enabled.
/// </summary>
constexpr auto AMD_IMC_ENABLED              = 0x80;

/// <inheritdoc/>
SMBusPiix4::SMBusPiix4(uint32 pciAddress, uint16 smbusBaseAddress, bool auxiliary)
    : _PCIAddress(pciAddress)
    , _IsAmdFchAuxiliary(auxiliary)
    , _UseAmdFchProtocol(false)
    , _UseAmdFchPmMmio(false)
    , _UseAmdImcNotification(false)
    , _AmdFchPmMmioMapping(nullptr)
    , _AmdFchPortSelectRegister(0)
    , _AmdFchPortSelectMask(0)
    , _AmdFchInitializationStatus(STATUS_SUCCESS)
{
    // Feature discovery is performed once because later transfers must know which FCH arbitration protocol to use.
    SMBusBaseAddress            = smbusBaseAddress;
    _AmdFchInitializationStatus = InitializeAmdFchProtocol();
}

/// <inheritdoc/>
SMBusPiix4::~SMBusPiix4()
{
    // Only newer FCH variants create this persistent PM-register mapping.
    if (_AmdFchPmMmioMapping != nullptr)
    {
        // Release the fixed PM-register page retained for newer FCH revisions.
        MmUnmapIoSpace(_AmdFchPmMmioMapping, AMD_FCH_PM_MMIO_SIZE);
        _AmdFchPmMmioMapping = nullptr;
    }
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values)
{
    return ReadBlockDataByWord(addr, command, length, values);
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::InitializeAmdFchProtocol()
{
    // PCI identity and revision select between several incompatible generations of the nominally PIIX4 controller.
    uint16 vendorID = 0;
    uint16 deviceID = 0;
    uint8  revision = 0;

    // Read vendor, device, and revision before selecting any AMD-specific arbitration protocol.
    auto status = Device::ReadPciConfigUInt16(_PCIAddress, VendorIDOffset, vendorID);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = Device::ReadPciConfigUInt16(_PCIAddress, DeviceIDOffset, deviceID);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = Device::ReadPciConfigUInt8(_PCIAddress, PCI_REVISION_ID, revision);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto isAtiSb800    = vendorID == PciVendorIdentifiers::AtiVendorID   && deviceID == PCI_DEVICE_ATI_SB600 && revision >= 0x40;
    const auto isAmdHudson   = vendorID == PciVendorIdentifiers::AmdVendorID   && deviceID == PCI_DEVICE_AMD_HUDSON2;
    const auto isAmdKerncz   = vendorID == PciVendorIdentifiers::AmdVendorID   && deviceID == PCI_DEVICE_AMD_KERNCZ;
    const auto isHygonKerncz = vendorID == PciVendorIdentifiers::HygonVendorID && deviceID == PCI_DEVICE_AMD_KERNCZ;

    if (_IsAmdFchAuxiliary && (!isAmdKerncz || revision < 0x51 || SMBusBaseAddress != PIIX4_SMBA_1))
    {
        return STATUS_NOT_SUPPORTED;
    }

    if (!isAtiSb800 && !isAmdHudson && !isAmdKerncz && !isHygonKerncz)
    {
        // Non-AMD-compatible controllers use the original PIIX4 register path without port arbitration.
        return STATUS_SUCCESS;
    }

    _UseAmdFchProtocol = true;
    _UseAmdFchPmMmio   = isAmdKerncz && revision >= 0x51;

    if (!_IsAmdFchAuxiliary && (isAmdKerncz || isHygonKerncz))
    {
        // An enabled integrated management controller must be paused around block transfers that share this host.
        const auto imcPCIAddress = PciBusDevFunc(PciGetBus(_PCIAddress), AMD_IMC_PCI_DEVICE, AMD_IMC_PCI_FUNCTION);
        uint8      imcControl    = 0;

        // Detect whether the integrated management controller must be suspended around shared SMBus transfers.
        if (NT_SUCCESS(Device::ReadPciConfigUInt8(imcPCIAddress, AMD_IMC_PCI_CONTROL_REGISTER, imcControl)))
        {
            _UseAmdImcNotification = (imcControl & AMD_IMC_ENABLED) != 0;
        }
    }

    if (_UseAmdFchPmMmio)
    {
        PHYSICAL_ADDRESS physicalAddress = { 0 };
        physicalAddress.QuadPart         = static_cast<LONGLONG>(AMD_FCH_PM_MMIO_BASE);

        // Later revisions expose PM registers through fixed uncached MMIO instead of the legacy 0xCD6/0xCD7 pair.
        _AmdFchPmMmioMapping             = MmMapIoSpace(physicalAddress, AMD_FCH_PM_MMIO_SIZE, MmNonCached);

        if (_AmdFchPmMmioMapping == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }
    }

    if (_IsAmdFchAuxiliary)
    {
        return ValidateAmdFchAuxiliaryHost();
    }

    if (isAmdKerncz || isHygonKerncz || (isAmdHudson && revision >= 0x1F))
    {
        // These revisions use the high selector bits and the newer PM register location.
        _AmdFchPortSelectRegister = AMD_FCH_PORT_SELECT_KERNCZ;
        _AmdFchPortSelectMask     = AMD_FCH_PORT_MASK_KERNCZ;

        return STATUS_SUCCESS;
    }

    if (isAmdHudson)
    {
        // Early Hudson uses the alternate selector register but retains the legacy one-bit mask.
        _AmdFchPortSelectRegister = AMD_FCH_PORT_SELECT_ALT;
        _AmdFchPortSelectMask     = AMD_FCH_PORT_MASK_LEGACY;

        return STATUS_SUCCESS;
    }

    // SB800 chooses its selector register through a separate PM bit, so discover the active layout dynamically.
    uint8 selector = 0;

    status = ReadAmdFchPmRegister(AMD_FCH_PORT_SELECT_SOURCE, selector);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    _AmdFchPortSelectRegister = (selector & 0x01) != 0
                              ? AMD_FCH_PORT_SELECT_ALT
                              : AMD_FCH_PORT_SELECT_LEGACY;
    _AmdFchPortSelectMask = AMD_FCH_PORT_MASK_LEGACY;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::ValidateAmdFchAuxiliaryHost() const
{
    uint8 decode = 0;
    uint8 base   = 0;
    uint8 mode   = 0;

    // PMx00 DecodeEn contains the shared SMBus/ASF decode, base and ASF host mode.
    auto status = ReadAmdFchPmRegister(AMD_FCH_DECODE_REGISTER, decode);

    if (NT_SUCCESS(status))
    {
        status = ReadAmdFchPmRegister(AMD_FCH_BASE_REGISTER, base);
    }

    if (NT_SUCCESS(status))
    {
        status = ReadAmdFchPmRegister(AMD_FCH_ASF_MODE_REGISTER, mode);
    }

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((decode & AMD_FCH_SMBUS_DECODE_ENABLED) == 0
        || (static_cast<uint16>(base) << 8) != PIIX4_SMBA_0
        || (mode & AMD_FCH_ASF_HOST_ENABLED) == 0)
    {
        return STATUS_NOT_SUPPORTED;
    }

    uint8 listen = 0;
    status       = Device::ReadIoPortUInt8(static_cast<uint16>(SMBusBaseAddress + AMD_FCH_ASF_LISTEN_REGISTER), listen);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // An enabled ASF listen address reserves the window for target traffic. An unmapped port also reads as 0xFF.
    return (listen & AMD_FCH_ASF_LISTEN_ENABLED) == 0 ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::AccessAmdFchAuxiliary(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data)
{
    auto status = ValidateAmdFchAuxiliaryHost();

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // ASF uses its own semaphore register. The primary host's slave-control offset is ASF's PEC register.
    const auto semaphorePort = static_cast<uint16>(SMBusBaseAddress + AMD_FCH_ASF_SEMAPHORE);
    uint8      semaphore     = 0;

    status = Device::ReadIoPortUInt8(semaphorePort, semaphore);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((semaphore & AMD_FCH_ASF_REQUEST_HOST) != 0)
    {
        return STATUS_DEVICE_BUSY;
    }

    // Retry the host request until the firmware releases the auxiliary semaphore.
    for (uint32 retry = 0; retry < AMD_FCH_SEMAPHORE_RETRIES; ++retry)
    {
        status = Device::WriteIoPortUInt8(semaphorePort, AMD_FCH_ASF_REQUEST_HOST);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = Device::ReadIoPortUInt8(semaphorePort, semaphore);

        if (!NT_SUCCESS(status))
        {
            Device::WriteIoPortUInt8(semaphorePort, AMD_FCH_ASF_RELEASE_HOST);

            return status;
        }

        if ((semaphore & AMD_FCH_ASF_REQUEST_HOST) != 0)
        {
            status = ValidateAmdFchAuxiliaryHost();

            if (NT_SUCCESS(status))
            {
                status = piix4AccessCore(addr, read_write, command, size, data);
            }

            const auto releaseStatus = Device::WriteIoPortUInt8(semaphorePort, AMD_FCH_ASF_RELEASE_HOST);

            return NT_SUCCESS(status) ? releaseStatus : status;
        }

        sleepUs(AMD_FCH_SEMAPHORE_WAIT_US);
    }

    return STATUS_DEVICE_BUSY;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::ReadAmdFchPmRegister(uint8 pmRegister, uint8& value) const
{
    if (_UseAmdFchPmMmio)
    {
        // MMIO offsets are bytes within the single page mapped during construction.
        if (_AmdFchPmMmioMapping == nullptr || pmRegister >= AMD_FCH_PM_MMIO_SIZE)
        {
            return STATUS_INVALID_DEVICE_STATE;
        }

        // Issue one ordered byte read from the retained FCH PM-register mapping.
        value = READ_REGISTER_UCHAR(reinterpret_cast<volatile UCHAR*>(_AmdFchPmMmioMapping) + pmRegister);

        return STATUS_SUCCESS;
    }

    // Legacy PM access is an index/data pair and therefore relies on the outer SMBus synchronization guard.
    // Select the requested PM register on the legacy index port.
    auto status = Device::WriteIoPortUInt8(AMD_PM_INDEX_PORT, pmRegister);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Read the selected PM byte from the adjacent data port.
    return Device::ReadIoPortUInt8(AMD_PM_DATA_PORT, value);
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::WriteAmdFchPmRegister(uint8 pmRegister, uint8 value) const
{
    // Use the mapped PM window when firmware exposed it; otherwise preserve the legacy index/data transaction.
    if (_UseAmdFchPmMmio)
    {
        if (_AmdFchPmMmioMapping == nullptr || pmRegister >= AMD_FCH_PM_MMIO_SIZE)
        {
            return STATUS_INVALID_DEVICE_STATE;
        }

        // Issue one ordered byte write to the retained FCH PM-register mapping.
        WRITE_REGISTER_UCHAR(reinterpret_cast<volatile UCHAR*>(_AmdFchPmMmioMapping) + pmRegister, value);

        return STATUS_SUCCESS;
    }

    // Select the requested PM register on the legacy index port.
    auto status = Device::WriteIoPortUInt8(AMD_PM_INDEX_PORT, pmRegister);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Write the selected PM byte through the adjacent data port.
    return Device::WriteIoPortUInt8(AMD_PM_DATA_PORT, value);
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::AcquireAmdFchSemaphore(uint8& semaphoreValue) const
{
    // Preserve the original slave-control byte so release changes only the hardware-owned semaphore flags.
    auto status = Device::ReadIoPortUInt8(SMBSLVCNT(), semaphoreValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Firmware may briefly own the host. Reassert the request until hardware reflects ownership or the bound expires.
    for (uint32 retry = 0; retry < AMD_FCH_SEMAPHORE_RETRIES; ++retry)
    {
        status = Device::WriteIoPortUInt8(SMBSLVCNT(), static_cast<uint8>(semaphoreValue | AMD_FCH_SEMAPHORE_REQUEST));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = Device::ReadIoPortUInt8(SMBSLVCNT(), semaphoreValue);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((semaphoreValue & AMD_FCH_SEMAPHORE_REQUEST) != 0)
        {
            return STATUS_SUCCESS;
        }

        sleepUs(AMD_FCH_SEMAPHORE_WAIT_US);
    }

    return STATUS_DEVICE_BUSY;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::ReleaseAmdFchSemaphore(uint8 semaphoreValue) const
{
    // Preserve the captured slave-control bits while asserting the hardware-defined release flag.
    return Device::WriteIoPortUInt8(SMBSLVCNT(), static_cast<uint8>(semaphoreValue | AMD_FCH_SEMAPHORE_RELEASE));
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::ReadAmdImcRegister(uint8 index, uint8& value) const
{
    // Select one IMC coordination register through the fixed index port.
    auto status = Device::WriteIoPortUInt8(AMD_IMC_INDEX_PORT, index);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Read the selected coordination byte from the data port.
    return Device::ReadIoPortUInt8(AMD_IMC_DATA_PORT, value);
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::WriteAmdImcRegister(uint8 index, uint8 value) const
{
    // Select one IMC coordination register through the fixed index port.
    auto status = Device::WriteIoPortUInt8(AMD_IMC_INDEX_PORT, index);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Write the selected coordination byte through the data port.
    return Device::WriteIoPortUInt8(AMD_IMC_DATA_PORT, value);
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::SetAmdImcState(uint8 request) const
{
    // Clear a stale response before publishing request and command; otherwise an old success could satisfy this call.
    auto status = WriteAmdImcRegister(AMD_IMC_RESPONSE_REGISTER, 0x00);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = WriteAmdImcRegister(AMD_IMC_REQUEST_REGISTER, request);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = WriteAmdImcRegister(AMD_IMC_COMMAND_REGISTER, AMD_IMC_MAILBOX_COMMAND);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // The IMC processes this mailbox asynchronously and acknowledges with a fixed success token.
    for (uint32 retry = 0; retry < AMD_IMC_RESPONSE_RETRIES; ++retry)
    {
        uint8 response = 0;

        status = ReadAmdImcRegister(AMD_IMC_RESPONSE_REGISTER, response);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (response == AMD_IMC_SUCCESS_RESPONSE)
        {
            return STATUS_SUCCESS;
        }

        sleepUs(AMD_IMC_RESPONSE_WAIT_US);
    }

    return STATUS_IO_TIMEOUT;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::SelectAmdFchPort(uint8& previousPort) const
{
    // Select the active PM register before reading its current value.
    uint8 currentValue = 0;
    auto  status       = ReadAmdFchPmRegister(_AmdFchPortSelectRegister, currentValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    previousPort             = static_cast<uint8>(currentValue & _AmdFchPortSelectMask);
    const auto selectedValue = static_cast<uint8>(currentValue & ~_AmdFchPortSelectMask);

    return selectedValue == currentValue
         ? STATUS_SUCCESS
         : WriteAmdFchPmRegister(_AmdFchPortSelectRegister, selectedValue);
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::RestoreAmdFchPort(uint8 previousPort) const
{
    // Re-read before restoring so concurrent firmware changes outside the selector mask are not overwritten.
    uint8 currentValue = 0;
    auto  status       = ReadAmdFchPmRegister(_AmdFchPortSelectRegister, currentValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto restoredValue = static_cast<uint8>((currentValue & ~_AmdFchPortSelectMask) | (previousPort & _AmdFchPortSelectMask));

    return restoredValue == currentValue
         ? STATUS_SUCCESS
         : WriteAmdFchPmRegister(_AmdFchPortSelectRegister, restoredValue);
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data)
{
    // Validate before narrowing the public 16-bit address and command to the hardware's eight-bit fields.
    const auto validationStatus = ValidateTransferParameters(addr, read_write, command);

    if (!NT_SUCCESS(validationStatus))
    {
        return validationStatus;
    }

    auto status = piix4Access(static_cast<uint8>(addr), read_write, static_cast<uint8>(command), size, data);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_ERROR("Piix4 access failed. Address: 0x%02X, Command: 0x%02X, Size: %d, Status: 0x%08X\n", addr, command, static_cast<int32>(size), status);
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::piix4Access(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data)
{
    if (!_UseAmdFchProtocol)
    {
        return piix4AccessCore(addr, read_write, command, size, data);
    }

    if (!NT_SUCCESS(_AmdFchInitializationStatus))
    {
        return _AmdFchInitializationStatus;
    }

    if (_IsAmdFchAuxiliary)
    {
        return AccessAmdFchAuxiliary(addr, read_write, command, size, data);
    }

    // FCH transfers require ownership of the firmware semaphore before changing the shared port selector.
    uint8 semaphoreValue = 0;
    auto  status         = AcquireAmdFchSemaphore(semaphoreValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto isBlockTransfer = size == SMBusProtocol::BlockData;
    bool       imcSuspended    = false;

    if (isBlockTransfer && _UseAmdImcNotification)
    {
        // Suspend only for block traffic; short transactions complete without colliding with IMC ownership windows.
        const auto imcStatus = SetAmdImcState(AMD_IMC_SUSPEND_REQUEST);

        if (NT_SUCCESS(imcStatus))
        {
            imcSuspended = true;
        }
        else
        {
            // Do not retry IMC notification for later transfers if the firmware does not support the mailbox command.
            DRIVER_LOG_ERROR("Failed to suspend the AMD IMC before a PIIX4 block transfer. Status: 0x%08X\n", imcStatus);

            _UseAmdImcNotification = false;
        }
    }

    uint8 previousPort = 0;

    // Port selection, transfer, and restoration form one critical section under the FCH semaphore.
    status = SelectAmdFchPort(previousPort);

    if (NT_SUCCESS(status))
    {
        status = piix4AccessCore(addr, read_write, command, size, data);

        const auto restoreStatus = RestoreAmdFchPort(previousPort);

        if (NT_SUCCESS(status) && !NT_SUCCESS(restoreStatus))
        {
            status = restoreStatus;
        }
    }

    // Do not hide a transfer failure with cleanup status; surface cleanup only after a successful transaction.
    const auto releaseStatus = ReleaseAmdFchSemaphore(semaphoreValue);

    if (NT_SUCCESS(status) && !NT_SUCCESS(releaseStatus))
    {
        status = releaseStatus;
    }

    if (imcSuspended)
    {
        // IMC resume is best-effort here: the host transfer result remains the primary caller-visible status.
        const auto imcStatus = SetAmdImcState(AMD_IMC_RESUME_REQUEST);

        if (!NT_SUCCESS(imcStatus))
        {
            DRIVER_LOG_ERROR("Failed to resume the AMD IMC after a PIIX4 block transfer. Status: 0x%08X\n", imcStatus);
        }
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::piix4AccessCore(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data)
{
    // PIIX4 status is write-one-to-clear. A bit that survives clearing indicates a busy or unhealthy controller.
    uint8 temp = 0;

    Device::ReadIoPortUInt8(SMBHSTSTS(), temp);

    if (temp != 0x00)
    {
        Device::WriteIoPortUInt8(SMBHSTSTS(), temp);

        Device::ReadIoPortUInt8(SMBHSTSTS(), temp);

        if (temp != 0x00)
        {
            return STATUS_DEVICE_BUSY;
        }
    }

    // Keep the SMBus request protocol separate from the host-control encoding written to hardware.
    Piix4HostProtocol hostProtocol = Piix4HostProtocol::Quick;

    // Encode address, command, and optional write payload before placing the protocol selector in host control.
    switch (size)
    {
        case SMBusProtocol::Quick:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));
            hostProtocol = Piix4HostProtocol::Quick;
        } break;
        case SMBusProtocol::Byte:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));

            if (read_write == I2C_SMBUS_WRITE)
            {
                // PIIX4 block data is a FIFO: write the announced length followed by all payload bytes before START.
                Device::WriteIoPortUInt8(SMBHSTCMD(), command);
            }

            hostProtocol = Piix4HostProtocol::Byte;
        } break;
        case SMBusProtocol::ByteData:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));
            Device::WriteIoPortUInt8(SMBHSTCMD(), command);

            if (read_write == I2C_SMBUS_WRITE)
            {
                Device::WriteIoPortUInt8(SMBHSTDAT0(), data->Byte);
            }

            hostProtocol = Piix4HostProtocol::ByteData;
        } break;
        case SMBusProtocol::WordData:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));
            Device::WriteIoPortUInt8(SMBHSTCMD(), command);

            if (read_write == I2C_SMBUS_WRITE)
            {
                Device::WriteIoPortUInt8(SMBHSTDAT0(), static_cast<uint8>(data->Word & 0xFF));
                Device::WriteIoPortUInt8(SMBHSTDAT1(), static_cast<uint8>((data->Word & 0xFF00) >> 8));
            }

            hostProtocol = Piix4HostProtocol::WordData;
        } break;
        case SMBusProtocol::BlockData:
        {
            Device::WriteIoPortUInt8(SMBHSTADD(), static_cast<uint8>((addr << 1) | read_write));
            Device::WriteIoPortUInt8(SMBHSTCMD(), command);

            if (read_write == I2C_SMBUS_WRITE)
            {
                auto length = data->Block[0];

                if (length == 0 || length > I2C_SMBUS_BLOCK_MAX)
                {
                    return STATUS_INVALID_PARAMETER;
                }

                Device::WriteIoPortUInt8(SMBHSTDAT0(), length);

                Device::ReadIoPortUInt8(SMBHSTCNT(), temp);

                for (int32 i = 1; i <= length; ++i)
                {
                    Device::WriteIoPortUInt8(SMBBLKDAT(), data->Block[i]);
                }
            }

            hostProtocol = Piix4HostProtocol::BlockData;
        } break;
        default:
            return STATUS_NOT_SUPPORTED;
    }

    Device::WriteIoPortUInt8(SMBHSTCNT(), static_cast<uint8>(static_cast<int32>(hostProtocol) & 0x1C));

    // START and completion polling are isolated so timeout recovery is identical for every protocol shape.
    auto status = piix4Transaction();

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (read_write == I2C_SMBUS_WRITE || hostProtocol == Piix4HostProtocol::Quick)
    {
        return STATUS_SUCCESS;
    }

    // Successful reads leave their result in protocol-specific data registers or the block FIFO.
    switch (hostProtocol)
    {
        case Piix4HostProtocol::Quick:
            return STATUS_SUCCESS; // Fix CodeQL warning.
        case Piix4HostProtocol::Byte:
        case Piix4HostProtocol::ByteData:
        {
            status = Device::ReadIoPortUInt8(SMBHSTDAT0(), data->Byte);
        } break;
        case Piix4HostProtocol::WordData:
        {
            uint8 tempLow  = 0;
            uint8 tempHigh = 0;

            status = Device::ReadIoPortUInt8(SMBHSTDAT0(), tempLow);
            status = Device::ReadIoPortUInt8(SMBHSTDAT1(), tempHigh);

            data->Word = static_cast<uint16>(tempLow + (tempHigh << 8));
        } break;
        case Piix4HostProtocol::BlockData:
        {
            // The target supplies the actual SMBus block length; reject values that exceed the caller-side buffer
            // model.
            uint8 length = 0;

            status = Device::ReadIoPortUInt8(SMBHSTDAT0(), length);

            if (length == 0 || length > I2C_SMBUS_BLOCK_MAX)
            {
                return STATUS_DEVICE_PROTOCOL_ERROR;
            }

            data->Block[0] = length;

            Device::ReadIoPortUInt8(SMBHSTCNT(), temp);

            for (int32 i = 1; i <= length; ++i)
            {
                status         = Device::ReadIoPortUInt8(SMBBLKDAT(), temp);
                data->Block[i] = temp;
            }
        } break;
    }

    return status;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::piix4Transaction()
{
    // Preserve the protocol bits already programmed by piix4AccessCore and add START without rebuilding the register.
    uint8 hostControl = 0;
    auto  status      = Device::ReadIoPortUInt8(SMBHSTCNT(), hostControl);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Assert START without disturbing the protocol bits prepared by piix4AccessCore.
    status = Device::WriteIoPortUInt8(SMBHSTCNT(), static_cast<uint8>(hostControl | SMBHSTCNT_START));

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    int32 timeout    = 0;
    uint8 hostStatus = 0;

    // The PIIX4 erratum requires a minimum wait before status can be trusted, even for very short commands.
    do
    {
        sleepUs(PIIX4_TRANSACTION_WAIT_US);

        status = Device::ReadIoPortUInt8(SMBHSTSTS(), hostStatus);

        if (!NT_SUCCESS(status))
        {
            const auto recoveryStatus = piix4Kill();

            if (!NT_SUCCESS(recoveryStatus))
            {
                DRIVER_LOG_ERROR(
                    "Failed to recover PIIX4 after a host-status read error. Status: 0x%08X\n",
                    recoveryStatus
                );
            }

            return status;
        }
    }

    // HOST_BUSY clearing makes the transaction terminal. Error completions do not necessarily set INTR.
    while ((++timeout < PIIX4_MAX_TIMEOUT)
        && ((hostStatus & SMBHSTSTS_HOST_BUSY) != 0));

    // Recover every busy timeout so the command cannot outlive this call.
    if ((hostStatus & SMBHSTSTS_HOST_BUSY) != 0)
    {
        const auto recoveryStatus = piix4Kill();

        if (!NT_SUCCESS(recoveryStatus))
        {
            DRIVER_LOG_ERROR("Failed to recover timed-out PIIX4 transaction. Status: 0x%08X\n", recoveryStatus);
        }

        return STATUS_IO_TIMEOUT;
    }

    NTSTATUS transactionStatus = STATUS_SUCCESS;

    if ((hostStatus & SMBHSTSTS_DEV_ERR) != 0)
    {
        transactionStatus = STATUS_NO_SUCH_DEVICE;
    }
    else if ((hostStatus & (SMBHSTSTS_FAILED | SMBHSTSTS_BUS_ERR)) != 0)
    {
        transactionStatus = STATUS_IO_DEVICE_ERROR;
    }

    // Do not leave completion/error state for the next caller or process.
    status = Device::WriteIoPortUInt8(SMBHSTSTS(), static_cast<uint8>(hostStatus & PIIX4_STATUS_FLAGS));

    if (NT_SUCCESS(transactionStatus) && !NT_SUCCESS(status))
    {
        return status;
    }

    return transactionStatus;
}

/// <inheritdoc/>
NTSTATUS SMBusPiix4::piix4Kill()
{
    // KILL resets the SMBus master. Write it as the complete control value;
    // the protocol is programmed again before the next transaction.
    auto status = Device::WriteIoPortUInt8(SMBHSTCNT(), SMBHSTCNT_KILL);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    sleepMs(1);

    status = Device::WriteIoPortUInt8(SMBHSTCNT(), 0);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    uint8 hostStatus = SMBHSTSTS_HOST_BUSY;

    // Reset completion is asynchronous; keep the host unavailable until BUSY actually drops or recovery times out.
    for (int32 retry = 0; retry < PIIX4_RECOVERY_RETRIES; ++retry)
    {
        status = Device::ReadIoPortUInt8(SMBHSTSTS(), hostStatus);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((hostStatus & SMBHSTSTS_HOST_BUSY) == 0)
        {
            break;
        }

        sleepUs(PIIX4_RECOVERY_WAIT_US);
    }

    const auto clearStatus = Device::WriteIoPortUInt8(SMBHSTSTS(), static_cast<uint8>(hostStatus & PIIX4_STATUS_FLAGS));

    if ((hostStatus & SMBHSTSTS_HOST_BUSY) != 0)
    {
        return STATUS_IO_TIMEOUT;
    }

    return clearStatus;
}
