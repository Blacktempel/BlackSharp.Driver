// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <Limits.h>

/// <summary>
/// Owns the raw SMBIOS allocation returned by the Windows firmware-table provider.
/// </summary>
class SmbiosTable
{
public:
    /// <summary>
    /// Loads the SMBIOS structure stream after checking the firmware-query size and Windows wrapper length.
    /// </summary>
    SmbiosTable();

    /// <summary>
    /// Releases the firmware-query allocation.
    /// </summary>
    ~SmbiosTable();

    /// <summary>
    /// Keeps the firmware allocation owned by one table instance.
    /// </summary>
    SmbiosTable(const SmbiosTable&) = delete;

    /// <summary>
    /// Keeps the allocation in the instance that loaded the firmware stream.
    /// </summary>
    SmbiosTable(SmbiosTable&&) = delete;

    /// <summary>
    /// Disables assignment between owned firmware allocations.
    /// </summary>
    SmbiosTable& operator=(const SmbiosTable&) = delete;

    /// <summary>
    /// Disables transfer assignment between owned firmware allocations.
    /// </summary>
    SmbiosTable& operator=(SmbiosTable&&) = delete;

    /// <summary>
    /// Returns the validated structure stream after the Windows wrapper.
    /// </summary>
    /// <returns>The stream, or null when loading failed.</returns>
    const uint8* Data() const;

    /// <summary>
    /// Returns the firmware query or table validation status.
    /// </summary>
    /// <returns>STATUS_SUCCESS when the structure stream is available.</returns>
    NTSTATUS Status() const;

    /// <summary>
    /// Returns the validated structure stream length.
    /// </summary>
    /// <returns>The number of available structure bytes, or zero when loading failed.</returns>
    uint32 Length() const;

private:
    /// <summary>
    /// Stores the owned firmware-query allocation, including its Windows wrapper.
    /// </summary>
    uint8* _Buffer;

    /// <summary>
    /// Stores the validated structure stream length, or zero after a failed query.
    /// </summary>
    uint32 _Length;

    /// <summary>
    /// Stores the status of loading the SMBIOS structure stream.
    /// </summary>
    NTSTATUS _Status;
};
