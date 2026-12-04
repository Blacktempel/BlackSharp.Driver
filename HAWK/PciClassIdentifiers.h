// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <stdint.h>

/// <summary>
/// Defines PCI class identifiers.
/// </summary>
namespace PciClassIdentifiers
{
    /// <summary>
    /// PCI configuration offset containing revision, programming interface, subclass and base class.
    /// </summary>
    constexpr uint8_t ClassRevisionOffset = 0x08;

    /// <summary>
    /// Base class for serial-bus controllers.
    /// </summary>
    constexpr uint8_t SerialBusControllerBaseClass = 0x0C;

    /// <summary>
    /// Serial-bus subclass for SMBus controllers.
    /// </summary>
    constexpr uint8_t SMBusControllerSubclass = 0x05;

}
