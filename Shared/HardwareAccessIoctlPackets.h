// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stddef.h>
#include <stdint.h>

/// <summary>
/// Selects a hardware address space for a native scalar access.
/// </summary>
enum class HAWKHardwareAccessSpace : uint16_t
{
    /// <summary>
    /// Indicates that the HAWK hardware access space value is unknown.
    /// </summary>
    Unknown = 0,

    /// <summary>
    /// Selects the I/O port HAWK hardware access space option.
    /// </summary>
    IoPort           = 1,

    /// <summary>
    /// Selects the PCI configuration HAWK hardware access space option.
    /// </summary>
    PciConfiguration = 2,

    /// <summary>
    /// Selects the physical memory HAWK hardware access space option.
    /// </summary>
    PhysicalMemory   = 3,

    /// <summary>
    /// Selects the indexed I/O port HAWK hardware access space option.
    /// </summary>
    IndexedIoPort    = 4,

    /// <summary>
    /// Selects the SMI call HAWK hardware access space option.
    /// </summary>
    SmiCall          = 5,
};

/// <summary>
/// Selects a native hardware read or write.
/// </summary>
enum class HAWKHardwareAccessOperation : uint8_t
{
    /// <summary>
    /// Selects the read HAWK hardware access operation option.
    /// </summary>
    Read  = 0,

    /// <summary>
    /// Selects the write HAWK hardware access operation option.
    /// </summary>
    Write = 1,
};

#pragma pack(push, 4)

/// <summary>
/// Carries one validated scalar hardware access across the native backend boundary.
/// </summary>
struct HAWKHardwareAccessPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t                      Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                      Version;

    /// <summary>
    /// Carries the space value exchanged through the driver I/O control contract.
    /// </summary>
    HAWKHardwareAccessSpace     Space;

    /// <summary>
    /// Carries the operation value exchanged through the driver I/O control contract.
    /// </summary>
    HAWKHardwareAccessOperation Operation;

    /// <summary>
    /// Carries the length value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t                       Length;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                      Reserved;

    /// <summary>
    /// Carries the address value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t                      Address;

    /// <summary>
    /// Carries the offset value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                      Offset;

    /// <summary>
    /// Carries the reserved2 value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                      Reserved2;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t                      Value;
};

static_assert(sizeof(HAWKHardwareAccessPacket) == 40, "Unexpected hardware access packet layout.");
static_assert(offsetof(HAWKHardwareAccessPacket, Operation) == 10, "Unexpected hardware access operation offset.");
static_assert(offsetof(HAWKHardwareAccessPacket, Value) == 32, "Unexpected hardware access value offset.");

#pragma pack(pop)
