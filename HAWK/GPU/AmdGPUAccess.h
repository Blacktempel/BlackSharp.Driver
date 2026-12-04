// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <Core.h>
#include <IOCTL.h>

/// <summary>
/// Validates AMD display adapters and reads thermal telemetry through their PCI BARs.
/// </summary>
class AmdGPUAccess
{
public:
    /// <summary>
    /// Initializes serialization for AMD SMU mailbox and aperture access.
    /// </summary>
    static void Initialize();

    /// <summary>
    /// Validates and handles an AMD GPU memory-temperature request from user mode.
    /// </summary>
    /// <param name="irp">The request whose caller access rights are validated.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMemoryTemperatureReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Validates and handles a Cedar GPU telemetry request.
    /// </summary>
    /// <param name="irp">The request that supplies the caller's access rights.</param>
    /// <param name="buffer">The buffered request and response packet.</param>
    /// <param name="inputLength">The request capacity in bytes.</param>
    /// <param name="outputLength">The response capacity in bytes.</param>
    /// <param name="information">Receives the number of bytes returned.</param>
    /// <returns>The request's NTSTATUS result.</returns>
    static NTSTATUS HandleCedarTelemetryReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

private:
    /// <summary>
    /// Serializes complete SMU mailbox and aperture transactions across callers.
    /// </summary>
    static KMUTEX s_accessMutex;

    /// <summary>
    /// Reads and decodes a 32-bit or 64-bit memory BAR from PCI configuration space.
    /// </summary>
    /// <param name="pciAddress">The packed bus/device/function address of the validated adapter.</param>
    /// <param name="offset">The PCI configuration offset of the BAR's low dword.</param>
    /// <param name="address">Receives the decoded physical memory address.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ReadBarAddress(uint32 pciAddress, uint32 offset, uint64& address);

    /// <summary>
    /// Checks the AMD vendor, the requested device family, PCI display class and enabled memory decoding.
    /// </summary>
    /// <param name="pciAddress">The packed bus/device/function address.</param>
    /// <param name="cedar">Whether to require the Cedar layout instead of a supported SMU layout.</param>
    /// <param name="deviceID">Receives the PCI device identifier.</param>
    /// <returns>The adapter validation status.</returns>
    static NTSTATUS ValidateGpuIdentity(uint32 pciAddress, bool cedar, uint16& deviceID);

    /// <summary>
    /// Validates the target as a supported AMD display adapter with memory decoding and resolves both required BARs.
    /// </summary>
    /// <param name="pciAddress">The packed bus/device/function address supplied by the validated request.</param>
    /// <param name="deviceID">Receives the supported AMD device identifier.</param>
    /// <param name="vramBar">Receives the physical VRAM aperture base.</param>
    /// <param name="registerBar">Receives the physical adapter-register base.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ResolveGpu(uint32 pciAddress, uint16& deviceID, uint64& vramBar, uint64& registerBar);

    /// <summary>
    /// Sends one SMU mailbox command, waits for completion, and returns the firmware argument value.
    /// </summary>
    /// <param name="mailboxMapping">The mapped register-BAR window containing both SMU mailboxes.</param>
    /// <param name="alternateMailbox">Whether to use the alternate mailbox register triplet.</param>
    /// <param name="message">The firmware message identifier written as the command doorbell.</param>
    /// <param name="hasArgument">Whether <paramref name="argument"/> supplies command input.</param>
    /// <param name="argument">Supplies an optional argument and receives the firmware result argument.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS SendMessage(void* mailboxMapping, bool alternateMailbox, uint32 message, bool hasArgument, uint32& argument);

    /// <summary>
    /// Requests a fresh SMU telemetry table and copies its supported raw memory-temperature fields.
    /// </summary>
    /// <param name="pciAddress">The packed bus/device/function address of the requested adapter.</param>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ReadMemoryTemperatures(uint32 pciAddress, AmdGpuMemoryTemperaturePacket& packet);

    /// <summary>
    /// Maps the Cedar BAR2 telemetry window read-only and returns decoded measurements.
    /// </summary>
    /// <param name="pciAddress">The packed bus/device/function address.</param>
    /// <param name="packet">Receives the readings that decoded successfully.</param>
    /// <returns>The validation or mapping status.</returns>
    static NTSTATUS ReadCedarTelemetry(uint32 pciAddress, AmdCedarGpuTelemetryPacket& packet);
};
