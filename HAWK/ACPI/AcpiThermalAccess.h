// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <Core.h>

/// <summary>
/// Reads ACPI thermal-zone temperatures through their kernel device stacks.
/// </summary>
class AcpiThermalAccess
{
public:
    /// <summary>
    /// Validates a thermal-zone interface path and returns its temperature in tenths of a kelvin.
    /// </summary>
    /// <param name="irp">The request whose caller access rights are validated.</param>
    /// <param name="buffer">The shared buffered-I/O input and output allocation.</param>
    /// <param name="inputLength">The UTF-16 device-path length in bytes, including its terminator.</param>
    /// <param name="outputLength">The output capacity in bytes.</param>
    /// <param name="information">Receives the number of output bytes written.</param>
    /// <returns>An NTSTATUS code describing the read result.</returns>
    static NTSTATUS HandleTemperatureReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);
};
