// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <SMBusInterface.h>

/// <summary>
/// Default base port of the first AMD FCH SMBus controller window.
/// </summary>
constexpr auto PIIX4_SMBA_0 = 0x0B00;

/// <summary>
/// Default base port of the second AMD FCH SMBus controller window.
/// </summary>
constexpr auto PIIX4_SMBA_1 = 0x0B20;

/// <summary>
/// Implements PIIX4-compatible SMBus transactions, including AMD FCH arbitration and port selection.
/// </summary>
class SMBusPiix4 : public SMBusInterface
{
public:
    /// <summary>
    /// Initializes a new <c>SMBusPiix4</c> instance.
    /// </summary>
    /// <param name="pciAddress">The packed PCI address of the validated PIIX4/FCH function.</param>
    /// <param name="smbusBaseAddress">The validated base port of the host-controller register block.</param>
    /// <param name="auxiliary">Selects the dedicated AMD FCH auxiliary host.</param>
    SMBusPiix4(uint32 pciAddress, uint16 smbusBaseAddress, bool auxiliary);

    /// <inheritdoc/>
    ~SMBusPiix4() override;

    /// <summary>
    /// Returns AMD FCH protocol initialization status captured by the constructor.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE NTSTATUS GetInitializationStatus() const
    {
        return _AmdFchInitializationStatus;
    }

    /// <inheritdoc/>
    NTSTATUS i2c_smbus_read_block_data(uint16 addr, uint16 command, uint8 length, uint8* values) override;

private:
    /// <inheritdoc/>
    NTSTATUS I2CSMBusXfer(uint16 addr, uint8 read_write, uint16 command, SMBusProtocol size, SMBusData* data) override;

    /// <summary>
    /// Detects AMD FCH generation, PM transport, IMC notification support, and the controller-select register.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS InitializeAmdFchProtocol();

    /// <summary>
    /// Checks the auxiliary window's decode, host mode and ASF listen state.
    /// </summary>
    /// <returns>STATUS_SUCCESS when the firmware has enabled the window in host mode.</returns>
    NTSTATUS ValidateAmdFchAuxiliaryHost() const;

    /// <summary>
    /// Runs one auxiliary transaction under the ASF host semaphore.
    /// </summary>
    /// <param name="addr">The seven-bit device address.</param>
    /// <param name="read_write">The SMBus transfer direction.</param>
    /// <param name="command">The SMBus command byte.</param>
    /// <param name="size">The SMBus protocol.</param>
    /// <param name="data">The transfer data.</param>
    /// <returns>The transfer status or the first failure encountered.</returns>
    NTSTATUS AccessAmdFchAuxiliary(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data);

    /// <summary>
    /// Reads one FCH power-management register through the detected MMIO or indexed-I/O transport.
    /// </summary>
    /// <param name="pmRegister">The pm register used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadAmdFchPmRegister(uint8 pmRegister, uint8& value) const;

    /// <summary>
    /// Writes one FCH power-management register through the detected MMIO or indexed-I/O transport.
    /// </summary>
    /// <param name="pmRegister">The pm register used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WriteAmdFchPmRegister(uint8 pmRegister, uint8 value) const;

    /// <summary>
    /// Requests ownership of the shared AMD FCH SMBus controller and returns its original slave-control byte.
    /// </summary>
    /// <param name="semaphoreValue">The semaphore value used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AcquireAmdFchSemaphore(uint8& semaphoreValue) const;

    /// <summary>
    /// Releases AMD FCH SMBus ownership while preserving other slave-control bits.
    /// </summary>
    /// <param name="semaphoreValue">The semaphore value used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReleaseAmdFchSemaphore(uint8 semaphoreValue) const;

    /// <summary>
    /// Reads one AMD IMC coordination register through the fixed index/data I/O pair.
    /// </summary>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadAmdImcRegister(uint8 index, uint8& value) const;

    /// <summary>
    /// Writes one AMD IMC coordination register through the fixed index/data I/O pair.
    /// </summary>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WriteAmdImcRegister(uint8 index, uint8 value) const;

    /// <summary>
    /// Clears the response, sends the AMD IMC request and command, then polls for acknowledgement.
    /// </summary>
    /// <param name="request">The request used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS SetAmdImcState(uint8 request) const;

    /// <summary>
    /// Selects the FCH SMBus port corresponding to this interface and returns the prior selection.
    /// </summary>
    /// <param name="previousPort">The previous port used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS SelectAmdFchPort(uint8& previousPort) const;

    /// <summary>
    /// Restores the exact FCH SMBus port selection captured before the transaction.
    /// </summary>
    /// <param name="previousPort">The previous port used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS RestoreAmdFchPort(uint8 previousPort) const;

    /// <summary>
    /// Acquires AMD-specific arbitration, selects the controller, and executes one PIIX4 transaction.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS piix4Access(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data);

    /// <summary>
    /// Programs protocol registers, starts the controller, and copies returned PIIX4 data.
    /// </summary>
    /// <param name="addr">The SMBus device address.</param>
    /// <param name="read_write">The transfer direction.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS piix4AccessCore(uint8 addr, uint8 read_write, uint8 command, SMBusProtocol size, SMBusData* data);

    /// <summary>
    /// Starts the programmed transaction, polls terminal status, and clears completion flags.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS piix4Transaction();

    /// <summary>
    /// Aborts a stuck transaction, waits for the controller to become idle, and clears recovery status.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS piix4Kill();

private:
    /// <summary>
    /// Returns the host-status register port.
    /// </summary>
    /// <returns>The value produced by smbhststs.</returns>
    FORCEINLINE uint16 SMBHSTSTS () const { return   0u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the host-slave-status register port.
    /// </summary>
    /// <returns>The value produced by smbhslvsts.</returns>
    FORCEINLINE uint16 SMBHSLVSTS() const { return   1u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the host-control register port.
    /// </summary>
    /// <returns>The value produced by smbhstcnt.</returns>
    FORCEINLINE uint16 SMBHSTCNT () const { return   2u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the host-command register port.
    /// </summary>
    /// <returns>The value produced by smbhstcmd.</returns>
    FORCEINLINE uint16 SMBHSTCMD () const { return   3u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the target-address register port.
    /// </summary>
    /// <returns>The value produced by smbhstadd.</returns>
    FORCEINLINE uint16 SMBHSTADD () const { return   4u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the low host-data register port.
    /// </summary>
    /// <returns>The value produced by smbhstdat0.</returns>
    FORCEINLINE uint16 SMBHSTDAT0() const { return   5u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the high host-data register port.
    /// </summary>
    /// <returns>The value produced by smbhstdat1.</returns>
    FORCEINLINE uint16 SMBHSTDAT1() const { return   6u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the block-data FIFO register port.
    /// </summary>
    /// <returns>The value produced by smbblkdat.</returns>
    FORCEINLINE uint16 SMBBLKDAT () const { return   7u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the slave-control and AMD semaphore register port.
    /// </summary>
    /// <returns>The value produced by smbslvcnt.</returns>
    FORCEINLINE uint16 SMBSLVCNT () const { return   8u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the shadow-command register port.
    /// </summary>
    /// <returns>The value produced by smbshdwcmd.</returns>
    FORCEINLINE uint16 SMBSHDWCMD() const { return   9u + SMBusBaseAddress; }

    /// <summary>
    /// Returns the slave-event register port.
    /// </summary>
    /// <returns>The value produced by smbslvevt.</returns>
    FORCEINLINE uint16 SMBSLVEVT () const { return 0xAu + SMBusBaseAddress; }

    /// <summary>
    /// Returns the slave-data register port.
    /// </summary>
    /// <returns>The value produced by smbslvdat.</returns>
    FORCEINLINE uint16 SMBSLVDAT () const { return 0xCu + SMBusBaseAddress; }

private:
    /// <summary>
    /// Packed PCI address used for AMD FCH generation and feature discovery.
    /// </summary>
    uint32   _PCIAddress;

    /// <summary>
    /// Whether this interface uses the dedicated AMD FCH auxiliary window.
    /// </summary>
    bool     _IsAmdFchAuxiliary;

    /// <summary>
    /// Whether this interface requires AMD FCH semaphore and port-selection coordination.
    /// </summary>
    bool     _UseAmdFchProtocol;

    /// <summary>
    /// Whether FCH power-management registers use the fixed MMIO window.
    /// </summary>
    bool     _UseAmdFchPmMmio;

    /// <summary>
    /// Whether transactions must notify the AMD integrated memory controller.
    /// </summary>
    bool     _UseAmdImcNotification;

    /// <summary>
    /// Retained mapping of the fixed FCH power-management register window, when applicable.
    /// </summary>
    void*    _AmdFchPmMmioMapping;

    /// <summary>
    /// FCH power-management register that controls SMBus port selection.
    /// </summary>
    uint8    _AmdFchPortSelectRegister;

    /// <summary>
    /// Bit mask selecting this interface's FCH SMBus port.
    /// </summary>
    uint8    _AmdFchPortSelectMask;

    /// <summary>
    /// Persistent constructor result preventing transfers after incomplete FCH setup.
    /// </summary>
    NTSTATUS _AmdFchInitializationStatus;
};
