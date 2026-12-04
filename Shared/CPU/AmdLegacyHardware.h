// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stddef.h>
#include <stdint.h>

/// <summary>
/// Defines AMD legacy CPU and southbridge addresses shared by both native backends.
/// </summary>
namespace AmdLegacyHardware
{
    /// <summary>
    /// Locates the legacy AMD MSR reporting the current core frequency and voltage IDs.
    /// </summary>
    constexpr uint32_t MsrAmdCofVidStatus = 0xC0010071;

    /// <summary>
    /// Locates the AMD hardware configuration MSR.
    /// </summary>
    constexpr uint32_t MsrAmdHardwareConfiguration = 0xC0010015;

    /// <summary>
    /// Selects the Family 10h hardware configuration bit for the core TSC reference.
    /// </summary>
    constexpr uint64_t AmdLegacyTscFrequencySelectMask = 1ull << 24;

    /// <summary>
    /// Locates the AMD read-only alias of the actual performance counter.
    /// </summary>
    constexpr uint32_t MsrAmdAperfReadOnly = 0xC00000E8;

    /// <summary>
    /// Selects the extended power-management CPUID leaf.
    /// </summary>
    constexpr uint32_t AmdLegacyAdvancedPowerManagementLeaf = 0x80000007;

    /// <summary>
    /// Selects the EDX feature bit for the read-only APERF and MPERF aliases.
    /// </summary>
    constexpr uint32_t AmdLegacyAperfReadOnlyCpuidMask = 1u << 10;

    /// <summary>
    /// Selects the core frequency fields in the legacy AMD COFVID status.
    /// </summary>
    constexpr uint64_t AmdLegacyCofVidFrequencyMask = 0x1FFull;

    /// <summary>
    /// Defines the minimum active reference-clock measurement interval in microseconds.
    /// </summary>
    constexpr uint32_t MinimumAmdBusCalibrationMicroseconds = 100;

    /// <summary>
    /// Defines the maximum active reference-clock measurement interval in microseconds.
    /// </summary>
    constexpr uint32_t MaximumAmdBusCalibrationMicroseconds = 2000;

    /// <summary>
    /// Defines the minimum active interval for sampling APERF on a legacy AMD processor.
    /// </summary>
    constexpr uint32_t MinimumAmdAperfCalibrationMicroseconds = 1000;

    /// <summary>
    /// Identifies processor families with a legacy AMD COFVID calibration path.
    /// </summary>
    /// <param name="family">The decoded processor family.</param>
    /// <returns>True for a supported legacy family; otherwise, false.</returns>
    constexpr bool IsAmdLegacyBusCalibrationFamily(uint32_t family)
    {
        switch (family)
        {
            case 0x10:
            case 0x11:
            case 0x12:
            case 0x14:
            case 0x15:
            case 0x16:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Identifies the Family 0Fh miscellaneous-control PCI function.
    /// </summary>
    constexpr uint16_t AmdFamily0FMiscControlDeviceID = 0x1103;

    /// <summary>
    /// Locates the first Family 0Fh northbridge device.
    /// </summary>
    constexpr uint8_t AmdLegacyBaseDevice = 0x18;

    /// <summary>
    /// Selects the miscellaneous-control PCI function.
    /// </summary>
    constexpr uint8_t AmdLegacyMiscControlFunction = 3;

    /// <summary>
    /// Locates the legacy thermtrip status register.
    /// </summary>
    constexpr uint16_t AmdLegacyThermtripStatusOffset = 0xE4;

    /// <summary>
    /// Locates the legacy AMD southbridge device.
    /// </summary>
    constexpr uint8_t AmdLegacySouthbridgeDevice = 0x14;

    /// <summary>
    /// Selects the index port of the southbridge C-state counters.
    /// </summary>
    constexpr uint16_t AmdLegacyCstateIndexPort = 0xCD6;

    /// <summary>
    /// Selects the data port of the southbridge C-state counters.
    /// </summary>
    constexpr uint16_t AmdLegacyCstateDataPort = 0xCD7;

    /// <summary>
    /// Identifies the Hudson-2 southbridge.
    /// </summary>
    constexpr uint32_t AmdLegacyHudson2Device = 0x780B1022;

    /// <summary>
    /// Identifies the Bolton southbridge.
    /// </summary>
    constexpr uint32_t AmdLegacyBoltonDevice = 0x790B1022;

    /// <summary>
    /// Identifies the supported ATI southbridge.
    /// </summary>
    constexpr uint32_t AmdLegacyAtiSbDevice = 0x43851002;
}

#pragma pack(push, 4)

/// <summary>
/// Carries a validated Family 0Fh package/core selector and its thermtrip register.
/// </summary>
struct CpuAmdLegacyThermtripPacket
{
    /// <summary>
    /// Specifies the caller's packet capacity in bytes.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Identifies the packet contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Selects one of the supported northbridge devices.
    /// </summary>
    uint32_t CpuIndex;

    /// <summary>
    /// Selects one of the supported cores.
    /// </summary>
    uint32_t CoreIndex;

    /// <summary>
    /// Receives the unmodified thermtrip register value.
    /// </summary>
    uint32_t Value;
};

static_assert(sizeof(CpuAmdLegacyThermtripPacket) == 20, "Unexpected AMD thermtrip packet layout.");
static_assert(offsetof(CpuAmdLegacyThermtripPacket, Value) == 16, "Unexpected AMD thermtrip value offset.");

/// <summary>
/// Carries the packed pre-Zen C2/C3 residency counter values.
/// </summary>
struct CpuAmdLegacyCstateResidencyPacket
{
    /// <summary>
    /// Specifies the caller's packet capacity in bytes.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Identifies the packet contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Receives C2 in the low byte and C3 in the next byte.
    /// </summary>
    uint32_t Value;
};

static_assert(sizeof(CpuAmdLegacyCstateResidencyPacket) == 12, "Unexpected AMD C-state packet layout.");
static_assert(offsetof(CpuAmdLegacyCstateResidencyPacket, Value) == 8, "Unexpected AMD C-state value offset.");

#pragma pack(pop)
