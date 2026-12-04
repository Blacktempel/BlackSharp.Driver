// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <Core.h>

#include <GPU/NvidiaGpuMemoryTemperature.h>
#include <GPU/NvidiaGpuHardware.h>

/// <summary>
/// Tracks NVIDIA display adapters and exposes validated thermal, memory-temperature, and allowlisted I2C reads.
/// </summary>
class NvidiaGPUAccess
{
public:
    /// <summary>
    /// Initializes adapter-context storage and synchronization used by NVIDIA monitoring sessions.
    /// </summary>
    /// <param name="driverObject">The owning driver used to register display-interface notifications.</param>
    /// <param name="controlDeviceObject">The control device used to register display-power notifications.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    _IRQL_requires_(PASSIVE_LEVEL)
    static NTSTATUS Initialize(_In_ PDRIVER_OBJECT driverObject, _In_ PDEVICE_OBJECT controlDeviceObject);

    /// <summary>
    /// Stops monitoring, drains active readers, releases mappings, and destroys all adapter contexts.
    /// </summary>
    static void Cleanup();

    /// <summary>
    /// Opens a client session and starts display monitoring for the first active session.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    _IRQL_requires_(PASSIVE_LEVEL)
    static NTSTATUS OpenSession();

    /// <summary>
    /// Closes a client session and stops display monitoring after the final session.
    /// </summary>
    _IRQL_requires_(PASSIVE_LEVEL)
    static void CloseSession();

    /// <summary>
    /// Validates and handles a request for the six supported GPU thermal registers.
    /// </summary>
    /// <param name="irp">The request whose caller access rights are validated.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleThermalRegisterReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Validates and handles an allowlisted bit-banged I2C register read through BAR0.
    /// </summary>
    /// <param name="irp">The request whose caller access rights are validated.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleI2CReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Validates and handles a request for supported NVIDIA memory-temperature sensors.
    /// </summary>
    /// <param name="irp">The request whose caller access rights are validated.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS HandleMemoryTemperatureReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

private:
    /// <summary>
    /// Stores one discovered NVIDIA adapter identity, translated BAR resource, mappings, and per-adapter locks.
    /// </summary>
    struct DeviceContext;

    /// <summary>
    /// Handles display-interface arrival and removal notifications.
    /// </summary>
    static DRIVER_NOTIFICATION_CALLBACK_ROUTINE DisplayInterfaceChanged;

    /// <summary>
    /// Invalidates adapter mappings when the console display power state changes.
    /// </summary>
    static POWER_SETTING_CALLBACK               DisplayPowerChanged;

    /// <summary>
    /// Registers display notifications and publishes monitoring as active while the session mutex is held.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS StartMonitoringLocked();

    /// <summary>
    /// Unregisters notifications, drains borrowers, and clears contexts while the session mutex is held.
    /// </summary>
    static void StopMonitoringLocked();

    /// <summary>
    /// Prevents new context borrowers and waits for existing rundown-protected accesses to finish.
    /// </summary>
    static void DrainAccessesLocked();

    /// <summary>
    /// Reinitializes rundown protection before a new monitoring generation is published.
    /// </summary>
    static void ReactivateAccessesLocked();

    /// <summary>
    /// Releases all retained BAR mappings while preserving discovered adapter identities.
    /// </summary>
    static void InvalidateMappingsLocked();

    /// <summary>
    /// Clears every fixed adapter-context slot and releases its owned resources.
    /// </summary>
    static void ClearAllDeviceContextsLocked();

    /// <summary>
    /// Releases mappings and identity storage owned by one adapter context.
    /// </summary>
    /// <param name="context">The context to reset.</param>
    static void ClearDeviceContextLocked(DeviceContext& context);

    /// <summary>
    /// Removes the adapter context matching a display-interface symbolic link.
    /// </summary>
    /// <param name="symbolicLinkName">The removed display-interface symbolic link.</param>
    static void RemoveDeviceContextLocked(const UNICODE_STRING& symbolicLinkName);

    /// <summary>
    /// Serializes and refreshes adapter contexts from all currently present display interfaces.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS RefreshDeviceContexts();

    /// <summary>
    /// Enumerates current display interfaces and reconciles the fixed context table.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS RefreshDeviceContextsLocked();

    /// <summary>
    /// Resolves one display interface to its PCI identity and translated BAR0 resource, then updates its context.
    /// </summary>
    /// <param name="symbolicLinkName">The display-interface symbolic link to resolve.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS UpdateDeviceContextFromInterfaceLocked(const UNICODE_STRING& symbolicLinkName);

    /// <summary>
    /// Allocates and retrieves one Plug and Play device-registry property.
    /// </summary>
    /// <param name="physicalDeviceObject">The adapter physical device object to query.</param>
    /// <param name="property">The device-registry property identifier.</param>
    /// <param name="buffer">Receives the allocated nonpaged property buffer.</param>
    /// <param name="bufferLength">Receives the property size, in bytes.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS QueryDeviceProperty(PDEVICE_OBJECT physicalDeviceObject, DEVICE_REGISTRY_PROPERTY property, void*& buffer, uint32& bufferLength);

    /// <summary>
    /// Copies a display-interface symbolic link into owned nonpaged storage.
    /// </summary>
    /// <param name="source">The counted Unicode symbolic link to copy.</param>
    /// <param name="destination">Receives the independently owned copy.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool CopySymbolicLinkName(const UNICODE_STRING& source, UNICODE_STRING& destination);

    /// <summary>
    /// Compares two counted display-interface symbolic links case-insensitively.
    /// </summary>
    /// <param name="left">The left used by the operation.</param>
    /// <param name="right">The right used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool EqualSymbolicLinkName(const UNICODE_STRING& left, const UNICODE_STRING& right);

    /// <summary>
    /// Frees an owned symbolic-link buffer and resets the counted string.
    /// </summary>
    /// <param name="symbolicLinkName">The symbolic link name used by the operation.</param>
    static void FreeSymbolicLinkName(UNICODE_STRING& symbolicLinkName);

    /// <summary>
    /// Determines whether the boot chip identifier uses the verified GB20x thermal-register layout.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool IsGB20xChip(uint32 chip);

    /// <summary>
    /// Determines whether the boot chip identifier uses the verified memory-temperature topology.
    /// </summary>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool IsMemoryTemperatureChip(uint32 chip);

    /// <summary>
    /// Decodes the byte length of a 32-bit, 64-bit, or large memory resource descriptor.
    /// </summary>
    /// <param name="descriptor">The descriptor used by the operation.</param>
    /// <returns>The value produced by get memory resource length.</returns>
    static uint64 GetMemoryResourceLength(const CM_PARTIAL_RESOURCE_DESCRIPTOR& descriptor);

    /// <summary>
    /// Finds the memory descriptor corresponding to raw PCI BAR0 in one resource list.
    /// </summary>
    /// <param name="resources">The resources used by the operation.</param>
    /// <param name="resourcesLength">The resources length used by the operation.</param>
    /// <param name="rawBar0">The raw bar0 used by the operation.</param>
    /// <param name="translatedBar0">The translated bar0 used by the operation.</param>
    /// <param name="translatedBar0Length">The translated bar0 length used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool FindMemoryResource(PCM_RESOURCE_LIST resources, uint32 resourcesLength, uint64 rawBar0, PHYSICAL_ADDRESS& translatedBar0, uint64& translatedBar0Length);

    /// <summary>
    /// Correlates raw and translated resource lists to obtain BAR0's system physical address and length.
    /// </summary>
    /// <param name="rawResources">The raw resources used by the operation.</param>
    /// <param name="rawResourcesLength">The raw resources length used by the operation.</param>
    /// <param name="translatedResources">The translated resources used by the operation.</param>
    /// <param name="translatedResourcesLength">The translated resources length used by the operation.</param>
    /// <param name="rawBar0">The raw bar0 used by the operation.</param>
    /// <param name="translatedBar0">The translated bar0 used by the operation.</param>
    /// <param name="translatedBar0Length">The translated bar0 length used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool FindTranslatedBar0Resource(
        PCM_RESOURCE_LIST rawResources,
        uint32 rawResourcesLength,
        PCM_RESOURCE_LIST translatedResources,
        uint32 translatedResourcesLength,
        uint64 rawBar0,
        PHYSICAL_ADDRESS& translatedBar0,
        uint64& translatedBar0Length);

    /// <summary>
    /// Validates the target as an NVIDIA display adapter with memory decoding and reads raw BAR0.
    /// </summary>
    /// <param name="pciAddress">The packed bus/device/function address to validate.</param>
    /// <param name="vendorDevice">Receives the combined vendor/device identifier.</param>
    /// <param name="rawBar0">Receives the decoded bus-relative BAR0 address.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ResolveBar0(uint32 pciAddress, uint32& vendorDevice, uint64& rawBar0);

    /// <summary>
    /// Creates a minimal adapter context from validated PCI BAR0 when no PnP interface context is available.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="vendorDevice">The vendor device used by the operation.</param>
    /// <param name="rawBar0">The raw bar0 used by the operation.</param>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS CreateOnDemandDeviceContextLocked(uint32 pciAddress, uint32 vendorDevice, uint64 rawBar0, DeviceContext*& context);

    /// <summary>
    /// Acquires rundown protection and returns a current context for the requested PCI adapter.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS AcquireDeviceContext(uint32 pciAddress, DeviceContext*& context);

    /// <summary>
    /// Releases rundown protection held for a borrowed adapter context.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    static void ReleaseDeviceContext(DeviceContext* context);

    /// <summary>
    /// Atomically detaches and unmaps every retained BAR view owned by a context.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    static void ReleaseMappings(DeviceContext* context);

    /// <summary>
    /// Reads and caches the PMC boot-chip identifier while the context mapping mutex is held.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <param name="chip">The chip used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ReadBootChipLocked(DeviceContext* context, uint32& chip);

    /// <summary>
    /// Lazily creates and publishes the validated thermal-register BAR0 submapping.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <param name="mapping">The mapping used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS EnsureThermalMapping(DeviceContext* context, void*& mapping);

    /// <summary>
    /// Reads one raw value from each supported thermal channel in a consistent adapter generation.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <param name="rawValues">The raw values used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ReadThermalRegisters(DeviceContext* context, uint32* rawValues);

    /// <summary>
    /// Lazily creates the BAR0 mapping that contains all supported bit-banged I2C routes.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <param name="mapping">The mapping used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS EnsureI2CMappingLocked(DeviceContext* context, void*& mapping);

    /// <summary>
    /// Lazily creates and publishes the validated memory-temperature BAR0 submapping.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <param name="mapping">The mapping used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS EnsureMemoryTemperatureMapping(DeviceContext* context, void*& mapping);

    /// <summary>
    /// Decodes topology, availability masks, and raw memory-temperature registers from BAR0.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <param name="topology">The topology used by the operation.</param>
    /// <param name="temperatures">The temperatures used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ReadMemoryTemperatures(DeviceContext* context, uint32& topology, int32* temperatures);

    /// <summary>
    /// Busy-waits for the short interval required by a bit-banged I2C bus phase.
    /// </summary>
    /// <param name="microseconds">The microseconds used by the operation.</param>
    static void DelayI2C(uint32 microseconds);

    /// <summary>
    /// Releases the I2C clock line and waits for target clock stretching to finish.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <param name="dataLevel">The data level used by the operation.</param>
    /// <param name="timeout">The timeout used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool WaitI2CClock(volatile UCHAR* control, uint8 dataLevel, uint32 timeout);

    /// <summary>
    /// Drives one I2C data bit through a complete low/high/low clock cycle.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <param name="dataLevel">The data level used by the operation.</param>
    /// <param name="timeout">The timeout used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool TransferI2CBit(volatile UCHAR* control, uint8 dataLevel, uint32 timeout);

    /// <summary>
    /// Generates an I2C START condition after verifying that the clock line can be released.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool StartI2C(volatile UCHAR* control);

    /// <summary>
    /// Generates an I2C STOP condition and returns both lines to their released state.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    static void StopI2C(volatile UCHAR* control);

    /// <summary>
    /// Sends one I2C byte most-significant bit first and verifies the target acknowledgement.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool WriteI2CByte(volatile UCHAR* control, uint8 value);

    /// <summary>
    /// Clocks in one target-driven I2C data bit.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool ReadI2CBit(volatile UCHAR* control, uint8& value);

    /// <summary>
    /// Clocks in one I2C byte and sends ACK or final-byte NACK.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <param name="lastByte">The last byte used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool ReadI2CByte(volatile UCHAR* control, bool lastByte, uint8& value);

    /// <summary>
    /// Generates START and transmits an address byte, issuing STOP if the target does not acknowledge.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <param name="address">The address used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool SendI2CAddress(volatile UCHAR* control, uint8 address);

    /// <summary>
    /// Reads one register using an I2C write-address/register/repeated-start/read transaction.
    /// </summary>
    /// <param name="control">The control used by the operation.</param>
    /// <param name="deviceAddress">The device address used by the operation.</param>
    /// <param name="registerAddress">The register address used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool ReadI2CRegister(volatile UCHAR* control, uint8 deviceAddress, uint8 registerAddress, uint8& value);

    /// <summary>
    /// Serializes and executes an allowlisted I2C register read on one adapter route.
    /// </summary>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    /// <param name="route">The route used by the operation.</param>
    /// <param name="deviceAddress">The device address used by the operation.</param>
    /// <param name="registerAddress">The register address used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS ReadI2CRegister(DeviceContext* context, uint8 route, uint8 deviceAddress, uint8 registerAddress, uint8& value);

private:

    /// <summary>
    /// Locates the combined vendor/device identifier in PCI configuration space.
    /// </summary>
    static constexpr uint32 PciVendorIDOffset           = 0x00;

    /// <summary>
    /// Locates the PCI command register.
    /// </summary>
    static constexpr uint32 PciCommandOffset            = 0x04;

    /// <summary>
    /// Indicates that memory-space decoding is enabled in the PCI command register.
    /// </summary>
    static constexpr uint16 PciCommandMemory            = 0x02;

    /// <summary>
    /// Locates the PCI revision and class-code register.
    /// </summary>
    static constexpr uint32 PciClassRevisionOffset      = 0x08;

    /// <summary>
    /// Identifies a display controller by its PCI base class.
    /// </summary>
    static constexpr uint8  PciDisplayBaseClass         = 0x03;

    /// <summary>
    /// Locates BAR0's low dword in PCI configuration space.
    /// </summary>
    static constexpr uint32 PciBar0LowOffset            = 0x10;

    /// <summary>
    /// Locates BAR0's high dword when BAR0 is 64-bit.
    /// </summary>
    static constexpr uint32 PciBar0HighOffset           = 0x14;

    /// <summary>
    /// Indicates that a PCI BAR describes I/O-port space.
    /// </summary>
    static constexpr uint32 PciBarIoSpace               = 0x01;

    /// <summary>
    /// Selects the memory-BAR address-width bits.
    /// </summary>
    static constexpr uint32 PciBarTypeMask              = 0x06;

    /// <summary>
    /// Identifies a 32-bit memory BAR.
    /// </summary>
    static constexpr uint32 PciBarType32                = 0x00;

    /// <summary>
    /// Identifies a 64-bit memory BAR.
    /// </summary>
    static constexpr uint32 PciBarType64                = 0x04;

    /// <summary>
    /// Maximum number of simultaneously tracked NVIDIA display adapters.
    /// </summary>
    static constexpr uint32 NvidiaDeviceContextCapacity = 8;

    /// <summary>
    /// BAR0 offset of the memory-temperature register window.
    /// </summary>
    static constexpr uint32 NvidiaMemoryTemperatureMmioBase    = NvidiaGpuMemoryTemperature::MmioBase;

    /// <summary>
    /// Number of bytes mapped for memory-temperature topology and group registers.
    /// </summary>
    static constexpr uint32 NvidiaMemoryTemperatureMmioSize    = NvidiaGpuMemoryTemperature::MmioSize;

    /// <summary>
    /// Maximum number of logical memory-temperature results returned to user mode.
    /// </summary>
    static constexpr uint32 NvidiaMemoryTemperatureSensorCount = NvidiaGpuMemoryTemperature::SensorCount;

    /// <summary>
    /// Minimum translated BAR0 length needed to reach the basic thermal register block.
    /// </summary>
    static constexpr uint64 NvidiaRequiredBar0Length    = static_cast<uint64>(NvidiaGpuHardware::NvidiaThermalMmioBase)
                                                        + NvidiaGpuHardware::NvidiaThermalMmioSize;

    /// <summary>
    /// Driver object retained while display-interface notifications may be registered.
    /// </summary>
    static PDRIVER_OBJECT s_driverObject;

    /// <summary>
    /// Control device retained while display-power notifications may be registered.
    /// </summary>
    static PDEVICE_OBJECT s_controlDeviceObject;

    /// <summary>
    /// Serializes session reference counting and notification registration.
    /// </summary>
    static KMUTEX         s_sessionMutex;

    /// <summary>
    /// Serializes rundown transitions and context invalidation between monitoring generations.
    /// </summary>
    static KMUTEX         s_lifecycleMutex;

    /// <summary>
    /// Protects additions, removals, and identity changes in the fixed context table.
    /// </summary>
    static KMUTEX         s_contextTableMutex;

    /// <summary>
    /// Keeps adapter contexts alive while an IOCTL path borrows them.
    /// </summary>
    static EX_RUNDOWN_REF s_accessRundown;

    /// <summary>
    /// Fixed-capacity nonpaged array of tracked adapter contexts.
    /// </summary>
    static DeviceContext* s_deviceContexts;

    /// <summary>
    /// Registration cookie for display-interface arrival and removal callbacks.
    /// </summary>
    static PVOID          s_displayInterfaceNotification;

    /// <summary>
    /// Registration cookie for console-display power callbacks.
    /// </summary>
    static PVOID          s_displayPowerNotification;

    /// <summary>
    /// Atomically published flag indicating that global NVIDIA state is initialized.
    /// </summary>
    static volatile LONG  s_initialized;

    /// <summary>
    /// Atomically published flag permitting callbacks and IOCTL paths to use contexts.
    /// </summary>
    static volatile LONG  s_monitoringActive;

    /// <summary>
    /// Number of open control-device sessions that require NVIDIA monitoring.
    /// </summary>
    static uint32         s_sessionCount;

    /// <summary>
    /// Monotonic display-resource generation used to invalidate stale mappings.
    /// </summary>
    static uint64         s_generation;

    /// <summary>
    /// Whether rundown protection has been drained and requires reinitialization before reuse.
    /// </summary>
    static bool           s_rundownDrained;
};
