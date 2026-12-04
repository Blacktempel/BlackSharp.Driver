// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <Limits.h>

namespace HardwareAccessPorts
{
    /// <summary>
    /// Defines the highest address representable by the x86 16-bit I/O-port space.
    /// </summary>
    constexpr uint32 MaximumIoPort                    = 0xFFFF;

    /// <summary>
    /// Selects a PCI configuration register for legacy configuration mechanism 1.
    /// </summary>
    constexpr uint16 PciConfigurationAddressPort      = 0x0CF8;

    /// <summary>
    /// Marks the final address/data byte occupied by PCI configuration mechanism 1.
    /// </summary>
    constexpr uint16 PciConfigurationMechanismEndPort = 0x0CFF;

    /// <summary>
    /// Validates a nonempty I/O-port range and rejects overlap with the PCI configuration address/data ports.
    /// </summary>
    /// <param name="firstPort">The first port used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    constexpr bool IsSafeIoPortRange(uint32 firstPort, uint32 length)
    {
        if (length == 0 || firstPort > MaximumIoPort || length - 1 > MaximumIoPort - firstPort)
        {
            return false;
        }

        const auto lastPort = firstPort + length - 1;

        return lastPort < PciConfigurationAddressPort
            || firstPort > PciConfigurationMechanismEndPort;
    }

    /// <summary>
    /// Selects a Super I/O configuration register through the primary index port.
    /// </summary>
    constexpr uint16 SuperIoPrimaryIndexPort    = 0x002E;

    /// <summary>
    /// Transfers Super I/O configuration data selected through <see cref="SuperIoPrimaryIndexPort"/>.
    /// </summary>
    constexpr uint16 SuperIoPrimaryDataPort     = 0x002F;

    /// <summary>
    /// Selects a Super I/O configuration register through the secondary index port.
    /// </summary>
    constexpr uint16 SuperIoSecondaryIndexPort  = 0x004E;

    /// <summary>
    /// Transfers Super I/O configuration data selected through <see cref="SuperIoSecondaryIndexPort"/>.
    /// </summary>
    constexpr uint16 SuperIoSecondaryDataPort   = 0x004F;

    /// <summary>
    /// Selects a Super I/O configuration register through the legacy high index port.
    /// </summary>
    constexpr uint16 SuperIoLegacyHighIndexPort = 0x0370;

    /// <summary>
    /// Transfers Super I/O configuration data selected through <see cref="SuperIoLegacyHighIndexPort"/>.
    /// </summary>
    constexpr uint16 SuperIoLegacyHighDataPort  = 0x0371;

    /// <summary>
    /// Selects a Super I/O configuration register through the legacy low index port.
    /// </summary>
    constexpr uint16 SuperIoLegacyLowIndexPort  = 0x03F0;

    /// <summary>
    /// Transfers Super I/O configuration data selected through <see cref="SuperIoLegacyLowIndexPort"/>.
    /// </summary>
    constexpr uint16 SuperIoLegacyLowDataPort   = 0x03F1;

    /// <summary>
    /// Transfers command payload and response bytes for the primary ACPI embedded controller.
    /// </summary>
    constexpr uint16 AcpiEcPrimaryDataPort            = 0x0062;

    /// <summary>
    /// Accepts commands and reports buffer state for the primary ACPI embedded controller.
    /// </summary>
    constexpr uint16 AcpiEcPrimaryCommandStatusPort   = 0x0066;

    /// <summary>
    /// Transfers command payload and response bytes for the secondary ACPI embedded controller.
    /// </summary>
    constexpr uint16 AcpiEcSecondaryDataPort          = 0x0068;

    /// <summary>
    /// Accepts commands and reports buffer state for the secondary ACPI embedded controller.
    /// </summary>
    constexpr uint16 AcpiEcSecondaryCommandStatusPort = 0x006C;

    /// <summary>
    /// Reports command completion for the GIGABYTE embedded-controller mailbox.
    /// </summary>
    /// <remarks>
    /// The GIGABYTE EC mailbox data port aliases SuperIoLegacyLowIndexPort.
    /// </remarks>
    constexpr uint16 GigabyteEcMailboxStatusPort    = 0x03F4;

    /// <summary>
    /// Holds the low command/address byte of the ASUS embedded-controller mailbox.
    /// </summary>
    constexpr uint16 AsusEcMailboxCommandLowPort    = 0x0A04;

    /// <summary>
    /// Holds the middle command/address byte of the ASUS embedded-controller mailbox.
    /// </summary>
    constexpr uint16 AsusEcMailboxCommandMiddlePort = 0x0A05;

    /// <summary>
    /// Holds the high command/address byte of the ASUS embedded-controller mailbox.
    /// </summary>
    constexpr uint16 AsusEcMailboxCommandHighPort   = 0x0A06;

    /// <summary>
    /// Transfers the payload byte for the ASUS embedded-controller mailbox.
    /// </summary>
    constexpr uint16 AsusEcMailboxDataPort          = 0x0A07;

    /// <summary>
    /// Selects a Dell BIOS embedded-controller mailbox register.
    /// </summary>
    constexpr uint16 DellBiosMailboxIndexPort       = 0x0910;

    /// <summary>
    /// Selects and arbitrates the active Nuvoton eSIO register page.
    /// </summary>
    constexpr uint16 NuvotonEsioPagePort  = 0x0A24;

    /// <summary>
    /// Selects a register within the active Nuvoton eSIO page.
    /// </summary>
    constexpr uint16 NuvotonEsioIndexPort = 0x0A25;

    /// <summary>
    /// Transfers data for the register selected through the Nuvoton eSIO page and index ports.
    /// </summary>
    constexpr uint16 NuvotonEsioDataPort  = 0x0A26;
}
