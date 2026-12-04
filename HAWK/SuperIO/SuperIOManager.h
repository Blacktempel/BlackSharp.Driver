// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <IOCTL.h>
#include <include/blacksharp_ec_command_policy.h>

/// <summary>
/// Coordinates super I/O operations in the kernel driver.
/// </summary>
class SuperIOManager
{
public:
    /// <summary>
    /// Loads the EC fan command profile from the system's SMBIOS table.
    /// </summary>
    SuperIOManager();

    /// <summary>
    /// Rebuilds the chip table by probing only supported Super I/O and embedded-controller transports.
    /// </summary>
    /// <returns>The number of validated chips published for access.</returns>
    uint32 DetectChips();

    /// <summary>
    /// Copies a consistent generation-tagged snapshot of all detected chip records to an IOCTL buffer.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS GetChipInfosSnapshot(void* buffer, uint32 outputLength, uint64& information) const;

    /// <summary>
    /// Reads a Super I/O configuration register from the requested port.
    /// Preserves a recognized secondary ITE controller's open configuration mode.
    /// </summary>
    /// <param name="packet">
    /// The port, mode, register index and optional logical device. Receives the register value on success.
    /// </param>
    /// <returns>
    /// <c>STATUS_SUCCESS</c> after the register read. Otherwise, an NTSTATUS code for the rejected request or lock failure.
    /// </returns>
    NTSTATUS ReadConfiguration(MainboardChipConfigurationReadPacket& packet);

    /// <summary>
    /// Unlocks the Nuvoton hardware-monitor I/O space or enables the NCT6701D hardware-monitor logical device.
    /// </summary>
    /// <param name="packet">The requested operation, configuration port, and expected chip ID.</param>
    /// <returns>
    /// <c>STATUS_SUCCESS</c> when the requested state is confirmed. Otherwise, an NTSTATUS error code.
    /// </returns>
    NTSTATUS ControlConfiguration(MainboardChipConfigurationControlPacket& packet);

    /// <summary>
    /// Validates and registers a caller-discovered runtime transport against approved ports.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS RegisterTransport(MainboardChipTransportRegistrationPacket& packet);

    /// <summary>
    /// Reads or writes one allowlisted configuration, runtime, or embedded-controller register.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AccessRegister(MainboardChipRegisterAccessPacket& packet);

    /// <summary>
    /// Reads a standard ACPI EC register or writes an allowlisted fan command.
    /// </summary>
    /// <param name="packet">The versioned request and detected chip handle. Receives the register value for a successful read.</param>
    /// <returns>An NTSTATUS code indicating success or a packet, chip, policy, synchronization, or I/O failure.</returns>
    NTSTATUS AccessEmbeddedControllerCommand(EmbeddedControllerCommandPacket& packet);

private:
    /// <summary>
    /// Stores the fan command profile selected from the kernel-reported baseboard identity.
    /// </summary>
    const blacksharp_ec_fan_profile _ECFanProfile;

    /// <summary>
    /// Carries a transport request and its matching kernel-derived record during configuration probing.
    /// </summary>
    struct RegistrationProbe
    {
        /// <summary>
        /// Caller metadata used to select a detected transport.
        /// </summary>
        const MainboardChipInfo& Requested;

        /// <summary>
        /// Receives the matching live chip record.
        /// </summary>
        MainboardChipInfo& Detected;
    };

    /// <summary>
    /// Reads a runtime or configuration register from a discovered chip.
    /// </summary>
    /// <param name="chipIndex">The index in the driver inventory.</param>
    /// <param name="space">The requested register space.</param>
    /// <param name="bank">The runtime bank when bank selection is requested.</param>
    /// <param name="registerIndex">The register address within the requested space.</param>
    /// <param name="flags">The runtime access flags.</param>
    /// <param name="value">Receives the register byte on success.</param>
    /// <returns>
    /// <see langword="true"/> if the register was read. Otherwise, <see langword="false"/>.
    /// </returns>
    bool ReadRegister(uint32 chipIndex, MainboardChipRegisterSpace space, uint8 bank, uint8 registerIndex, uint16 flags, uint8& value);

    /// <summary>
    /// Dispatches one register write to the validated transport represented by a chip record.
    /// </summary>
    /// <param name="chipIndex">The chip index used by the operation.</param>
    /// <param name="space">The space used by the operation.</param>
    /// <param name="bank">The bank used by the operation.</param>
    /// <param name="registerIndex">The register index used by the operation.</param>
    /// <param name="flags">The active option or access flags.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool WriteRegister(uint32 chipIndex, MainboardChipRegisterSpace space, uint8 bank, uint8 registerIndex, uint16 flags, uint8 value);

    /// <summary>
    /// Probes a Super I/O index port for controllers.
    /// Reads a recognized secondary ITE through its open configuration mode.
    /// </summary>
    /// <param name="configIndexPort">The Super I/O index port to probe.</param>
    /// <param name="registration">
    /// The transport request to match. <see langword="nullptr"/> adds detected chips to the driver inventory.
    /// </param>
    /// <returns>
    /// <see langword="true"/> if a chip was added or matched the requested transport. Otherwise, <see langword="false"/>.
    /// </returns>
    bool ProbeConfigPort(uint16 configIndexPort, RegistrationProbe* registration = nullptr);

    /// <summary>
    /// Probes a National Semiconductor configuration protocol and publishes a supported chip.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="registration">Selects a transport for registration when supplied. A null value publishes inventory records.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryNationalSuperIO(uint16 configIndexPort, RegistrationProbe* registration);

    /// <summary>
    /// Probes the standard SMSC configuration protocol and publishes a supported chip.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="registration">Selects a transport for registration when supplied. A null value publishes inventory records.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TrySmscSuperIO(uint16 configIndexPort, RegistrationProbe* registration);

    /// <summary>
    /// Probes an SMSC SCH mailbox controller and publishes its runtime transport.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="registration">Selects a transport for registration when supplied. A null value publishes inventory records.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TrySmscSchSuperIO(uint16 configIndexPort, RegistrationProbe* registration);

    /// <summary>
    /// Probes the Fintek configuration protocol and publishes a supported hardware monitor.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="registration">Selects a transport for registration when supplied. A null value publishes inventory records.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryFintekSuperIO(uint16 configIndexPort, RegistrationProbe* registration);

    /// <summary>
    /// Probes the Nuvoton/Winbond configuration protocol and publishes a supported hardware monitor.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="registration">Selects a transport for registration when supplied. A null value publishes inventory records.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryNuvotonSuperIO(uint16 configIndexPort, RegistrationProbe* registration);

    /// <summary>
    /// Tries the supported ITE unlock protocols for one configuration port.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="registration">Selects a transport for registration when supplied. A null value publishes inventory records.</param>
    /// <param name="bridgeDetected">Receives whether the probe encountered the IT8883 bridge.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryIteSuperIO(uint16 configIndexPort, RegistrationProbe* registration, bool& bridgeDetected);

    /// <summary>
    /// Sends an ITE entry sequence and probes the controller.
    /// Leaves the secondary configuration mode open when the IT8883 bridge responds.
    /// </summary>
    /// <param name="configIndexPort">The Super I/O index port to probe.</param>
    /// <param name="key">The ITE unlock key used when the two-write 0x87 sequence is disabled.</param>
    /// <param name="useDouble87Entry">Selects the entry sequence that writes 0x87 twice.</param>
    /// <param name="registration">
    /// The transport request to match. <see langword="nullptr"/> adds the detected chip to the driver inventory.
    /// </param>
    /// <param name="bridgeDetected">Receives whether the live identity is that of the IT8883 bridge.</param>
    /// <returns>
    /// <see langword="true"/> if a chip was added or matched the requested transport. Otherwise, <see langword="false"/>.
    /// </returns>
    bool TryIteSuperIOWithKey(uint16 configIndexPort, uint16 key, bool useDouble87Entry, RegistrationProbe* registration, bool& bridgeDetected);

    /// <summary>
    /// Recovers a monitor behind the secondary IT8883 bridge during discovery.
    /// </summary>
    /// <param name="configIndexPort">The Super I/O index port held by discovery.</param>
    /// <param name="chipID">The bridge identity read from that port.</param>
    /// <returns><see langword="true"/> if a usable monitor was added to the inventory.</returns>
    bool TryRecoverIte8883Monitor(uint16 configIndexPort, uint16 chipID);

    /// <summary>
    /// Reads ITE identity and runtime port registers in an open configuration session.
    /// </summary>
    /// <param name="configIndexPort">The Super I/O index port.</param>
    /// <param name="registration">
    /// A transport request with the direct I/O flag enables GPIO probing.
    /// <see langword="nullptr"/> skips GPIO probing.
    /// </param>
    /// <param name="chip">Receives the detected chip record on success.</param>
    /// <param name="expectedChipID">The required live chip ID when nonzero.</param>
    /// <returns>
    /// <see langword="true"/> if the chip record was populated. The record flags unusable runtime ports.
    /// Otherwise, <see langword="false"/>.
    /// </returns>
    bool ReadIteChipInfo(uint16 configIndexPort, const RegistrationProbe* registration, MainboardChipInfo& chip, uint16 expectedChipID = 0);

    /// <summary>
    /// Probes the ASPEED configuration protocol and publishes a supported controller.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="registration">Selects a transport for registration when supplied. A null value publishes inventory records.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryAspeedSuperIO(uint16 configIndexPort, RegistrationProbe* registration);

    /// <summary>
    /// Probes the validated Dell SMI transport and publishes its embedded-controller record.
    /// </summary>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryDellBiosEmbeddedController();

    /// <summary>
    /// Probes standard ACPI EC port pairs and publishes the first responsive controller.
    /// </summary>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryAcpiEmbeddedController();

    /// <summary>
    /// Validates one ACPI EC command/status and data-port pair by reading its chip identifier.
    /// </summary>
    /// <param name="commandStatusPort">The command status port used by the operation.</param>
    /// <param name="dataPort">The data port used by the operation.</param>
    /// <param name="revision">The revision used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryAcpiEmbeddedControllerPortSet(uint16 commandStatusPort, uint16 dataPort, uint32 revision);

    /// <summary>
    /// Probes the specified configuration port for a matching kernel-derived transport.
    /// </summary>
    /// <param name="requestedChip">The requested chip used by the operation.</param>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryBuildRegisteredTransport(const MainboardChipInfo& requestedChip, MainboardChipInfo& chip);

    /// <summary>
    /// Publishes a detected inventory record or returns it as the matching registration result.
    /// </summary>
    /// <param name="chip">The record created from the hardware probe.</param>
    /// <param name="registration">The transport request and result, or null for inventory discovery.</param>
    /// <returns>Whether the record was published or matched the registration request.</returns>
    bool RecordProbedChip(const MainboardChipInfo& chip, RegistrationProbe* registration);

    /// <summary>
    /// Finds an existing chip with the same stable transport identity.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryFindMatchingChip(const MainboardChipInfo& chip, uint32& index) const;

    /// <summary>
    /// Adds a nonduplicate validated chip when the inventory has free capacity and assigns its generation-tagged handle.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool AddChip(const MainboardChipInfo& chip, uint32* index = nullptr);
};

/// <summary>
/// Shared Super I/O manager created during driver initialization and destroyed during unload.
/// </summary>
extern SuperIOManager* g_SuperIOManager;
