// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <Limits.h>

namespace ChromeOsEcAccess
{
    /// <summary>
    /// Handles a ChromeOS EC memory-map read or temperature-sensor name query.
    /// </summary>
    /// <param name="buffer">The shared input/output packet.</param>
    /// <param name="inputLength">The input packet length.</param>
    /// <param name="outputLength">The output packet capacity.</param>
    /// <param name="information">Receives the number of bytes returned.</param>
    /// <returns>The operation status.</returns>
    NTSTATUS HandleRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);
}
