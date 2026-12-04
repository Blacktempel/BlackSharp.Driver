// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <Core.h>

/// <summary>
/// Reads the single firmware temperature of supported Atlantic-2 network adapters.
/// </summary>
class AquantiaThermalAccess
{
public:
    /// <summary>
    /// Initializes synchronization for cached network-adapter interface names.
    /// </summary>
    static void Initialize();

    /// <summary>
    /// Releases cached network-adapter interface names during driver unload.
    /// </summary>
    static void Cleanup();

    /// <summary>
    /// Validates and completes an indexed, read-only network thermal request.
    /// </summary>
    /// <param name="irp">The request whose read permission is validated.</param>
    /// <param name="buffer">The shared input and output packet.</param>
    /// <param name="inputLength">The input packet size.</param>
    /// <param name="outputLength">The output packet capacity.</param>
    /// <param name="information">Receives the returned byte count.</param>
    /// <returns>The completed NTSTATUS value.</returns>
    static NTSTATUS HandleTemperatureReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);
};
