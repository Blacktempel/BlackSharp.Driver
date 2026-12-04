// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <Core.h>

/// <summary>
/// Exchanges one indexed Atlantic-2 adapter identity and its signed Celsius temperature.
/// </summary>
struct AquantiaThermalPacket
{
    /// <summary>
    /// Selects lookup by packed PCI address.
    /// </summary>
    static constexpr uint32 PciAddressLookupIndex = MAXULONG;

    /// <summary>
    /// Identifies the packet size for ABI validation.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Identifies the packet layout version.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Selects the indexed supported adapter or PCI-address lookup.
    /// </summary>
    uint32 Index;

    /// <summary>
    /// Selects an adapter by PCI address or receives the address of an indexed adapter.
    /// </summary>
    uint32 PciAddress;

    /// <summary>
    /// Receives the Aquantia PCI device identifier.
    /// </summary>
    uint32 DeviceID;

    /// <summary>
    /// Receives the temperature in degrees Celsius.
    /// </summary>
    int32 TemperatureCelsius;
};

static_assert(sizeof(AquantiaThermalPacket) == 24, "Unexpected Atlantic-2 thermal packet layout.");
