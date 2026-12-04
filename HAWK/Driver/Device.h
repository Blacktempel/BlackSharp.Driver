// SPDX-License-Identifier: MPL-2.0

#pragma once

#if !defined(_AMD64_) && !defined(_X86_) && !defined(_ARM64_) && !defined(_ARM_)
    #if defined(_M_AMD64) || defined(_M_X64)
        /// <summary>
        /// Selects the WDK AMD64 declarations when the compiler reports an x64 target.
        /// </summary>
        #define _AMD64_
    #elif defined(_M_IX86)
        /// <summary>
        /// Selects the WDK x86 declarations when the compiler reports a 32-bit x86 target.
        /// </summary>
        #define _X86_
    #elif defined(_M_ARM64)
        /// <summary>
        /// Selects the WDK ARM64 declarations when the compiler reports an ARM64 target.
        /// </summary>
        #define _ARM64_
    #elif defined(_M_ARM)
        /// <summary>
        /// Selects the WDK ARM declarations when the compiler reports a 32-bit ARM target.
        /// </summary>
        #define _ARM_
    #endif
#endif

#ifndef WINDOWS_IGNORE_PACKING_MISMATCH
    /// <summary>
    /// Suppresses Windows header packing diagnostics around the WDM declarations.
    /// </summary>
    #define WINDOWS_IGNORE_PACKING_MISMATCH
#endif

#include <ntddk.h>

#include <Core.h>
#include <IOCTL.h>
#include <Driver/DriverVersion.h>

namespace PciConfiguration
{
    /// <summary>
    /// Largest PCI bus number representable by the packed address format.
    /// </summary>
    constexpr uint32 MaximumBusNumber = 255;

    /// <summary>
    /// Number of PCI device slots on each bus.
    /// </summary>
    constexpr uint32 DeviceCount      = 32;

    /// <summary>
    /// Number of PCI functions in each device slot.
    /// </summary>
    constexpr uint32 FunctionCount    = 8;

    /// <summary>
    /// Mask selecting the bus field in a packed PCI address.
    /// </summary>
    constexpr uint32 BusNumberMask      = MaximumBusNumber;

    /// <summary>
    /// Mask selecting the device field in a packed PCI address.
    /// </summary>
    constexpr uint32 DeviceNumberMask   = DeviceCount - 1;

    /// <summary>
    /// Mask selecting the function field in a packed PCI address.
    /// </summary>
    constexpr uint32 FunctionNumberMask = FunctionCount - 1;

    /// <summary>
    /// Bit position of the bus field in a packed PCI address.
    /// </summary>
    constexpr uint32 BusNumberShift     = 8;

    /// <summary>
    /// Bit position of the device field in a packed PCI address.
    /// </summary>
    constexpr uint32 DeviceNumberShift  = 3;

    /// <summary>
    /// PCI configuration offset of the vendor identifier.
    /// </summary>
    constexpr uint32 VendorIDOffset   = 0x00;

    /// <summary>
    /// PCI configuration offset of the device identifier.
    /// </summary>
    constexpr uint32 DeviceIDOffset   = 0x02;

    /// <summary>
    /// PCI configuration offset of the header-type byte.
    /// </summary>
    constexpr uint32 HeaderTypeOffset = 0x0E;
}

/// <summary>
/// Stores a validated I/O-port number and one width-specific value for a raw write.
/// </summary>
struct WriteIoPortInput
{
    /// <summary>
    /// Initializes a new <c>WriteIoPortInput</c> instance.
    /// </summary>
    /// <param name="portNumber">The port number used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    explicit WriteIoPortInput(uint32 portNumber, uint8 value)
        : PortNumber(portNumber)
        , Value8(value)
    {
    }

    /// <summary>
    /// Initializes a new <c>WriteIoPortInput</c> instance.
    /// </summary>
    /// <param name="portNumber">The port number used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    explicit WriteIoPortInput(uint32 portNumber, uint16 value)
        : PortNumber(portNumber)
        , Value16(value)
    {
    }

    /// <summary>
    /// Initializes a new <c>WriteIoPortInput</c> instance.
    /// </summary>
    /// <param name="portNumber">The port number used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    explicit WriteIoPortInput(uint32 portNumber, uint32 value)
        : PortNumber(portNumber)
        , Value32(value)
    {
    }

    /// <summary>
    /// First hardware I/O port touched by the write.
    /// </summary>
    uint32 PortNumber;

    /// <summary>
    /// Width-specific representation of the value to write.
    /// </summary>
    union
    {
        /// <summary>
        /// Eight-bit write value.
        /// </summary>
        uint8  Value8;

        /// <summary>
        /// Sixteen-bit write value.
        /// </summary>
        uint16 Value16;

        /// <summary>
        /// Thirty-two-bit write value.
        /// </summary>
        uint32 Value32;
    };
};

/// <summary>
/// Packs a PCI bus, device and function tuple into the address format used by the driver.
/// </summary>
/// <remarks>
/// Bus number, device number and function number to PCI device address.
/// </remarks>
/// <param name="bus">The bus used by the operation.</param>
/// <param name="device">The device used by the operation.</param>
/// <param name="function">The function used by the operation.</param>
/// <returns>The value produced by PCI bus dev func.</returns>
constexpr uint32 PciBusDevFunc(uint32 bus, uint32 device, uint32 function)
{
    using namespace PciConfiguration;

    return ((bus & BusNumberMask) << BusNumberShift)
         | ((device & DeviceNumberMask) << DeviceNumberShift)
         | (function & FunctionNumberMask);
}

/// <summary>
/// Extracts the PCI bus number from a packed driver PCI address.
/// </summary>
/// <remarks>
/// PCI device address to component functions.
/// </remarks>
/// <param name="address">The address used by the operation.</param>
/// <returns>The value produced by PCI get bus.</returns>
constexpr uint32 PciGetBus(uint32 address)
{
    using namespace PciConfiguration;

    return (address >> BusNumberShift) & BusNumberMask;
}

/// <summary>
/// Extracts the PCI device number from a packed driver PCI address.
/// </summary>
/// <param name="address">The address used by the operation.</param>
/// <returns>The value produced by PCI get dev.</returns>
constexpr uint32 PciGetDev(uint32 address)
{
    using namespace PciConfiguration;

    return (address >> DeviceNumberShift) & DeviceNumberMask;
}

/// <summary>
/// Extracts the PCI function number from a packed driver PCI address.
/// </summary>
/// <param name="address">The address used by the operation.</param>
/// <returns>The value produced by PCI get func.</returns>
constexpr uint32 PciGetFunc(uint32 address)
{
    using namespace PciConfiguration;

    return address & FunctionNumberMask;
}

/// <summary>
/// Implements HAWK control-device dispatch, IOCTL validation, and primitive PCI/MMIO/I/O-port access.
/// </summary>
class Device
{
public:
    /// <summary>
    /// Completes a create request for the control device.
    /// </summary>
    /// <param name="device">The device used by the operation.</param>
    /// <param name="irp">The irp used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    _Dispatch_type_(IRP_MJ_CREATE)
    _Function_class_(DRIVER_DISPATCH)
    _IRQL_requires_(PASSIVE_LEVEL)
    static NTSTATUS DispatchCreate(_In_ PDEVICE_OBJECT device, _Inout_ PIRP irp);

    /// <summary>
    /// Completes a close request for the control device.
    /// </summary>
    /// <param name="device">The device used by the operation.</param>
    /// <param name="irp">The irp used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    _Dispatch_type_(IRP_MJ_CLOSE)
    _Function_class_(DRIVER_DISPATCH)
    _IRQL_requires_(PASSIVE_LEVEL)
    static NTSTATUS DispatchClose(_In_ PDEVICE_OBJECT device, _Inout_ PIRP irp);

    /// <summary>
    /// Releases the file object's session resources through the driver lifecycle.
    /// </summary>
    /// <param name="device">The device used by the operation.</param>
    /// <param name="irp">The irp used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    _Dispatch_type_(IRP_MJ_CLEANUP)
    _Function_class_(DRIVER_DISPATCH)
    _IRQL_requires_(PASSIVE_LEVEL)
    static NTSTATUS DispatchCleanup(_In_ PDEVICE_OBJECT device, _Inout_ PIRP irp);

    /// <summary>
    /// Completes an unsupported major function with a stable failure status.
    /// </summary>
    /// <param name="device">The device used by the operation.</param>
    /// <param name="irp">The irp used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    _Function_class_(DRIVER_DISPATCH)
    _IRQL_requires_max_(DISPATCH_LEVEL)
    static NTSTATUS DispatchUnsupported(_In_ PDEVICE_OBJECT device, _Inout_ PIRP irp);

    /// <summary>
    /// Validates and routes device-control requests to the appropriate hardware subsystem.
    /// </summary>
    /// <param name="device">The device used by the operation.</param>
    /// <param name="irp">The irp used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    _Dispatch_type_(IRP_MJ_DEVICE_CONTROL)
    _Function_class_(DRIVER_DISPATCH)
    _IRQL_requires_max_(DISPATCH_LEVEL)
    static NTSTATUS DispatchIoctl(_In_ PDEVICE_OBJECT device, _Inout_ PIRP irp);

    /// <summary>
    /// Reads the requested PCI configuration-space bytes through the Windows HAL and checks the returned byte count.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS PciConfigRead(ULONG pciAddress, ULONG offset, void* data, uint32 length);

    /// <summary>
    /// Writes the requested PCI configuration-space bytes through the Windows HAL and checks the accepted byte count.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS PciConfigWrite(ULONG pciAddress, ULONG offset, void* data, uint32 length);

    /// <summary>
    /// Reads one signed 8-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigInt8 (ULONG pciAddress, ULONG offset, INT8 & value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one signed 16-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigInt16(ULONG pciAddress, ULONG offset, INT16& value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one signed 32-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigInt32(ULONG pciAddress, ULONG offset, INT32& value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one signed 64-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigInt64(ULONG pciAddress, ULONG offset, INT64& value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one unsigned 8-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigUInt8 (ULONG pciAddress, ULONG offset, UINT8 & value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one unsigned 16-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigUInt16(ULONG pciAddress, ULONG offset, UINT16& value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one unsigned 32-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigUInt32(ULONG pciAddress, ULONG offset, UINT32& value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one unsigned 64-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadPciConfigUInt64(ULONG pciAddress, ULONG offset, UINT64& value) { return PciConfigRead(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one signed 8-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigInt8 (ULONG pciAddress, ULONG offset, INT8  value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one signed 16-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigInt16(ULONG pciAddress, ULONG offset, INT16 value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one signed 32-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigInt32(ULONG pciAddress, ULONG offset, INT32 value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one signed 64-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigInt64(ULONG pciAddress, ULONG offset, INT64 value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one unsigned 8-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigUInt8 (ULONG pciAddress, ULONG offset, UINT8  value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one unsigned 16-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigUInt16(ULONG pciAddress, ULONG offset, UINT16 value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one unsigned 32-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigUInt32(ULONG pciAddress, ULONG offset, UINT32 value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Writes one unsigned 64-bit PCI configuration value.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="offset">The offset used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WritePciConfigUInt64(ULONG pciAddress, ULONG offset, UINT64 value) { return PciConfigWrite(pciAddress, offset, &value, sizeof(value)); }

    /// <summary>
    /// Reads one validated byte, word or dword directly from an x86 I/O port.
    /// </summary>
    /// <param name="inBuffer">The in buffer used by the operation.</param>
    /// <param name="inBufferSize">The in buffer size used by the operation.</param>
    /// <param name="outBuffer">The out buffer used by the operation.</param>
    /// <param name="outBufferSize">The out buffer size used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ReadIoPort(void* inBuffer, uint32 inBufferSize, void* outBuffer, uint32 outBufferSize);

    /// <summary>
    /// Writes one validated byte, word or dword directly to an x86 I/O port.
    /// </summary>
    /// <param name="inBuffer">The in buffer used by the operation.</param>
    /// <param name="inBufferSize">The in buffer size used by the operation.</param>
    /// <param name="outBuffer">The out buffer used by the operation.</param>
    /// <param name="outBufferSize">The out buffer size used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS WriteIoPort(void* inBuffer, uint32 inBufferSize, void* outBuffer, uint32 outBufferSize);

    /// <summary>
    /// Maps and accesses one policy-approved physical MMIO register.
    /// </summary>
    /// <remarks>
    /// Callers must validate the physical address and operation before invoking this primitive.
    /// </remarks>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS AccessPhysicalMemory(HAWKHardwareAccessPacket& packet);

    /// <summary>
    /// Executes one allowlisted Dell firmware SMI transaction on logical processor zero.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ExecuteSmiCall(HAWKHardwareAccessPacket& packet);

    /// <summary>
    /// Reads one unsigned byte from an allowlisted I/O port.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadIoPortUInt8 (uint16 port, uint8 & value) { uint32 portNumber = port; return ReadIoPort(&portNumber, sizeof(portNumber), &value, sizeof(value)); }

    /// <summary>
    /// Reads one unsigned word from an allowlisted I/O port.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadIoPortUInt16(uint16 port, uint16& value) { uint32 portNumber = port; return ReadIoPort(&portNumber, sizeof(portNumber), &value, sizeof(value)); }

    /// <summary>
    /// Reads one unsigned dword from an allowlisted I/O port.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS ReadIoPortUInt32(uint16 port, uint32& value) { uint32 portNumber = port; return ReadIoPort(&portNumber, sizeof(portNumber), &value, sizeof(value)); }

    /// <summary>
    /// Writes one unsigned byte to an allowlisted I/O port.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WriteIoPortUInt8 (uint16 port, uint8  value) { auto input = WriteIoPortInput(port, value); return WriteIoPort(&input, sizeof(input), &value, sizeof(value)); }

    /// <summary>
    /// Writes one unsigned word to an allowlisted I/O port.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WriteIoPortUInt16(uint16 port, uint16 value) { auto input = WriteIoPortInput(port, value); return WriteIoPort(&input, sizeof(input), &value, sizeof(value)); }

    /// <summary>
    /// Writes one unsigned dword to an allowlisted I/O port.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    FORCEINLINE static NTSTATUS WriteIoPortUInt32(uint16 port, uint32 value) { auto input = WriteIoPortInput(port, value); return WriteIoPort(&input, sizeof(input), &value, sizeof(value)); }

    /// <summary>
    /// Finds the indexed PCI function with the requested vendor and device identifiers.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="vendorID">The vendor ID used by the operation.</param>
    /// <param name="deviceID">The device ID used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS FindPciDeviceByID(uint32& pciAddress, uint16 vendorID, uint16 deviceID, uint8 index = 0);

    /// <summary>
    /// Finds the indexed PCI function with the requested class-code tuple.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="baseClass">The base class used by the operation.</param>
    /// <param name="subClass">The sub class used by the operation.</param>
    /// <param name="programIf">The program if used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS FindPciDeviceByClass(uint32& pciAddress, uint8 baseClass, uint8 subClass, uint8 programIf, uint8 index);

private:
    /// <summary>
    /// Validates and executes one SMBus read transaction.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleSmbGetIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Returns a snapshot of detected SMBus controller identities.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleSmbIdentifyIoctl(void* buffer, uint32 outputLength, uint64& information, bool includeCandidates = false);

    /// <summary>
    /// Validates policy and executes one SMBus write transaction.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleSmbSetIoctl(PIRP irp, void* buffer, uint32 inputLength, uint64& information);

    /// <summary>
    /// Validates and routes an allowlisted embedded-controller command.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleEmbeddedControllerCommandIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Rediscovers supported mainboard chips and returns their generation-tagged snapshot.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMainboardChipDetectIoctl(PIRP irp, void* buffer, uint32 outputLength, uint64& information);

    /// <summary>
    /// Returns the cached generation-tagged mainboard-chip snapshot.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMainboardChipIdentifyIoctl(PIRP irp, void* buffer, uint32 outputLength, uint64& information);

    /// <summary>
    /// Validates and executes one mainboard-chip configuration or runtime register access.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMainboardChipRegisterAccessIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Reads one allowlisted configuration register from a validated mainboard chip.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMainboardChipConfigurationReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Acquires or releases an owned mainboard-chip configuration-mode session.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMainboardChipConfigurationControlIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Registers a validated mainboard-chip runtime transport discovered by user mode.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMainboardChipRegisterTransportIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Applies central policy and dispatches one low-level hardware-access operation.
    /// </summary>
    /// <param name="irp">The irp used by the operation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleHAWKHardwareAccessIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the I/O port hardware access I/O control request.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleIoPortHardwareAccess(HAWKHardwareAccessPacket& packet);

    /// <summary>
    /// Handles the indexed I/O port hardware access I/O control request.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleIndexedIoPortHardwareAccess(HAWKHardwareAccessPacket& packet);
};
