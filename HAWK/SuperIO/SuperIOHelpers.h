// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <IOCTL.h>
#include <include/blacksharp_ec_command_policy.h>

/// <summary>
/// Reads one byte from an allowlisted hardware I/O port.
/// </summary>
/// <param name="port">The port used by the operation.</param>
/// <returns>The value produced by read port8.</returns>
uint8 ReadPort8(uint16 port);

/// <summary>
/// Writes one byte to an allowlisted hardware I/O port.
/// </summary>
/// <param name="port">The port used by the operation.</param>
/// <param name="value">The value read from or written to the target.</param>
void WritePort8(uint16 port, uint8 value);

/// <summary>
/// Selects and reads one Super I/O configuration register through an index/data port pair.
/// </summary>
/// <param name="indexPort">The index port used by the operation.</param>
/// <param name="index">The zero-based index of the target entry.</param>
/// <returns>The value produced by read config byte.</returns>
uint8 ReadConfigByte(uint16 indexPort, uint8 index);

/// <summary>
/// Reads the unfiltered chip ID from the secondary Super I/O port.
/// </summary>
/// <param name="configIndexPort">The Super I/O index port to check.</param>
/// <returns>The live chip ID. Zero for any port other than the secondary port.</returns>
uint16 ReadSecondaryIteChipID(uint16 configIndexPort);

/// <summary>
/// Reads the chip ID directly from the secondary Super I/O configuration registers.
/// </summary>
/// <param name="configIndexPort">The Super I/O index port to check.</param>
/// <returns>
/// The supported monitor ID if it is visible on the secondary port. Otherwise, zero.
/// </returns>
uint16 ReadConfiguredSecondaryIteChipID(uint16 configIndexPort);

/// <summary>
/// Selects and writes one Super I/O configuration register through an index/data port pair.
/// </summary>
/// <param name="indexPort">The index port used by the operation.</param>
/// <param name="index">The zero-based index of the target entry.</param>
/// <param name="value">The value read from or written to the target.</param>
void WriteConfigByte(uint16 indexPort, uint8 index, uint8 value);

/// <summary>
/// Enters ITE configuration mode using the chip-specific two-byte key.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
/// <param name="key">The key used by the operation.</param>
void EnterIteSuperIoConfig(uint16 configIndexPort, uint16 key);

/// <summary>
/// Enters ITE configuration mode using the legacy four-byte unlock sequence.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
void EnterIteSuperIoConfigLegacy(uint16 configIndexPort);

/// <summary>
/// Enters ITE configuration mode by writing the 0x87 key twice.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
void EnterIteSuperIoConfigDouble87(uint16 configIndexPort);

/// <summary>
/// Exits standard Super I/O configuration mode through the common exit register.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
void ExitStandardSuperIoConfig(uint16 configIndexPort);

/// <summary>
/// Exits ITE configuration mode using the ITE-specific exit sequence.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
void ExitIteSuperIoConfig(uint16 configIndexPort);

/// <summary>
/// Identifies floating-bus probe values.
/// </summary>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsInvalidByte(uint8 value);

/// <summary>
/// Determines whether a decoded runtime base is absent, floating, or outside the safe port range.
/// </summary>
/// <param name="base">The base used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsInvalidRuntimeBase(uint16 base);

/// <summary>
/// Reads and combines a big-endian Super I/O runtime-base register pair.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
/// <param name="highRegister">The high register used by the operation.</param>
/// <returns>The value produced by read runtime base.</returns>
uint16 ReadRuntimeBase(uint16 configIndexPort, uint8 highRegister);

/// <summary>
/// Temporarily selects a logical device, reads its runtime base, and optionally returns the prior selection.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
/// <param name="logicalDeviceNumber">The logical device number used by the operation.</param>
/// <param name="highRegister">The high register used by the operation.</param>
/// <param name="oldLogicalDeviceNumber">The old logical device number used by the operation.</param>
/// <returns>The value produced by read logical device runtime base.</returns>
uint16 ReadLogicalDeviceRuntimeBase(uint16 configIndexPort, uint8 logicalDeviceNumber, uint8 highRegister, uint8* oldLogicalDeviceNumber);

/// <summary>
/// Temporarily selects a logical device and reads one of its configuration registers.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
/// <param name="logicalDeviceNumber">The logical device number used by the operation.</param>
/// <param name="registerIndex">The register index used by the operation.</param>
/// <returns>The value produced by read logical device config byte.</returns>
uint8 ReadLogicalDeviceConfigByte(uint16 configIndexPort, uint8 logicalDeviceNumber, uint8 registerIndex);

/// <summary>
/// Initializes a stable mainboard-chip record with transport identity and safe defaults.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="vendor">The vendor used by the operation.</param>
/// <param name="accessKind">The access kind used by the operation.</param>
/// <param name="configIndexPort">The config index port used by the operation.</param>
void InitializeChipInfo(MainboardChipInfo& chip, MainboardChipVendor vendor, MainboardChipAccessKind accessKind, uint16 configIndexPort);

/// <summary>
/// Configures an index/data runtime transport from a base and index-port offset.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="base">The base used by the operation.</param>
/// <param name="indexOffset">The index offset used by the operation.</param>
void SetRuntimePortsIndexed(MainboardChipInfo& chip, uint16 base, uint16 indexOffset);

/// <summary>
/// Configures a direct runtime transport whose register indices are added to one base port.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="base">The base used by the operation.</param>
/// <param name="portCount">The number of consecutive ports decoded by the device.</param>
void SetRuntimePortsDirect(MainboardChipInfo& chip, uint16 base, uint16 portCount);

/// <summary>
/// Configures the standard banked index/data runtime transport.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="base">The base used by the operation.</param>
void SetRuntimePortsBanked(MainboardChipInfo& chip, uint16 base);

/// <summary>
/// Configures Nuvoton eSIO page/index/data runtime ports.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="base">The base used by the operation.</param>
void SetRuntimePortsNuvotonEsio(MainboardChipInfo& chip, uint16 base);

/// <summary>
/// Sends an ACPI EC read command, waits for the address/data handshakes and reads one register byte.
/// </summary>
/// <param name="commandStatusPort">The command status port used by the operation.</param>
/// <param name="dataPort">The data port used by the operation.</param>
/// <param name="address">The address used by the operation.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool ReadAcpiEmbeddedControllerRegister(uint16 commandStatusPort, uint16 dataPort, uint8 address, uint8& value);

/// <summary>
/// Sends an ACPI EC write command and transfers one register address and data byte through the input handshakes.
/// </summary>
/// <param name="commandStatusPort">The command status port used by the operation.</param>
/// <param name="dataPort">The data port used by the operation.</param>
/// <param name="address">The address used by the operation.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool WriteAcpiEmbeddedControllerRegister(uint16 commandStatusPort, uint16 dataPort, uint8 address, uint8 value);

/// <summary>
/// Sends a permitted one-byte OEM fan command through the primary ACPI EC port pair.
/// </summary>
/// <param name="commandStatusPort">The detected EC command/status port.</param>
/// <param name="dataPort">The detected EC data port.</param>
/// <param name="profile">The fan profile selected from system firmware.</param>
/// <param name="command">The OEM command to validate.</param>
/// <param name="value">The fan duty or automatic mode byte to validate.</param>
/// <returns>Success, access denied for an unsupported request, or an I/O device error.</returns>
NTSTATUS WriteAcpiEmbeddedControllerFanCommand(
    uint16 commandStatusPort, uint16 dataPort, blacksharp_ec_fan_profile profile, uint8 command, uint8 value);

/// <summary>
/// Reads one runtime register using the chip's discovered direct, indexed, or eSIO transport.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="index">The zero-based index of the target entry.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool ReadRuntimeRegister(const MainboardChipInfo& chip, uint8 index, uint8& value);

/// <summary>
/// Writes one runtime register using the chip's discovered direct, indexed, or eSIO transport.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="index">The zero-based index of the target entry.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool WriteRuntimeRegister(const MainboardChipInfo& chip, uint8 index, uint8 value);

/// <summary>
/// Optionally selects a bank, reads one runtime register, and restores the previous bank when requested.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="bank">The bank used by the operation.</param>
/// <param name="index">The zero-based index of the target entry.</param>
/// <param name="flags">The active option or access flags.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool ReadRuntimeRegisterWithOptionalBank(const MainboardChipInfo& chip, uint8 bank, uint8 index, uint16 flags, uint8& value);

/// <summary>
/// Optionally selects a bank, writes one runtime register, and restores the previous bank when requested.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="bank">The bank used by the operation.</param>
/// <param name="index">The zero-based index of the target entry.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <param name="flags">The active option or access flags.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool WriteRuntimeRegisterWithOptionalBank(const MainboardChipInfo& chip, uint8 bank, uint8 index, uint8 value, uint16 flags);

/// <summary>
/// Opens configuration mode for a discovered controller when its protocol requires it.
/// </summary>
/// <param name="chip">The discovered chip record.</param>
/// <param name="exitRequired">Receives whether a successful call opened configuration mode.</param>
/// <returns>
/// <see langword="true"/> if configuration access was granted. Otherwise, <see langword="false"/>.
/// </returns>
bool EnterChipConfigMode(const MainboardChipInfo& chip, bool& exitRequired);

/// <summary>
/// Sends the vendor-specific exit sequence for a discovered chip.
/// National controllers require no exit sequence.
/// </summary>
/// <param name="chip">The chip record containing the vendor and configuration port.</param>
void ExitChipConfigMode(const MainboardChipInfo& chip);

/// <summary>
/// Selects a logical device and enables it only when its activation register is currently clear.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
/// <param name="logicalDeviceNumber">The logical device number used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool EnsureSuperIoLogicalDeviceEnabled(uint16 configIndexPort, uint8 logicalDeviceNumber);

/// <summary>
/// Determines whether a Nuvoton chip implements the hardware-monitor I/O-space lock bit.
/// </summary>
/// <param name="chipID">The chip ID used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsNuvotonHardwareMonitorIoSpaceLockChip(uint16 chipID);

/// <summary>
/// Clears and verifies the Nuvoton hardware-monitor I/O-space lock when supported.
/// </summary>
/// <param name="configIndexPort">The config index port used by the operation.</param>
/// <param name="chipID">The chip ID used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool EnsureNuvotonHardwareMonitorIoSpaceUnlocked(uint16 configIndexPort, uint16 chipID);

/// <summary>
/// Resolves, validates, and configures a supported Nuvoton/Fintek hardware-monitor runtime window.
/// </summary>
/// <param name="chip">The chip used by the operation.</param>
/// <param name="chipHigh">The chip high used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool InitializeNuvotonRuntime(MainboardChipInfo& chip, uint8 chipHigh);

/// <summary>
/// Recognizes a supported National Semiconductor Super I/O device identifier.
/// </summary>
/// <param name="deviceID">The device ID used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsKnownNationalDevice(uint8 deviceID);

/// <summary>
/// Recognizes a National Semiconductor PC87360-family device identifier.
/// </summary>
/// <param name="deviceID">The device ID used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsNationalPc87360FamilyDevice(uint8 deviceID);

/// <summary>
/// Recognizes an SMSC device that exposes the standard Super I/O monitoring layout.
/// </summary>
/// <param name="deviceID">The device ID used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsKnownSmscStandardDevice(uint8 deviceID);

/// <summary>
/// Recognizes an SMSC SCH device that requires mailbox-based monitoring access.
/// </summary>
/// <param name="deviceID">The device ID used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsSmscSchMailboxDevice(uint8 deviceID);

/// <summary>
/// Selects the hardware-monitor logical-device number for an SMSC family.
/// </summary>
/// <param name="deviceID">The device ID used by the operation.</param>
/// <returns>The value produced by get SMSC runtime logical device.</returns>
uint8 GetSmscRuntimeLogicalDevice(uint8 deviceID);

/// <summary>
/// Recognizes the high byte of a supported Nuvoton-compatible chip identifier.
/// </summary>
/// <param name="chipHigh">The chip high used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsKnownNuvotonCompatibleChipHigh(uint8 chipHigh);

/// <summary>
/// Determines whether a Nuvoton-compatible chip stores its runtime base in the alternate register pair.
/// </summary>
/// <param name="chipHigh">The chip high used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool UsesNuvotonAlternateRuntimeBaseRegister(uint8 chipHigh);

/// <summary>
/// Recognizes an explicit or range-based ITE chip identifier suitable for guarded probing.
/// </summary>
/// <param name="chipID">The chip ID used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
bool IsLikelyIteChip(uint16 chipID);

/// <summary>
/// Classifies a compatible chip as Nuvoton, Winbond, or Fintek from its identifier layout.
/// </summary>
/// <param name="chipID">The chip ID used by the operation.</param>
/// <param name="chipHigh">The chip high used by the operation.</param>
/// <returns>The value produced by get Nuvoton compatible chip vendor.</returns>
MainboardChipVendor GetNuvotonCompatibleChipVendor(uint16 chipID, uint8 chipHigh);

/// <summary>
/// Selects the hardware-monitor logical-device number for a Nuvoton-compatible chip.
/// </summary>
/// <param name="chipID">The chip ID used by the operation.</param>
/// <param name="chipHigh">The chip high used by the operation.</param>
/// <returns>The value produced by get Nuvoton hardware monitor logical device.</returns>
uint8 GetNuvotonHardwareMonitorLogicalDevice(uint16 chipID, uint8 chipHigh);

/// <summary>
/// Selects the hardware-monitor logical-device number for an ITE chip generation.
/// </summary>
/// <param name="chipID">The chip ID used by the operation.</param>
/// <returns>The value produced by get ITE hardware monitor logical device.</returns>
uint8 GetIteHardwareMonitorLogicalDevice(uint16 chipID);
