// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Defines AMD register addresses used by both native hardware backends.
/// </summary>
namespace AmdCommonHardware
{
    /// <summary>
    /// Locates the PCI register selecting an SMN address.
    /// </summary>
    constexpr uint32_t AmdSmnAddressOffset = 0x60;

    /// <summary>
    /// Locates the PCI register transferring SMN data.
    /// </summary>
    constexpr uint32_t AmdSmnDataOffset = 0x64;

    /// <summary>
    /// Locates the fixed AMD FCH ACPI MMIO window.
    /// </summary>
    constexpr uint64_t AmdFchAcpiMmioBase = 0xFED40000ull;

    /// <summary>
    /// Defines the allowlisted FCH MMIO window length of 8192 bytes.
    /// </summary>
    constexpr uint32_t AmdFchMmioLength = 0x2000;
}
