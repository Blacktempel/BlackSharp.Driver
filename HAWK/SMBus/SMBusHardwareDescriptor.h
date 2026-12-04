// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <IOCTL.h>

#include <KernelUniquePtr.h>
#include <SMBusInterface.h>

/// <summary>
/// Describes how a PCI SMBus controller is identified, enabled, and instantiated.
/// </summary>
struct SMBusHardwareDescriptor;

/// <summary>
/// Records PCI configuration bits temporarily enabled by HAWK and therefore owned for later restoration.
/// </summary>
struct SMBusConfigurationOwnership
{
    /// <summary>
    /// Whether HAWK enabled the PCI command register's I/O-space bit.
    /// </summary>
    bool  PciIoSpaceEnabled;

    /// <summary>
    /// PCI configuration offset whose host-enable bits were modified, or zero when none were changed.
    /// </summary>
    uint8 HostConfigOffset;

    /// <summary>
    /// Exact host-enable bits set by HAWK and eligible for later clearing.
    /// </summary>
    uint8 HostConfigMask;
};

/// <summary>
/// Defines a controller-specific PCI identification and safe-enablement routine.
/// </summary>
using SMBusIdentifyFunction = NTSTATUS (*)(uint32 pciAddress, const SMBusHardwareDescriptor& descriptor, SMBusIdentificationResult& result, SMBusConfigurationOwnership& ownership);

/// <summary>
/// Defines a routine that constructs the matching SMBus transport after identification.
/// </summary>
using SMBusCreateFunction   = NTSTATUS (*)(const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface);

/// <summary>
/// Binds one PCI match descriptor to controller-specific discovery, construction, and base-address rules.
/// </summary>
struct SMBusHardwareDescriptor
{
    /// <summary>
    /// PCI identifiers and register offsets exposed to user-mode identification results.
    /// </summary>
    SMBusDescriptor       Descriptor;

    /// <summary>
    /// Controller-specific discovery and validation routine.
    /// </summary>
    SMBusIdentifyFunction Identify;

    /// <summary>
    /// Controller-specific transport factory.
    /// </summary>
    SMBusCreateFunction   Create;

    /// <summary>
    /// Number of logical SMBus controllers represented by one matched PCI function.
    /// </summary>
    uint8                 ControllerCount;

    /// <summary>
    /// Mask that removes PCI BAR attribute or alignment bits from the raw base.
    /// </summary>
    uint16 BaseMask;

    /// <summary>
    /// Per-controller offset added after masking the base register.
    /// </summary>
    uint16 BaseAdd;

    /// <summary>
    /// PCI configuration register containing host-controller enable bits.
    /// </summary>
    /// <remarks>
    /// Some chipsets need a PCI configuration bit to expose or enable the SMBus host.
    /// Known examples are Intel SMBHSTCFG[0] at 0x40 and PIIX4-compatible
    /// SMBus enable at 0xD2.
    /// </remarks>
    uint8 HostConfigOffset;

    /// <summary>
    /// Host-enable bits that must be set before using the controller.
    /// </summary>
    uint8 HostConfigEnableMask;

    /// <summary>
    /// Controller-specific discovery and capability flags.
    /// </summary>
    uint32 Flags;
};

/// <summary>
/// Returns the immutable table of supported PCI SMBus controller descriptors.
/// </summary>
/// <param name="count">Receives the descriptor count.</param>
/// <returns>The first descriptor in the immutable table.</returns>
const SMBusHardwareDescriptor* GetSMBusHardwareDescriptors(uint32& count);

/// <summary>
/// Creates a conservative, read-only-discovered fallback descriptor for a new Intel or AMD PCI SMBus identity.
/// </summary>
/// <param name="vendorID">The candidate PCI vendor identifier.</param>
/// <param name="deviceID">The candidate PCI device identifier.</param>
/// <param name="descriptor">Receives the experimental transport descriptor.</param>
/// <returns>Whether a legacy fallback is available for this vendor.</returns>
bool TryCreateExperimentalSMBusDescriptor(uint16 vendorID, uint16 deviceID, SMBusHardwareDescriptor& descriptor);

/// <summary>
/// Restores only the PCI command and host-enable bits that HAWK previously changed.
/// </summary>
/// <param name="pciAddress">The packed bus/device/function address of the controller.</param>
/// <param name="ownership">The exact configuration changes owned by HAWK.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
NTSTATUS RestoreSMBusControllerConfiguration(uint32 pciAddress, const SMBusConfigurationOwnership& ownership);
