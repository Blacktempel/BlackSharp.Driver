// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Defines NVIDIA GPU hardware identifiers, register offsets and I2C allow-lists.
/// </summary>
namespace NvidiaGpuHardware
{
    /// <summary>
    /// Identifies NVIDIA PCI display adapters.
    /// </summary>
    constexpr uint16_t NvidiaVendorID = 0x10DE;

    /// <summary>
    /// Locates the PMC_BOOT_0 chip-identification register in BAR0.
    /// </summary>
    constexpr uint32_t NvidiaPmcBoot0Offset = 0x000000;

    /// <summary>
    /// Selects the chip identifier in PMC_BOOT_0.
    /// </summary>
    constexpr uint32_t NvidiaPmcBoot0ChipShift = 20;

    /// <summary>
    /// Masks the shifted chip identifier.
    /// </summary>
    constexpr uint32_t NvidiaPmcBoot0ChipMask = 0xFFF;

    /// <summary>
    /// Locates the first supported thermal channel in BAR0.
    /// </summary>
    constexpr uint32_t NvidiaThermalMmioBase = 0xAD0A90;

    /// <summary>
    /// Counts the contiguous thermal-channel registers.
    /// </summary>
    constexpr uint32_t NvidiaThermalChannelCount = 6;

    /// <summary>
    /// Defines the 24-byte mapping for six 32-bit thermal-channel registers.
    /// </summary>
    constexpr uint32_t NvidiaThermalMmioSize = NvidiaThermalChannelCount * sizeof(uint32_t);

    /// <summary>
    /// Counts the supported bit-banged I2C controller routes.
    /// </summary>
    constexpr uint32_t NvidiaI2CControllerCount = 4;

    /// <summary>
    /// Locates the first I2C controller in BAR0.
    /// </summary>
    constexpr uint32_t NvidiaI2CControllerOffset = 0xE138;

    /// <summary>
    /// Defines the byte distance between adjacent I2C controller routes.
    /// </summary>
    constexpr uint32_t NvidiaI2CControllerStride = 24;

    /// <summary>
    /// Defines the 64-KiB BAR0 mapping containing all supported I2C routes.
    /// </summary>
    constexpr uint32_t NvidiaI2CMmioSize = 0x10000;

    /// <summary>
    /// Restricts I2C reads to the supported device addresses.
    /// </summary>
    constexpr uint8_t NvidiaI2CDeviceAddresses[] = { 0x29, 0x2A, 0x2B, 0x68 };

    /// <summary>
    /// Restricts I2C reads to the supported discrete registers.
    /// </summary>
    constexpr uint8_t NvidiaI2CRegisterAddresses[] = { 0x20, 0x21 };

    /// <summary>
    /// Locates the first register in the supported contiguous register range.
    /// </summary>
    constexpr uint8_t NvidiaI2CRegisterRangeStart = 0x80;

    /// <summary>
    /// Locates the final register in the supported contiguous register range.
    /// </summary>
    constexpr uint8_t NvidiaI2CRegisterRangeEnd = 0x97;
}
