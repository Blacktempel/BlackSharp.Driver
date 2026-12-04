// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <SMBusInterface.h>
#include <SMBusHardwareDescriptor.h>

#include <IOCTL.h>

#include <KernelList.h>
#include <KernelUniquePtr.h>

/// <summary>
/// Owns one detected SMBus transport together with its identity and reversible PCI configuration changes.
/// </summary>
struct SMBus
{
    /// <summary>
    /// Initializes a new <c>SMBus</c> instance.
    /// </summary>
    SMBus();

    /// <summary>
    /// Releases resources held by the <c>SMBus</c> instance.
    /// </summary>
    ~SMBus();

    /// <summary>
    /// Controller-specific SMBus transaction implementation.
    /// </summary>
    KernelUniquePtr<SMBusInterface> Interface;

    /// <summary>
    /// Stable controller identity returned to user mode.
    /// </summary>
    SMBusIdentificationResult   Identification;

    /// <summary>
    /// PCI enable bits to restore when this controller is destroyed.
    /// </summary>
    SMBusConfigurationOwnership ConfigurationOwnership;
};

/// <summary>
/// Coordinates SMBus operations in the kernel driver.
/// </summary>
class SMBusManager
{
public:
    /// <summary>
    /// Initializes a new <c>SMBusManager</c> instance.
    /// </summary>
    SMBusManager();

    /// <summary>
    /// Rediscovers supported PCI and Super I/O SMBus controllers from scratch.
    /// </summary>
    /// <returns>The number of usable SMBus interfaces retained by the manager.</returns>
    uint32 DetectSMBuses();

    /// <summary>
    /// Returns a detected SMBus entry by stable enumeration index.
    /// </summary>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <returns>The requested entry, or <see langword="nullptr"/> when the index is out of range.</returns>
    SMBus* GetSMBus(uint32 index);

    /// <summary>
    /// Returns the number of currently detected SMBus entries.
    /// </summary>
    /// <returns>The value produced by get SMBus count.</returns>
    uint32 GetSMBusCount() const;

    /// <summary>
    /// Copies up to the caller's capacity of stable SMBus identification records.
    /// </summary>
    /// <param name="results">The results used by the operation.</param>
    /// <param name="maxCount">The max count used by the operation.</param>
    /// <returns>The value produced by get identification results.</returns>
    uint32 GetIdentificationResults(SMBusIdentificationResult* results, uint32 maxCount) const;

    /// <summary>
    /// Returns the number of passively identified PCI SMBus candidates, including unsupported devices.
    /// </summary>
    /// <returns>The candidate count.</returns>
    uint32 GetCandidateCount() const;

    /// <summary>
    /// Copies the passive PCI SMBus candidate inventory.
    /// </summary>
    /// <param name="results">The output array.</param>
    /// <param name="maxCount">The number of available output records.</param>
    /// <returns>The number of copied candidates.</returns>
    uint32 GetCandidateResults(SMBusIdentificationResult* results, uint32 maxCount) const;

    /// <summary>
    /// Activates previously inventoried Intel or AMD SMBus hosts using existing PCI decoding.
    /// </summary>
    /// <returns>The number of newly activated controller interfaces.</returns>
    uint32 ActivateExperimentalControllers();

private:
    /// <summary>
    /// Enumerates supported PCI SMBus controllers and appends validated transports.
    /// </summary>
    /// <returns>The value produced by identify sm buses.</returns>
    uint32 IdentifySMBuses();

    /// <summary>
    /// Identifies and creates every logical SMBus interface exposed by one matched PCI function.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="desc">The desc used by the operation.</param>
    /// <param name="smbusCount">The SMBus count used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AddSMBusController(uint32 pciAddress, const SMBusHardwareDescriptor& desc, uint32& smbusCount);

    /// <summary>
    /// Transfers a constructed interface and its reversible configuration ownership into the manager.
    /// </summary>
    /// <param name="result">The result used by the operation.</param>
    /// <param name="interface">The interface used by the operation.</param>
    /// <param name="ownership">The ownership used by the operation.</param>
    /// <param name="smbusCount">The SMBus count used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AddSMBusInterface(SMBusIdentificationResult& result, KernelUniquePtr<SMBusInterface>& interface, const SMBusConfigurationOwnership& ownership, uint32& smbusCount);

    /// <summary>
    /// Executes descriptor-specific identification after validating the PCI function and base address.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="desc">The desc used by the operation.</param>
    /// <param name="result">The result used by the operation.</param>
    /// <param name="ownership">The ownership used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS IdentifySMBusController(uint32 pciAddress, const SMBusHardwareDescriptor& desc, SMBusIdentificationResult& result, SMBusConfigurationOwnership& ownership);

    /// <summary>
    /// Probes standard Super I/O configuration ports for an NCT679x secondary SMBus.
    /// </summary>
    /// <param name="smbusCount">The SMBus count used by the operation.</param>
    void IdentifyNuvotonNct679xSMBuses(uint32& smbusCount);

    /// <summary>
    /// Resolves and constructs one NCT679x SMBus interface at a specific Super I/O configuration port.
    /// </summary>
    /// <param name="configIndexPort">The config index port used by the operation.</param>
    /// <param name="result">The result used by the operation.</param>
    /// <param name="interface">The interface used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS IdentifyNuvotonNct679xSMBus(uint16 configIndexPort, SMBusIdentificationResult& result, KernelUniquePtr<SMBusInterface>& interface);

    /// <summary>
    /// Determines whether a newly discovered controller base duplicates an existing interface.
    /// </summary>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ContainsSMBusBaseAddress(uint16 baseAddress) const;

private:
    /// <summary>
    /// Owned list of all currently usable SMBus entries.
    /// </summary>
    KernelList<SMBus> SMBuses;

    /// <summary>
    /// Passive PCI identities retained separately from usable SMBus transports.
    /// </summary>
    KernelList<SMBusIdentificationResult> Candidates;

    /// <summary>
    /// Serializes explicit experimental activation requests.
    /// </summary>
    mutable FAST_MUTEX ActivationMutex;
};

/// <summary>
/// Shared SMBus manager created during driver initialization and destroyed during unload.
/// </summary>
extern SMBusManager* g_SMBusManager;
