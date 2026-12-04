// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <Limits.h>

/// <summary>
/// Owns raw Legion table sessions for initialized driver file handles.
/// </summary>
namespace LenovoLegionEcAccess
{
    /// <summary>
    /// Validates and executes a raw Legion register or table request.
    /// </summary>
    /// <param name="fileObject">The initialized caller's file object.</param>
    /// <param name="buffer">The buffered input and output packet.</param>
    /// <param name="inputLength">The input buffer length.</param>
    /// <param name="outputLength">The output buffer capacity.</param>
    /// <param name="information">Receives the successful output byte count.</param>
    /// <returns>The request status.</returns>
    NTSTATUS HandleControl(
        PFILE_OBJECT fileObject,
        void* buffer,
        uint32 inputLength,
        uint32 outputLength,
        uint64& information);

    /// <summary>
    /// Attempts to restore tables owned by a closing file and clears its owner pointer.
    /// </summary>
    /// <param name="fileObject">The closing driver file object.</param>
    void CleanupSession(PFILE_OBJECT fileObject);

    /// <summary>
    /// Attempts to restore any remaining modified Legion target tables.
    /// </summary>
    void Cleanup();
}
