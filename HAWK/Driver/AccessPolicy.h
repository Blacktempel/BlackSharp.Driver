// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <IOCTL.h>

namespace DriverAccessPolicy
{
    /// <summary>
    /// Verifies that the request handle was opened with the access rights required by an IOCTL.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="requiredAccess">The required access used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateIoctlAccess(PIRP irp, ACCESS_MASK requiredAccess);

    /// <summary>
    /// Applies operation-specific access rights and security policy to a hardware-access request.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="operation">The operation used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateHardwareAccessIoctl(PIRP irp, HAWKHardwareAccessOperation operation);

    /// <summary>
    /// Determines whether adding an offset to an unsigned address would overflow.
    /// </summary>
    /// <param name="value">The value read from or written to the target.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool AddWouldOverflow(uint64 value, uint32 offset);

    /// <summary>
    /// Determines whether a direct I/O-port request is width-valid and inside an operation-specific allowlist.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="operation">The operation used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIoPortAccessAllowed(uint16 port, uint8 length, HAWKHardwareAccessOperation operation);

    /// <summary>
    /// Determines whether an index/data I/O-port pair is allowlisted for the requested operation and width.
    /// </summary>
    /// <param name="indexPort">The index port used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="operation">The operation used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIndexedIoPortAccessAllowed(uint16 indexPort, uint8 length, HAWKHardwareAccessOperation operation);

    /// <summary>
    /// Determines whether a physical-memory request targets a known device register range with a supported width.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsPhysicalMemoryAccessAllowed(const HAWKHardwareAccessPacket& packet);

    /// <summary>
    /// Determines whether an SMBus write targets an explicitly supported SPD, PMIC, or telemetry register.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedSmbusWrite(const SMBusTransferPacket& packet);

    /// <summary>
    /// Determines whether a PCI configuration request targets an allowlisted device/register/width combination.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsPciConfigurationAccessAllowed(const HAWKHardwareAccessPacket& packet);

    /// <summary>
    /// Determines whether an SMI request uses the sole supported firmware command port.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedSmiPort(uint32 port);

    /// <summary>
    /// Determines whether the requested operation can send a Dell SMI command.
    /// </summary>
    /// <param name="command">The Dell SMI command.</param>
    /// <param name="isWrite">Whether the request uses the write operation.</param>
    /// <returns>
    /// <see langword="true"/> if the command is allowed for the operation; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSupportedSmiCommand(uint32 command, bool isWrite);
}
