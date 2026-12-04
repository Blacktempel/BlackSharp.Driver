// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stdint.h>

/// <summary>
/// Describes the driver's semantic protocol version returned to user mode.
/// </summary>
struct DriverVersion
{
    /// <summary>
    /// Major compatibility version.
    /// </summary>
    uint32_t Major;

    /// <summary>
    /// Minor feature version.
    /// </summary>
    uint32_t Minor;

    /// <summary>
    /// Patch version.
    /// </summary>
    uint32_t Patch;
};

static_assert(sizeof(DriverVersion) == 12, "Unexpected driver version layout.");
