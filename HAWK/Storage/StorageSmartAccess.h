// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

/// <summary>
/// Provides ATA SMART page reads through the storage miniport.
/// </summary>
namespace StorageSmartAccess
{
    /// <summary>
    /// Reads one SMART page from the selected physical disk through an internal SCSI request.
    /// </summary>
    /// <param name="buffer">The versioned request and response packet.</param>
    /// <param name="inputLength">The size of the caller's input buffer.</param>
    /// <param name="outputLength">The size of the caller's output buffer.</param>
    /// <param name="information">Receives the number of response bytes.</param>
    /// <returns>The NT status of the read.</returns>
    NTSTATUS HandleReadIoctl(void* buffer, ULONG inputLength, ULONG outputLength, ULONG_PTR& information);
}
