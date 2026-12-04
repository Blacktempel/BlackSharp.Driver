// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <Core.h>

/// <summary>
/// Contains the request fields and sector data for an ATA SMART read.
/// </summary>
struct StorageSmartPacket
{
    /// <summary>
    /// Identifies the packet layout version.
    /// </summary>
    static constexpr uint32 PacketVersion = 1;

    /// <summary>
    /// Contains the packet size.
    /// </summary>
    uint32 Size;

    /// <summary>
    /// Contains the packet version.
    /// </summary>
    uint32 Version;

    /// <summary>
    /// Identifies the Windows physical disk number.
    /// </summary>
    uint32 DiskNumber;

    /// <summary>
    /// Selects SMART READ DATA (0xD0) or READ THRESHOLDS (0xD1).
    /// </summary>
    uint32 Feature;

    /// <summary>
    /// Receives exactly one ATA SMART sector.
    /// </summary>
    uint8 Data[512];
};

static_assert(sizeof(StorageSmartPacket) == 528, "Unexpected storage SMART packet layout.");
