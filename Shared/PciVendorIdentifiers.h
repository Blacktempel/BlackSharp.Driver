// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Provides PCI vendor identifiers.
/// </summary>
namespace PciVendorIdentifiers
{
    /// <summary>
    /// Identifies AMD chipset PCI functions.
    /// </summary>
    constexpr uint16_t AmdVendorID = 0x1022;

    /// <summary>
    /// Identifies ATI PCI functions, including legacy southbridges and AMD display adapters.
    /// </summary>
    constexpr uint16_t AtiVendorID = 0x1002;

    /// <summary>
    /// Identifies Hygon PCI functions that can share AMD-compatible controllers.
    /// </summary>
    constexpr uint16_t HygonVendorID = 0x1D94;

    /// <summary>
    /// Identifies Intel PCI functions.
    /// </summary>
    constexpr uint16_t IntelVendorID = 0x8086;
}
