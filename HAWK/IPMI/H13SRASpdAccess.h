// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <Limits.h>

namespace H13SRASpdAccess
{
    /// <summary>
    /// Validates the SPD request and verifies the SMBIOS board identity.
    /// Reads one SPD page through KCS.
    /// </summary>
    /// <param name="buffer">The shared input/output packet with a slot index and page number.</param>
    /// <param name="inputLength">The available input size.</param>
    /// <param name="outputLength">The available output size.</param>
    /// <param name="information">Receives the returned packet size.</param>
    /// <returns>The native status of the validation or read.</returns>
    NTSTATUS HandleRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Reads an allowlisted SPD hub thermal register through the H13SRA-TF BMC.
    /// </summary>
    /// <param name="buffer">The shared input/output packet with a slot index and register address.</param>
    /// <param name="inputLength">The available input size.</param>
    /// <param name="outputLength">The available output size.</param>
    /// <param name="information">Receives the returned packet size.</param>
    /// <returns>The native status of the validation or read.</returns>
    NTSTATUS HandleThermalRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);
}
