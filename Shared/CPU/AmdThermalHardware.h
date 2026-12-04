// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

namespace AmdThermalHardware
{
    /// <summary>
    /// Locates the reported temperature register in the Zen SMN address space.
    /// </summary>
    constexpr uint32_t AmdZenReportedTemperatureRegister          = 0x00059800;

    /// <summary>
    /// Locates the reported temperature register in the Family 15h indirect address space.
    /// </summary>
    constexpr uint32_t AmdFamily15ReportedTemperatureRegister     = 0xD8200CA4;

    /// <summary>
    /// Locates the indirect address selector on the Family 15h root complex at D0F0.
    /// </summary>
    constexpr uint32_t AmdFamily15TemperatureAddressOffset        = 0xB8;

    /// <summary>
    /// Locates the indirect data register on the Family 15h root complex at D0F0.
    /// </summary>
    constexpr uint32_t AmdFamily15TemperatureDataOffset           = 0xBC;

    /// <summary>
    /// Identifies AMD processor families that use the Zen SMN address and data registers.
    /// </summary>
    /// <param name="family">The decoded processor family.</param>
    /// <returns>True for a known Zen SMN family; otherwise, false.</returns>
    constexpr bool IsAmdZenSmnFamily(uint32_t family)
    {
        return family == 0x17 || family == 0x18 || family == 0x19 || family == 0x1A;
    }

    /// <summary>
    /// Identifies Family 15h models that expose reported temperature through the indirect PCI registers.
    /// </summary>
    /// <param name="family">The decoded processor family.</param>
    /// <param name="model">The decoded processor model.</param>
    /// <returns>True for Family 15h models 60h through 7Fh; otherwise, false.</returns>
    constexpr bool IsAmdFamily15IndirectTemperatureModel(uint32_t family, uint32_t model)
    {
        return family == 0x15 && model >= 0x60 && model <= 0x7F;
    }
}
