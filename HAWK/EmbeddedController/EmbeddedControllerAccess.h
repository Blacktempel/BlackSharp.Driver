// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <Limits.h>

namespace EmbeddedControllerAccess
{
    /// <summary>
    /// Restores and releases any GIGABYTE ITE controller session owned by a closing file handle.
    /// </summary>
    /// <param name="fileObject">The file object whose session is closing.</param>
    void CleanupSession(PFILE_OBJECT fileObject);

    /// <summary>
    /// Restores and releases any remaining GIGABYTE ITE controller session.
    /// </summary>
    void Cleanup();

    /// <summary>
    /// Handles the MMIO read I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleMmioRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the dedicated GIGABYTE ITE controller I/O control request.
    /// </summary>
    /// <param name="fileObject">The file object that owns the controller session.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleGigabyteIteControl(
        PFILE_OBJECT fileObject,
        void* buffer,
        uint32 inputLength,
        uint32 outputLength,
        uint64& information);
}
