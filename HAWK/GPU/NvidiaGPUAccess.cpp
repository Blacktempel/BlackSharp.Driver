// SPDX-License-Identifier: MPL-2.0

#include <ntifs.h>

#include <GPU/NvidiaGPUAccess.h>

#include <AccessPolicy.h>
#include <Device.h>
#include <IOCTL.h>

using namespace PciConfiguration;
using namespace NvidiaGpuHardware;

namespace
{
    /// <summary>
    /// Identifies WDDM display-adapter device interfaces used for adapter discovery.
    /// </summary>
    /// <remarks>
    /// GUID_DISPLAY_DEVICE_ARRIVAL identifies WDDM adapter devices. Do not use
    /// GUID_DEVINTERFACE_DISPLAY_ADAPTER here; that interface represents views.
    /// </remarks>
    constexpr GUID DisplayDeviceArrivalInterfaceGuid =
    {
        0x1CA05180,
        0xA699,
        0x450A,
        { 0x9A, 0x0C, 0xDE, 0x4F, 0xBE, 0x3D, 0xDD, 0x89 }
    };

    /// <summary>
    /// Identifies console-display power-state notifications that can invalidate BAR translations.
    /// </summary>
    constexpr GUID ConsoleDisplayStateGuid =
    {
        0x6FE69556,
        0x704A,
        0x47A0,
        { 0x8F, 0x24, 0xC2, 0x8D, 0x93, 0x6F, 0xDA, 0x47 }
    };

    /// <summary>
    /// Identifies a Plug and Play device-interface arrival notification.
    /// </summary>
    constexpr GUID DeviceInterfaceArrivalGuid =
    {
        0xCB3A4004,
        0x46F0,
        0x11D0,
        { 0xB0, 0x8F, 0x00, 0x60, 0x97, 0x13, 0x05, 0x3F }
    };

    /// <summary>
    /// Identifies a Plug and Play device-interface removal notification.
    /// </summary>
    constexpr GUID DeviceInterfaceRemovalGuid =
    {
        0xCB3A4005,
        0x46F0,
        0x11D0,
        { 0xB0, 0x8F, 0x00, 0x60, 0x97, 0x13, 0x05, 0x3F }
    };

    /// <summary>
    /// Tags temporary Plug and Play resource-property allocations.
    /// </summary>
    constexpr ULONG NvidiaResourcePoolTag     = 'rGNH';

    /// <summary>
    /// Tags owned display-interface symbolic-link copies.
    /// </summary>
    constexpr ULONG NvidiaSymbolicLinkPoolTag = 'lGNH';

    /// <summary>
    /// Compares two GUID values field by field.
    /// </summary>
    /// <param name="left">The left used by the operation.</param>
    /// <param name="right">The right used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool EqualGuid(const GUID& left, const GUID& right)
    {
        return RtlEqualMemory(&left, &right, sizeof(GUID)) != FALSE;
    }

    /// <summary>
    /// Acquires a passive-level mutex protecting NVIDIA global lifecycle state.
    /// </summary>
    /// <param name="mutex">The mutex used by the operation.</param>
    void AcquireMutex(KMUTEX& mutex)
    {
        // Lifecycle operations are short and non-cancelable, so wait until the mutex becomes available.
        const auto status = KeWaitForSingleObject(&mutex, Executive, KernelMode, FALSE, nullptr);

        NT_ASSERT(NT_SUCCESS(status));
        UNREFERENCED_PARAMETER(status);
    }

    /// <summary>
    /// Releases a previously acquired NVIDIA lifecycle mutex.
    /// </summary>
    /// <param name="mutex">The mutex used by the operation.</param>
    void ReleaseMutex(KMUTEX& mutex)
    {
        // Do not immediately reschedule solely because another waiter became ready.
        KeReleaseMutex(&mutex, FALSE);
    }
}

/// <summary>
/// Stores one adapter's PnP identity, translated BAR0 resource, cached chip family, mappings, and transaction locks.
/// </summary>
struct NvidiaGPUAccess::DeviceContext
{
    /// <summary>
    /// Whether this table slot currently describes a usable adapter.
    /// </summary>
    bool             Present;

    /// <summary>
    /// Owned display-interface symbolic link used to correlate removal notifications.
    /// </summary>
    UNICODE_STRING   SymbolicLinkName;

    /// <summary>
    /// Packed bus/device/function address used for PCI identity validation.
    /// </summary>
    uint32           PciAddress;

    /// <summary>
    /// Combined PCI vendor/device identifier captured during validation.
    /// </summary>
    uint32           VendorDevice;

    /// <summary>
    /// Bus-relative BAR0 address read from PCI configuration space.
    /// </summary>
    uint64           RawBar0;

    /// <summary>
    /// System-translated BAR0 physical address obtained from Plug and Play resources.
    /// </summary>
    PHYSICAL_ADDRESS Bar0;

    /// <summary>
    /// Byte length of the translated BAR0 allocation.
    /// </summary>
    uint64           Bar0Length;

    /// <summary>
    /// Display-resource generation in which this context was resolved.
    /// </summary>
    uint64           Generation;

    /// <summary>
    /// Serializes BAR mappings at PASSIVE_LEVEL for boot-chip reads.
    /// </summary>
    KMUTEX           MappingMutex;

    /// <summary>
    /// Serializes I2C transactions at PASSIVE_LEVEL before lazy BAR mapping.
    /// </summary>
    KMUTEX           I2CTransactionMutex;

    /// <summary>
    /// Atomically published thermal-channel BAR0 submapping.
    /// </summary>
    PVOID volatile   ThermalMapping;

    /// <summary>
    /// Atomically published BAR0 prefix mapping used for I2C routes.
    /// </summary>
    PVOID volatile   I2CMapping;

    /// <summary>
    /// Atomically published memory-temperature BAR0 submapping.
    /// </summary>
    PVOID volatile   MemoryTemperatureMapping;

    /// <summary>
    /// Whether <see cref="Chip"/> contains a cached PMC_BOOT_0 chip identifier.
    /// </summary>
    bool             ChipKnown;

    /// <summary>
    /// Cached NVIDIA chip identifier extracted from PMC_BOOT_0.
    /// </summary>
    uint32           Chip;
};

/// <inheritdoc/>
PDRIVER_OBJECT                  NvidiaGPUAccess::s_driverObject                 = nullptr;

/// <inheritdoc/>
PDEVICE_OBJECT                  NvidiaGPUAccess::s_controlDeviceObject          = nullptr;

/// <inheritdoc/>
KMUTEX                          NvidiaGPUAccess::s_sessionMutex;

/// <inheritdoc/>
KMUTEX                          NvidiaGPUAccess::s_lifecycleMutex;

/// <inheritdoc/>
KMUTEX                          NvidiaGPUAccess::s_contextTableMutex;

/// <inheritdoc/>
EX_RUNDOWN_REF                  NvidiaGPUAccess::s_accessRundown;

/// <inheritdoc/>
NvidiaGPUAccess::DeviceContext* NvidiaGPUAccess::s_deviceContexts               = nullptr;

/// <inheritdoc/>
PVOID                           NvidiaGPUAccess::s_displayInterfaceNotification = nullptr;

/// <inheritdoc/>
PVOID                           NvidiaGPUAccess::s_displayPowerNotification     = nullptr;

/// <inheritdoc/>
volatile LONG                   NvidiaGPUAccess::s_initialized                  = 0;

/// <inheritdoc/>
volatile LONG                   NvidiaGPUAccess::s_monitoringActive             = 0;

/// <inheritdoc/>
uint32                          NvidiaGPUAccess::s_sessionCount                 = 0;

/// <inheritdoc/>
uint64                          NvidiaGPUAccess::s_generation                   = 0;

/// <inheritdoc/>
bool                            NvidiaGPUAccess::s_rundownDrained               = false;

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS NvidiaGPUAccess::Initialize(PDRIVER_OBJECT driverObject, PDEVICE_OBJECT controlDeviceObject)
{
    // Store non-owning driver/device references used only while the surrounding HAWK driver remains initialized.
    s_driverObject        = driverObject;
    s_controlDeviceObject = controlDeviceObject;

    KeInitializeMutex(&s_sessionMutex, 0);
    KeInitializeMutex(&s_lifecycleMutex, 0);
    KeInitializeMutex(&s_contextTableMutex, 0);

    ExInitializeRundownProtection(&s_accessRundown);

    // Use a fixed-capacity nonpaged table so notification callbacks never resize shared storage.
    s_deviceContexts = new DeviceContext[NvidiaDeviceContextCapacity];

    if (s_deviceContexts == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Initialize locking and zeroed state for every fixed adapter-context slot.
    for (uint32 i = 0; i < NvidiaDeviceContextCapacity; ++i)
    {
        // Mapping and bit-banged I2C locks are per adapter, allowing unrelated GPUs to proceed independently.
        auto& context = s_deviceContexts[i];

        RtlZeroMemory(&context, sizeof(context));
        KeInitializeMutex(&context.MappingMutex, 0);
        KeInitializeMutex(&context.I2CTransactionMutex, 0);
    }

    s_sessionCount   = 0;
    s_generation     = 0;
    s_rundownDrained = false;

    // Publish initialized state only after all context storage and locks are ready for concurrent requests.
    InterlockedExchange(&s_monitoringActive, 0);
    InterlockedExchange(&s_initialized, 1);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
void NvidiaGPUAccess::Cleanup()
{
    // Cleanup waits on mutexes and unregisters callbacks, so it must run at PASSIVE_LEVEL.
    if (KeGetCurrentIrql() != PASSIVE_LEVEL
     || InterlockedCompareExchange(&s_initialized, 0, 0) == 0)
    {
        return;
    }

    AcquireMutex(s_sessionMutex);

    if (s_sessionCount != 0)
    {
        DRIVER_LOG_ERROR("NVIDIA monitoring still had %u open session(s) during driver cleanup.\n", s_sessionCount);
    }

    s_sessionCount = 0;
    StopMonitoringLocked();
    InterlockedExchange(&s_initialized, 0);

    ReleaseMutex(s_sessionMutex);

    // StopMonitoringLocked has drained rundown users and cleared every mapping before table storage is released.
    delete[] s_deviceContexts;
    s_deviceContexts      = nullptr;
    s_driverObject        = nullptr;
    s_controlDeviceObject = nullptr;
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS NvidiaGPUAccess::OpenSession()
{
    if (KeGetCurrentIrql() != PASSIVE_LEVEL
     || InterlockedCompareExchange(&s_initialized, 0, 0) == 0)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    AcquireMutex(s_sessionMutex);

    // PnP registrations hold a DriverObject reference, so create them only for the first open control-device handle.
    NTSTATUS status = STATUS_SUCCESS;

    if (s_sessionCount == 0)
    {
        status = StartMonitoringLocked();
    }

    if (NT_SUCCESS(status))
    {
        // Count only a session whose monitoring initialization succeeded.
        if (s_sessionCount == MAXULONG)
        {
            status = STATUS_INTEGER_OVERFLOW;
        }
        else
        {
            ++s_sessionCount;
        }
    }

    ReleaseMutex(s_sessionMutex);

    return status;
}

/// <inheritdoc/>
_Use_decl_annotations_
void NvidiaGPUAccess::CloseSession()
{
    if (KeGetCurrentIrql() != PASSIVE_LEVEL
     || InterlockedCompareExchange(&s_initialized, 0, 0) == 0)
    {
        return;
    }

    AcquireMutex(s_sessionMutex);

    if (s_sessionCount != 0)
    {
        // The final handle owns teardown of notifications, rundown protection, contexts, and mappings.
        s_sessionCount--;

        if (s_sessionCount == 0)
        {
            StopMonitoringLocked();
        }
    }

    ReleaseMutex(s_sessionMutex);
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::StartMonitoringLocked()
{
    // Reject a duplicate start because callback cookies and rundown state each have a single owner.
    if (s_driverObject == nullptr
     || s_controlDeviceObject == nullptr
     || s_displayInterfaceNotification != nullptr
     || s_displayPowerNotification != nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    // Reopen rundown before publishing monitoringActive, allowing new IOCTL users to acquire protection.
    AcquireMutex(s_lifecycleMutex);

    ReactivateAccessesLocked();
    InterlockedExchange(&s_monitoringActive, 1);

    ReleaseMutex(s_lifecycleMutex);

    // Include existing interfaces so initial discovery and later arrival/removal use the same callback path.
    auto status = IoRegisterPlugPlayNotification(
        EventCategoryDeviceInterfaceChange,
        PNPNOTIFY_DEVICE_INTERFACE_INCLUDE_EXISTING_INTERFACES,
        const_cast<GUID*>(&DisplayDeviceArrivalInterfaceGuid),
        s_driverObject,
        DisplayInterfaceChanged,
        nullptr,
        &s_displayInterfaceNotification);

    if (!NT_SUCCESS(status))
    {
        StopMonitoringLocked();

        return status;
    }

    // Display power transitions can invalidate BAR mappings without an interface removal notification.
    status = PoRegisterPowerSettingCallback(s_controlDeviceObject, &ConsoleDisplayStateGuid, DisplayPowerChanged, nullptr, &s_displayPowerNotification);

    if (!NT_SUCCESS(status))
    {
        StopMonitoringLocked();

        return status;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
void NvidiaGPUAccess::StopMonitoringLocked()
{
    // Clear the published flag first so callbacks and new IOCTL paths become no-ops during teardown.
    InterlockedExchange(&s_monitoringActive, 0);

    auto interfaceNotification = s_displayInterfaceNotification;

    s_displayInterfaceNotification = nullptr;

    if (interfaceNotification != nullptr)
    {
        const auto status = IoUnregisterPlugPlayNotificationEx(interfaceNotification);

        if (!NT_SUCCESS(status))
        {
            DRIVER_LOG_ERROR("Could not unregister NVIDIA display-interface notifications: 0x%08X.\n", status);
        }
    }

    auto powerNotification = s_displayPowerNotification;

    s_displayPowerNotification = nullptr;

    if (powerNotification != nullptr)
    {
        const auto status = PoUnregisterPowerSettingCallback(powerNotification);

        if (!NT_SUCCESS(status))
        {
            DRIVER_LOG_ERROR("Could not unregister NVIDIA display-power notifications: 0x%08X.\n", status);
        }
    }

    // Wait for every context borrower before advancing generation and unmapping shared BAR views.
    AcquireMutex(s_lifecycleMutex);
    DrainAccessesLocked();

    ++s_generation;

    AcquireMutex(s_contextTableMutex);
    ClearAllDeviceContextsLocked();
    ReleaseMutex(s_contextTableMutex);

    ReleaseMutex(s_lifecycleMutex);
}

/// <inheritdoc/>
void NvidiaGPUAccess::DrainAccessesLocked()
{
    if (!s_rundownDrained)
    {
        // After this wait returns, no holder can still dereference a DeviceContext or one of its mappings.
        ExWaitForRundownProtectionRelease(&s_accessRundown);
        s_rundownDrained = true;
    }
}

/// <inheritdoc/>
void NvidiaGPUAccess::ReactivateAccessesLocked()
{
    if (s_rundownDrained)
    {
        // Rundown protection is reusable only after explicit reinitialization following a completed drain.
        ExReInitializeRundownProtection(&s_accessRundown);
        s_rundownDrained = false;
    }
}

/// <inheritdoc/>
void NvidiaGPUAccess::InvalidateMappingsLocked()
{
    if (s_deviceContexts == nullptr)
    {
        return;
    }

    // Release mappings for every present adapter while preserving its rediscovery identity.
    for (uint32 i = 0; i < NvidiaDeviceContextCapacity; ++i)
    {
        auto& context = s_deviceContexts[i];

        if (context.Present)
        {
            // Preserve adapter identity for rediscovery but discard all physical views from the previous generation.
            ReleaseMappings(&context);
            context.Generation = s_generation;
        }
    }
}

/// <inheritdoc/>
void NvidiaGPUAccess::ClearAllDeviceContextsLocked()
{
    if (s_deviceContexts == nullptr)
    {
        return;
    }

    for (uint32 i = 0; i < NvidiaDeviceContextCapacity; ++i)
    {
        ClearDeviceContextLocked(s_deviceContexts[i]);
    }
}

/// <inheritdoc/>
void NvidiaGPUAccess::ClearDeviceContextLocked(DeviceContext& context)
{
    // Release external resources before clearing identity fields that describe how those resources were created.
    ReleaseMappings(&context);

    FreeSymbolicLinkName(context.SymbolicLinkName);

    context.Present      = false;
    context.PciAddress   = 0;
    context.VendorDevice = 0;
    context.RawBar0      = 0;
    context.Bar0         = { 0 };
    context.Bar0Length   = 0;
    context.Generation   = 0;
    context.ChipKnown    = false;
    context.Chip         = 0;
}

/// <inheritdoc/>
void NvidiaGPUAccess::RemoveDeviceContextLocked(const UNICODE_STRING& symbolicLinkName)
{
    UNICODE_STRING symbolicLinkCopy = { 0 };

    if (!CopySymbolicLinkName(symbolicLinkName, symbolicLinkCopy))
    {
        // Without a stable copy the notification name may disappear; invalidate all contexts rather than risk a stale
        // one.
        AcquireMutex(s_contextTableMutex);
        ClearAllDeviceContextsLocked();
        ReleaseMutex(s_contextTableMutex);

        return;
    }

    // Compare against owned copies while holding the table lock, then clear only the matching adapter.
    AcquireMutex(s_contextTableMutex);

    if (s_deviceContexts != nullptr)
    {
        // Search every context slot for the adapter whose symbolic link was removed.
        for (uint32 i = 0; i < NvidiaDeviceContextCapacity; ++i)
        {
            auto& context = s_deviceContexts[i];

            if (context.Present
             && EqualSymbolicLinkName(context.SymbolicLinkName, symbolicLinkCopy))
            {
                ClearDeviceContextLocked(context);
                break;
            }
        }
    }

    ReleaseMutex(s_contextTableMutex);
    FreeSymbolicLinkName(symbolicLinkCopy);
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS NvidiaGPUAccess::DisplayInterfaceChanged(PVOID notificationStructure, PVOID context)
{
    UNREFERENCED_PARAMETER(context);

    if (notificationStructure == nullptr
     || InterlockedCompareExchange(&s_monitoringActive, 0, 0) == 0)
    {
        return STATUS_SUCCESS;
    }

    auto notification = static_cast<PDEVICE_INTERFACE_CHANGE_NOTIFICATION>(notificationStructure);

    if (notification->Version != 1
     || notification->Size < sizeof(DEVICE_INTERFACE_CHANGE_NOTIFICATION)
     || notification->SymbolicLinkName == nullptr)
    {
        return STATUS_SUCCESS;
    }

    // Serialize with session teardown and power callbacks before draining active context borrowers.
    AcquireMutex(s_lifecycleMutex);

    if (InterlockedCompareExchange(&s_monitoringActive, 0, 0) != 0)
    {
        // Close the acquisition gate before changing any table entry or MMIO mapping.
        DrainAccessesLocked();

        ++s_generation;

        // Keep context lookup and mutation under one lock so cached mappings cannot outlive their table entry.
        AcquireMutex(s_contextTableMutex);
        InvalidateMappingsLocked();
        ReleaseMutex(s_contextTableMutex);

        if (EqualGuid(notification->Event, DeviceInterfaceArrivalGuid))
        {
            // Arrival supplies an authoritative symbolic link from which PnP resources and BDF can be resolved.
            const auto status = UpdateDeviceContextFromInterfaceLocked(*notification->SymbolicLinkName);

            if (!NT_SUCCESS(status) && status != STATUS_NOT_SUPPORTED)
            {
                DRIVER_LOG_ERROR("Could not refresh an NVIDIA display context: 0x%08X.\n", status);
            }
        }
        else if (EqualGuid(notification->Event, DeviceInterfaceRemovalGuid))
        {
            // Removal is matched by symbolic link because the same BDF may later be reused by a different device.
            RemoveDeviceContextLocked(*notification->SymbolicLinkName);
        }
        else
        {
            // Unknown interface events cannot be classified safely, so retain identities but invalidate physical views.
            AcquireMutex(s_contextTableMutex);
            InvalidateMappingsLocked();
            ReleaseMutex(s_contextTableMutex);
        }

        ReactivateAccessesLocked();
    }

    ReleaseMutex(s_lifecycleMutex);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS NvidiaGPUAccess::DisplayPowerChanged(LPCGUID settingGuid, PVOID value, ULONG valueLength, PVOID context)
{
    UNREFERENCED_PARAMETER(settingGuid);
    UNREFERENCED_PARAMETER(value);
    UNREFERENCED_PARAMETER(valueLength);
    UNREFERENCED_PARAMETER(context);

    // Any console-display transition may rebuild the display stack, so invalidate mappings regardless of the new value.
    AcquireMutex(s_lifecycleMutex);

    if (InterlockedCompareExchange(&s_monitoringActive, 0, 0) != 0)
    {
        DrainAccessesLocked();

        ++s_generation;

        AcquireMutex(s_contextTableMutex);
        InvalidateMappingsLocked();
        ReleaseMutex(s_contextTableMutex);

        ReactivateAccessesLocked();
    }

    ReleaseMutex(s_lifecycleMutex);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::RefreshDeviceContexts()
{
    // PnP enumeration and rundown draining both require PASSIVE_LEVEL and an active monitoring session.
    if (KeGetCurrentIrql() != PASSIVE_LEVEL
     || InterlockedCompareExchange(&s_monitoringActive, 0, 0) == 0)
    {
        return STATUS_DEVICE_NOT_READY;
    }

    AcquireMutex(s_lifecycleMutex);

    NTSTATUS status = STATUS_DEVICE_NOT_READY;

    if (InterlockedCompareExchange(&s_monitoringActive, 0, 0) != 0)
    {
        // Recheck under the lifecycle mutex because the final session may close while this thread was waiting.
        DrainAccessesLocked();

        ++s_generation;

        status = RefreshDeviceContextsLocked();
        ReactivateAccessesLocked();
    }

    ReleaseMutex(s_lifecycleMutex);

    return status;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::RefreshDeviceContextsLocked()
{
    // Rebuild from an empty table so interfaces that disappeared without a removal callback cannot remain cached.
    AcquireMutex(s_contextTableMutex);
    ClearAllDeviceContextsLocked();
    ReleaseMutex(s_contextTableMutex);

    PWSTR symbolicLinkList = nullptr;

    // PnP returns a double-null-terminated list; each entry is processed as an independent adapter identity.
    auto status = IoGetDeviceInterfaces(&DisplayDeviceArrivalInterfaceGuid, nullptr, 0, &symbolicLinkList);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Rebuild a device context for every display interface stored in the MULTI_SZ list.
    for (PWSTR current = symbolicLinkList; current != nullptr && *current != L'\0';)
    {
        UNICODE_STRING symbolicLinkName = { 0 };

        RtlInitUnicodeString(&symbolicLinkName, current);

        const auto updateStatus = UpdateDeviceContextFromInterfaceLocked(symbolicLinkName);

        if (!NT_SUCCESS(updateStatus)
         && updateStatus != STATUS_NOT_SUPPORTED)
        {
            DRIVER_LOG_ERROR("Could not rebuild a display context: 0x%08X.\n", updateStatus);
        }

        // Advance by the measured UTF-16 string plus its terminator to reach the next MULTI_SZ entry.
        current += symbolicLinkName.Length / sizeof(wchar_t) + 1;
    }

    if (symbolicLinkList != nullptr)
    {
        ExFreePool(symbolicLinkList);
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::UpdateDeviceContextFromInterfaceLocked(const UNICODE_STRING& symbolicLinkName)
{
    // Hold references to the device stack while resolving bus address and translated resources from the interface.
    if (symbolicLinkName.Buffer == nullptr
     || symbolicLinkName.Length == 0
     || (symbolicLinkName.Length % sizeof(wchar_t)) != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    PFILE_OBJECT   fileObject   = nullptr;
    PDEVICE_OBJECT deviceObject = nullptr;

    auto status = IoGetDeviceObjectPointer(const_cast<PUNICODE_STRING>(&symbolicLinkName), FILE_READ_ATTRIBUTES, &fileObject, &deviceObject);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Resource properties belong to the physical device object at the bottom of the attachment stack.
    auto physicalDeviceObject = IoGetDeviceAttachmentBaseRef(deviceObject);

    if (physicalDeviceObject == nullptr)
    {
        ObDereferenceObject(fileObject);

        return STATUS_DEVICE_DOES_NOT_EXIST;
    }

    ULONG busNumber    = 0;
    ULONG resultLength = 0;

    status = IoGetDeviceProperty(physicalDeviceObject, DevicePropertyBusNumber, sizeof(busNumber), &busNumber, &resultLength);

    if (NT_SUCCESS(status) && resultLength != sizeof(busNumber))
    {
        status = STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    ULONG deviceAddress = 0;

    if (NT_SUCCESS(status))
    {
        status = IoGetDeviceProperty(physicalDeviceObject, DevicePropertyAddress, sizeof(deviceAddress), &deviceAddress, &resultLength);

        if (NT_SUCCESS(status)
         && resultLength != sizeof(deviceAddress))
        {
            status = STATUS_DEVICE_CONFIGURATION_ERROR;
        }
    }

    // DevicePropertyAddress encodes device in the high word and function in the low word for PCI adapters.
    const uint32 device   = (deviceAddress >> 16) & 0xFFFF;
    const uint32 function = deviceAddress & 0xFFFF;

    if (NT_SUCCESS(status)
     && (busNumber > 0xFF
     || device >= DeviceCount
     || function >= FunctionCount))
    {
        status = STATUS_NOT_SUPPORTED;
    }

    const auto pciAddress = PciBusDevFunc(busNumber, device, function);

    uint32 vendorDevice  = 0;
    uint64 rawBar0       = 0;

    if (NT_SUCCESS(status))
    {
        // Re-read PCI identity and raw BAR0; the interface alone does not prove this is a supported NVIDIA adapter.
        status = ResolveBar0(pciAddress, vendorDevice, rawBar0);
    }

    PHYSICAL_ADDRESS translatedBar0           = { 0 };
    uint64           translatedBar0Length     = 0;
    void*            allocatedResources       = nullptr;
    uint32           allocatedResourcesLength = 0;

    if (NT_SUCCESS(status))
    {
        // Allocated resources normally provide the already-translated physical BAR used by the active device stack.
        const auto allocatedStatus = QueryDeviceProperty(physicalDeviceObject, DevicePropertyAllocatedResources, allocatedResources, allocatedResourcesLength);

        if (NT_SUCCESS(allocatedStatus))
        {
            FindMemoryResource(static_cast<PCM_RESOURCE_LIST>(allocatedResources), allocatedResourcesLength, rawBar0, translatedBar0, translatedBar0Length);
        }
    }

    void*  rawResources              = nullptr;
    uint32 rawResourcesLength        = 0;
    void*  translatedResources       = nullptr;
    uint32 translatedResourcesLength = 0;

    if (NT_SUCCESS(status) && translatedBar0.QuadPart == 0)
    {
        // Boot resource lists are a fallback and must be correlated raw-to-translated by matching descriptor position.
        auto rawStatus        = QueryDeviceProperty(physicalDeviceObject, DevicePropertyBootConfiguration, rawResources, rawResourcesLength);
        auto translatedStatus = QueryDeviceProperty(physicalDeviceObject, DevicePropertyBootConfigurationTranslated, translatedResources, translatedResourcesLength);

        if (NT_SUCCESS(rawStatus) && NT_SUCCESS(translatedStatus))
        {
            FindTranslatedBar0Resource(
                static_cast<PCM_RESOURCE_LIST>(rawResources),
                rawResourcesLength,
                static_cast<PCM_RESOURCE_LIST>(translatedResources),
                translatedResourcesLength,
                rawBar0,
                translatedBar0,
                translatedBar0Length);
        }
    }

    // Drop PnP object references before acquiring the context-table mutex; no table entry owns these objects.
    ObDereferenceObject(physicalDeviceObject);
    ObDereferenceObject(fileObject);

    if (allocatedResources != nullptr)
    {
        ExFreePoolWithTag(allocatedResources, NvidiaResourcePoolTag);
    }

    if (rawResources != nullptr)
    {
        ExFreePoolWithTag(rawResources, NvidiaResourcePoolTag);
    }

    if (translatedResources != nullptr)
    {
        ExFreePoolWithTag(translatedResources, NvidiaResourcePoolTag);
    }

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (translatedBar0.QuadPart <= 0 || translatedBar0Length == 0)
    {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    UNICODE_STRING symbolicLinkCopy = { 0 };

    if (!CopySymbolicLinkName(symbolicLinkName, symbolicLinkCopy))
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Publish or update the complete identity atomically so readers never see a partially initialized context.
    AcquireMutex(s_contextTableMutex);

    DeviceContext* selectedContext = nullptr;

    // Reuse a matching context or remember the first free slot while scanning the complete table.
    for (uint32 i = 0; i < NvidiaDeviceContextCapacity; ++i)
    {
        auto& candidate = s_deviceContexts[i];

        if (candidate.Present
         && (candidate.PciAddress == pciAddress
         || EqualSymbolicLinkName(candidate.SymbolicLinkName, symbolicLinkCopy)))
        {
            selectedContext = &candidate;
            break;
        }

        if (!candidate.Present && selectedContext == nullptr)
        {
            // Remember the first free slot but keep scanning in case the adapter already exists later in the table.
            selectedContext = &candidate;
        }
    }

    if (selectedContext == nullptr)
    {
        ReleaseMutex(s_contextTableMutex);
        FreeSymbolicLinkName(symbolicLinkCopy);

        return STATUS_INSUFFICIENT_RESOURCES;
    }

    ClearDeviceContextLocked(*selectedContext);

    selectedContext->Present          = true;
    selectedContext->SymbolicLinkName = symbolicLinkCopy;
    selectedContext->PciAddress       = pciAddress;
    selectedContext->VendorDevice     = vendorDevice;
    selectedContext->RawBar0          = rawBar0;
    selectedContext->Bar0             = translatedBar0;
    selectedContext->Bar0Length       = translatedBar0Length;
    selectedContext->Generation       = s_generation;

    ReleaseMutex(s_contextTableMutex);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::QueryDeviceProperty(
    PDEVICE_OBJECT physicalDeviceObject,
    DEVICE_REGISTRY_PROPERTY property,
    void*& buffer,
    uint32& bufferLength)
{
    // Query variable-sized PnP properties in two steps and return ownership of one exact-sized buffer to the caller.
    buffer       = nullptr;
    bufferLength = 0;

    ULONG requiredLength = 0;

    auto status = IoGetDeviceProperty(physicalDeviceObject, property, 0, nullptr, &requiredLength);

    if (status != STATUS_BUFFER_TOO_SMALL || requiredLength == 0)
    {
        return NT_SUCCESS(status)
             ? STATUS_DEVICE_CONFIGURATION_ERROR
             : status;
    }

    // Property parsing occurs at PASSIVE_LEVEL and the buffer is freed before publication, so paged pool is sufficient.
    auto propertyBuffer = ExAllocatePoolZero(PagedPool, requiredLength, NvidiaResourcePoolTag);

    if (propertyBuffer == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    status = IoGetDeviceProperty(physicalDeviceObject, property, requiredLength, propertyBuffer, &requiredLength);

    if (!NT_SUCCESS(status))
    {
        ExFreePoolWithTag(propertyBuffer, NvidiaResourcePoolTag);

        return status;
    }

    buffer       = propertyBuffer;
    bufferLength = requiredLength;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::CopySymbolicLinkName(const UNICODE_STRING& source, UNICODE_STRING& destination)
{
    destination = { 0 };

    if (source.Buffer == nullptr
     || source.Length == 0)
    {
        return false;
    }

    // Notification-owned link buffers are short-lived, so the context table keeps its own nonpaged copy.
    auto buffer = static_cast<PWCH>(ExAllocatePoolZero(NonPagedPoolNx, source.Length, NvidiaSymbolicLinkPoolTag));

    if (buffer == nullptr)
    {
        return false;
    }

    RtlCopyMemory(buffer, source.Buffer, source.Length);

    destination.Buffer        = buffer;
    destination.Length        = source.Length;
    destination.MaximumLength = source.Length;

    return true;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::EqualSymbolicLinkName(const UNICODE_STRING& left, const UNICODE_STRING& right)
{
    if (left.Buffer == nullptr
     || right.Buffer == nullptr
     || left.Length != right.Length
     || (left.Length % sizeof(wchar_t)) != 0)
    {
        return false;
    }

    const uint32 characterCount = left.Length / sizeof(wchar_t);

    // Symbolic links are kernel object names and therefore compared exactly rather than with locale-aware helpers.
    for (uint32 i = 0; i < characterCount; ++i)
    {
        if (left.Buffer[i] != right.Buffer[i])
        {
            return false;
        }
    }

    return true;
}

/// <inheritdoc/>
void NvidiaGPUAccess::FreeSymbolicLinkName(UNICODE_STRING& symbolicLinkName)
{
    if (symbolicLinkName.Buffer != nullptr)
    {
        ExFreePoolWithTag(symbolicLinkName.Buffer, NvidiaSymbolicLinkPoolTag);
    }

    symbolicLinkName = { 0 };
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::HandleThermalRegisterReadIoctl(
    PIRP irp,
    void* buffer,
    uint32 inputLength,
    uint32 outputLength,
    uint64& information)
{
    // Validate handle permission and the fixed packet before resolving a live adapter context.
    information = 0;

    auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(NvidiaGpuThermalRegisterPacket)
     || outputLength < sizeof(NvidiaGpuThermalRegisterPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    auto packet = static_cast<NvidiaGpuThermalRegisterPacket*>(buffer);

    if (packet->Size < sizeof(NvidiaGpuThermalRegisterPacket)
     || packet->Version != GPU_ACCESS_VERSION
     || packet->Segment != 0
     || packet->Device >= DeviceCount
     || packet->Function >= FunctionCount)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Clear all output channels first so a later failure cannot echo caller-controlled input as sensor data.
    for (auto& value : packet->HotSpotRaw)
    {
        value = 0;
    }

    const auto     pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);
    DeviceContext* context    = nullptr;
    auto           status     = AcquireDeviceContext(pciAddress, context);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    uint32 rawValues[NvidiaThermalChannelCount] = { 0 };

    // Rundown protection held by the context keeps BAR mappings valid through the complete register snapshot.
    status = ReadThermalRegisters(context, rawValues);
    ReleaseDeviceContext(context);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    for (uint32 index = 0; index < NvidiaGpuHardware::NvidiaThermalChannelCount; ++index)
    {
        packet->HotSpotRaw[index] = rawValues[index];
    }

    information = sizeof(NvidiaGpuThermalRegisterPacket);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::HandleI2CReadIoctl(
    PIRP irp,
    void* buffer,
    uint32 inputLength,
    uint32 outputLength,
    uint64& information)
{
    // Validate adapter identity, bus selector, address, and transfer direction before driving the GPU I2C lines.
    information = 0;

    auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(NvidiaGpuI2CReadPacket)
     || outputLength < sizeof(NvidiaGpuI2CReadPacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    auto packet = static_cast<NvidiaGpuI2CReadPacket*>(buffer);

    // Restrict both target and register to sensor-oriented allowlists before driving physical I2C lines.
    const auto supportedDeviceAddress   = ContainsValue(NvidiaI2CDeviceAddresses, packet->DeviceAddress);
    const auto supportedRegisterAddress = ContainsValue(NvidiaI2CRegisterAddresses, packet->RegisterAddress)
                                       || (packet->RegisterAddress >= NvidiaI2CRegisterRangeStart && packet->RegisterAddress <= NvidiaI2CRegisterRangeEnd);

    if (packet->Size < sizeof(NvidiaGpuI2CReadPacket)
     || packet->Version != GPU_ACCESS_VERSION
     || packet->Segment != 0
     || packet->Device >= DeviceCount
     || packet->Function >= FunctionCount
     || packet->Route >= NvidiaI2CControllerCount
     || !supportedDeviceAddress
     || !supportedRegisterAddress)
    {
        return STATUS_INVALID_PARAMETER;
    }

    packet->Value = 0;

    const auto     pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);
    DeviceContext* context    = nullptr;
    auto           status     = AcquireDeviceContext(pciAddress, context);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // The per-context I2C mutex keeps START, repeated START, byte transfer, and STOP contiguous on the selected route.
    status = ReadI2CRegister(context, packet->Route, packet->DeviceAddress, packet->RegisterAddress, packet->Value);
    ReleaseDeviceContext(context);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    information = sizeof(NvidiaGpuI2CReadPacket);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::HandleMemoryTemperatureReadIoctl(
    PIRP irp,
    void* buffer,
    uint32 inputLength,
    uint32 outputLength,
    uint64& information)
{
    // Resolve a live adapter and validate output capacity before reading temperature registers.
    information = 0;

    auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    if (buffer == nullptr)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (inputLength < sizeof(NvidiaGpuMemoryTemperaturePacket)
     || outputLength < sizeof(NvidiaGpuMemoryTemperaturePacket))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    auto packet = static_cast<NvidiaGpuMemoryTemperaturePacket*>(buffer);

    if (packet->Size < sizeof(NvidiaGpuMemoryTemperaturePacket)
     || packet->Version != GPU_ACCESS_VERSION
     || packet->Segment != 0
     || packet->Device >= DeviceCount
     || packet->Function >= FunctionCount)
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Initialize every optional sensor slot to the ABI sentinel; hardware fills only available topology inputs.
    packet->Topology    = 0;
    packet->SensorCount = NvidiaMemoryTemperatureSensorCount;

    for (uint32 index = 0; index < NvidiaMemoryTemperatureSensorCount; ++index)
    {
        packet->Temperatures[index] = NvidiaGpuMemoryTemperature::UnavailableTemperature;
    }

    const auto     pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);
    DeviceContext* context    = nullptr;
    auto           status     = AcquireDeviceContext(pciAddress, context);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = ReadMemoryTemperatures(context, packet->Topology, packet->Temperatures);

    ReleaseDeviceContext(context);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    information = sizeof(NvidiaGpuMemoryTemperaturePacket);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::IsGB20xChip(uint32 chip)
{
    // The thermal register layout used below is verified only for these GB20x boot-chip identifiers.
    switch (chip)
    {
        case 0x1B2:
        case 0x1B3:
        case 0x1B5:
        case 0x1B6:
        case 0x1B7:
            return true;
        default:
            return false;
    }
}

/// <inheritdoc/>
bool NvidiaGPUAccess::IsMemoryTemperatureChip(uint32 chip)
{
    return NvidiaGpuMemoryTemperature::IsSupportedChip(chip);
}

/// <inheritdoc/>
uint64 NvidiaGPUAccess::GetMemoryResourceLength(const CM_PARTIAL_RESOURCE_DESCRIPTOR& descriptor)
{
    const USHORT largeMemoryType = descriptor.Flags & CM_RESOURCE_MEMORY_LARGE;

    // Large-memory descriptors store a scaled length; expand it to bytes before validating BAR coverage.
    switch (largeMemoryType)
    {
        case CM_RESOURCE_MEMORY_LARGE_40:
            return static_cast<uint64>(descriptor.u.Memory40.Length40) << 8;
        case CM_RESOURCE_MEMORY_LARGE_48:
            return static_cast<uint64>(descriptor.u.Memory48.Length48) << 16;
        case CM_RESOURCE_MEMORY_LARGE_64:
            return static_cast<uint64>(descriptor.u.Memory64.Length64) << 32;
        default:
            return descriptor.u.Memory.Length;
    }
}

/// <inheritdoc/>
bool NvidiaGPUAccess::FindMemoryResource(
    PCM_RESOURCE_LIST resources,
    uint32 resourcesLength,
    uint64 rawBar0,
    PHYSICAL_ADDRESS& translatedBar0,
    uint64& translatedBar0Length)
{
    // Parse the variable-length CM_RESOURCE_LIST defensively because it originated from a PnP property buffer.
    translatedBar0       = { 0 };
    translatedBar0Length = 0;

    const auto resourceListHeaderSize = FIELD_OFFSET(CM_RESOURCE_LIST, List);
    const auto fullResourceHeaderSize = FIELD_OFFSET(CM_FULL_RESOURCE_DESCRIPTOR, PartialResourceList.PartialDescriptors);

    if (resources == nullptr
     || resourcesLength < resourceListHeaderSize)
    {
        return false;
    }

    auto current   = reinterpret_cast<const uint8*>(&resources->List[0]);
    const auto end = reinterpret_cast<const uint8*>(resources) + resourcesLength;

    // Match by raw BAR start rather than descriptor order; resource lists can contain unrelated windows first.
    for (ULONG fullIndex = 0; fullIndex < resources->Count; ++fullIndex)
    {
        if (current > end
         || static_cast<size_t>(end - current) < fullResourceHeaderSize)
        {
            return false;
        }

        auto full = reinterpret_cast<PCM_FULL_RESOURCE_DESCRIPTOR>(const_cast<uint8*>(current));

        const ULONG  partialCount   = full->PartialResourceList.Count;
        const auto remainingBytes = static_cast<size_t>(end - current) - fullResourceHeaderSize;

        if (partialCount > remainingBytes / sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR))
        {
            return false;
        }

        // Count was checked against the remaining byte capacity before indexing partial descriptors.
        for (ULONG partialIndex = 0; partialIndex < partialCount; ++partialIndex)
        {
            const auto& descriptor = full->PartialResourceList.PartialDescriptors[partialIndex];

            if (descriptor.Type != CmResourceTypeMemory)
            {
                continue;
            }

            const auto start = static_cast<uint64>(descriptor.u.Memory.Start.QuadPart);

            if (start != rawBar0)
            {
                continue;
            }

            const auto length = GetMemoryResourceLength(descriptor);

            if (length == 0)
            {
                return false;
            }

            translatedBar0       = descriptor.u.Memory.Start;
            translatedBar0Length = length;

            return translatedBar0.QuadPart > 0;
        }

        current += fullResourceHeaderSize + static_cast<size_t>(partialCount) * sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR);
    }

    return false;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::FindTranslatedBar0Resource(
    PCM_RESOURCE_LIST rawResources,
    uint32 rawResourcesLength,
    PCM_RESOURCE_LIST translatedResources,
    uint32 translatedResourcesLength,
    uint64 rawBar0,
    PHYSICAL_ADDRESS& translatedBar0,
    uint64& translatedBar0Length)
{
    // Raw and translated boot lists must be walked in lockstep because translation can change the physical start.
    translatedBar0       = { 0 };
    translatedBar0Length = 0;

    const auto resourceListHeaderSize = FIELD_OFFSET(CM_RESOURCE_LIST, List);
    const auto fullResourceHeaderSize = FIELD_OFFSET(CM_FULL_RESOURCE_DESCRIPTOR, PartialResourceList.PartialDescriptors);

    if (rawResources == nullptr
     || translatedResources == nullptr
     || rawResourcesLength < resourceListHeaderSize
     || translatedResourcesLength < resourceListHeaderSize
     || rawResources->Count != translatedResources->Count)
    {
        return false;
    }

    auto rawCurrent              = reinterpret_cast<const uint8*>(&rawResources->List[0]);
    auto translatedCurrent       = reinterpret_cast<const uint8*>(&translatedResources->List[0]);
    const auto rawEnd            = reinterpret_cast<const uint8*>(rawResources) + rawResourcesLength;
    const auto translatedEnd     = reinterpret_cast<const uint8*>(translatedResources) + translatedResourcesLength;

    // Check remaining bytes in both resource lists before matching descriptors at the same index.
    for (ULONG fullIndex = 0; fullIndex < rawResources->Count; ++fullIndex)
    {
        if (rawCurrent > rawEnd
         || translatedCurrent > translatedEnd
         || static_cast<size_t>(rawEnd - rawCurrent) < fullResourceHeaderSize
         || static_cast<size_t>(translatedEnd - translatedCurrent) < fullResourceHeaderSize)
        {
            return false;
        }

        auto rawFull        = reinterpret_cast<PCM_FULL_RESOURCE_DESCRIPTOR>(const_cast<uint8*>(rawCurrent));
        auto translatedFull = reinterpret_cast<PCM_FULL_RESOURCE_DESCRIPTOR>(const_cast<uint8*>(translatedCurrent));

        const ULONG rawCount        = rawFull->PartialResourceList.Count;
        const ULONG translatedCount = translatedFull->PartialResourceList.Count;

        if (rawCount != translatedCount)
        {
            return false;
        }

        const auto rawRemaining        = static_cast<size_t>(rawEnd - rawCurrent) - fullResourceHeaderSize;
        const auto translatedRemaining = static_cast<size_t>(translatedEnd - translatedCurrent) - fullResourceHeaderSize;

        if (rawCount > rawRemaining / sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR)
         || translatedCount > translatedRemaining / sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR))
        {
            return false;
        }

        // Pair every raw memory resource with its translated descriptor to locate the validated BAR mapping.
        for (ULONG partialIndex = 0; partialIndex < rawCount; ++partialIndex)
        {
            const auto& rawDescriptor        = rawFull->PartialResourceList.PartialDescriptors[partialIndex];
            const auto& translatedDescriptor = translatedFull->PartialResourceList.PartialDescriptors[partialIndex];

            if (rawDescriptor       .Type != CmResourceTypeMemory
             || translatedDescriptor.Type != CmResourceTypeMemory)
            {
                continue;
            }

            const auto rawStart = static_cast<uint64>(rawDescriptor.u.Memory.Start.QuadPart);

            if (rawStart != rawBar0)
            {
                continue;
            }

            // The translated window must cover at least the complete raw BAR allocation.
            const auto rawLength        = GetMemoryResourceLength(rawDescriptor);
            const auto translatedLength = GetMemoryResourceLength(translatedDescriptor);

            if (rawLength == 0 || translatedLength < rawLength)
            {
                return false;
            }

            translatedBar0       = translatedDescriptor.u.Memory.Start;
            translatedBar0Length = translatedLength;

            return translatedBar0.QuadPart != 0;
        }

        rawCurrent        += fullResourceHeaderSize + static_cast<size_t>(rawCount)        * sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR);
        translatedCurrent += fullResourceHeaderSize + static_cast<size_t>(translatedCount) * sizeof(CM_PARTIAL_RESOURCE_DESCRIPTOR);
    }

    return false;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::ResolveBar0(uint32 pciAddress, uint32& vendorDevice, uint64& rawBar0)
{
    // Validate NVIDIA identity, display class, memory decoding, and BAR encoding as one reusable hot-path check.
    vendorDevice = 0;
    rawBar0      = 0;

    // Read vendor and device identifiers before applying any NVIDIA-specific BAR interpretation.
    auto status = Device::ReadPciConfigUInt32(pciAddress, PciVendorIDOffset, vendorDevice);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (static_cast<uint16>(vendorDevice & 0xFFFF) != NvidiaVendorID)
    {
        return STATUS_NOT_SUPPORTED;
    }

    uint32 classRevision = 0;

    // Reject non-display functions even if their vendor identifier is NVIDIA.
    status = Device::ReadPciConfigUInt32(pciAddress, PciClassRevisionOffset, classRevision);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (static_cast<uint8>((classRevision >> 24) & 0xFF) != PciDisplayBaseClass)
    {
        return STATUS_NOT_SUPPORTED;
    }

    uint16 command = 0;

    // Confirm that firmware has enabled memory decoding before any BAR0 mapping.
    status = Device::ReadPciConfigUInt16(pciAddress, PciCommandOffset, command);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((command & PciCommandMemory) == 0)
    {
        return STATUS_DEVICE_NOT_READY;
    }

    uint32 barLow = 0;

    // Read BAR0's low dword together with its address-space and width attributes.
    status = Device::ReadPciConfigUInt32(pciAddress, PciBar0LowOffset, barLow);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if ((barLow & PciBarIoSpace) != 0)
    {
        return STATUS_NOT_SUPPORTED;
    }

    // BAR0 may be a 32-bit or 64-bit memory BAR; I/O and reserved encodings were rejected above.
    const uint32 barType = barLow & PciBarTypeMask;

    if (barType == PciBarType32)
    {
        rawBar0 = barLow & 0xFFFFFFF0ull;
    }
    else if (barType == PciBarType64)
    {
        uint32 barHigh = 0;

        // Complete the address from the following configuration dword for a 64-bit BAR.
        status = Device::ReadPciConfigUInt32(pciAddress, PciBar0HighOffset, barHigh);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        rawBar0 = (static_cast<uint64>(barHigh) << 32) | (barLow & 0xFFFFFFF0ull);
    }
    else
    {
        return STATUS_NOT_SUPPORTED;
    }

    return rawBar0 != 0 ? STATUS_SUCCESS : STATUS_DEVICE_CONFIGURATION_ERROR;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::CreateOnDemandDeviceContextLocked(
    uint32 pciAddress,
    uint32 vendorDevice,
    uint64 rawBar0,
    DeviceContext*& context)
{
    // Headless/render-only adapters may lack a display interface, so create a conservative context from validated PCI.
    context                         = nullptr;
    DeviceContext* availableContext = nullptr;

    if (s_deviceContexts == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    // Prefer a stale context for the same PCI address, otherwise retain the first available slot.
    for (uint32 i = 0; i < NvidiaDeviceContextCapacity; ++i)
    {
        auto& candidate = s_deviceContexts[i];

        if (candidate.Present
         && candidate.PciAddress == pciAddress
         && candidate.Generation != s_generation)
        {
            // Prefer recycling the stale entry for the same BDF before using an unrelated free slot.
            availableContext = &candidate;
            break;
        }

        if (availableContext == nullptr
         && (!candidate.Present
         || candidate.Generation != s_generation))
        {
            availableContext = &candidate;
        }
    }

    if (availableContext == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // On-demand contexts know only the minimum BAR span required by implemented register windows.
    ClearDeviceContextLocked(*availableContext);

    availableContext->Present      = true;
    availableContext->PciAddress   = pciAddress;
    availableContext->VendorDevice = vendorDevice;
    availableContext->RawBar0      = rawBar0;
    availableContext->Bar0.QuadPart = static_cast<LONGLONG>(rawBar0);
    availableContext->Bar0Length    = NvidiaRequiredBar0Length;
    availableContext->Generation    = s_generation;
    context                         = availableContext;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::AcquireDeviceContext(uint32 pciAddress, DeviceContext*& context)
{
    // Return a borrowed context protected by rundown; callers must pair success with ReleaseDeviceContext.
    context = nullptr;

    if (KeGetCurrentIrql() != PASSIVE_LEVEL
     || InterlockedCompareExchange(&s_initialized, 0, 0) == 0
     || InterlockedCompareExchange(&s_monitoringActive, 0, 0) == 0)
    {
        return STATUS_DEVICE_NOT_READY;
    }

    bool createOnDemand = false;

    // Retry context acquisition once when a validated PCI adapter requires on-demand context creation.
    for (;;)
    {
        // Acquire before table lookup so PnP removal cannot clear an entry immediately after it is found.
        if (!ExAcquireRundownProtection(&s_accessRundown))
        {
            return STATUS_DEVICE_NOT_READY;
        }

        if (InterlockedCompareExchange(&s_monitoringActive, 0, 0) == 0)
        {
            ExReleaseRundownProtection(&s_accessRundown);

            return STATUS_DEVICE_NOT_READY;
        }

        uint32 vendorDevice = 0;
        uint64 rawBar0      = 0;

        // Re-read the cheap PCI identity/BAR fields on every access to reject stale mappings after silent
        // reconfiguration.
        auto status = ResolveBar0(pciAddress, vendorDevice, rawBar0);

        if (!NT_SUCCESS(status))
        {
            ExReleaseRundownProtection(&s_accessRundown);

            return status;
        }

        AcquireMutex(s_contextTableMutex);

        NTSTATUS contextStatus = STATUS_NOT_FOUND;

        if (s_deviceContexts != nullptr)
        {
            // Find the current-generation context whose PCI identity and BAR still match the hardware.
            for (uint32 i = 0; i < NvidiaDeviceContextCapacity; ++i)
            {
                auto& candidate = s_deviceContexts[i];

                if (candidate.Present
                 && candidate.PciAddress == pciAddress
                 && candidate.VendorDevice == vendorDevice
                 && candidate.RawBar0 == rawBar0
                 && candidate.Generation == s_generation)
                {
                    context = &candidate;
                    break;
                }
            }

            if (context == nullptr && createOnDemand)
            {
                contextStatus = CreateOnDemandDeviceContextLocked(pciAddress, vendorDevice, rawBar0, context);
            }
        }

        ReleaseMutex(s_contextTableMutex);

        if (context != nullptr)
        {
            // Keep rundown held after releasing the table mutex; the borrower now owns that protection reference.
            return STATUS_SUCCESS;
        }

        ExReleaseRundownProtection(&s_accessRundown);

        if (!createOnDemand)
        {
            // First refresh authoritative PnP resources; only the second pass falls back to conservative PCI discovery.
            RefreshDeviceContexts();

            createOnDemand = true;
        }
        else
        {
            return contextStatus;
        }
    }

}

/// <inheritdoc/>
void NvidiaGPUAccess::ReleaseDeviceContext(DeviceContext* context)
{
    if (context != nullptr)
    {
        ExReleaseRundownProtection(&s_accessRundown);
    }
}

/// <inheritdoc/>
void NvidiaGPUAccess::ReleaseMappings(DeviceContext* context)
{
    // Detach each published mapping before unmapping it so concurrent fast paths cannot obtain a stale pointer.
    auto thermalMapping = InterlockedExchangePointer(&context->ThermalMapping, nullptr);

    if (thermalMapping != nullptr)
    {
        // Release the retained thermal-channel submapping.
        MmUnmapIoSpace(thermalMapping, NvidiaThermalMmioSize);
    }

    auto i2cMapping = InterlockedExchangePointer(&context->I2CMapping, nullptr);

    if (i2cMapping != nullptr)
    {
        // Unmap each independently cached region because support can differ between GPU generations.
        MmUnmapIoSpace(i2cMapping, NvidiaI2CMmioSize);
    }

    auto memoryTemperatureMapping = InterlockedExchangePointer(&context->MemoryTemperatureMapping, nullptr);

    if (memoryTemperatureMapping != nullptr)
    {
        // Treat the optional memory-temperature window as a separate lifetime from the core thermal registers.
        MmUnmapIoSpace(memoryTemperatureMapping, NvidiaMemoryTemperatureMmioSize);
    }

    context->ChipKnown = false;
    context->Chip      = 0;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::ReadBootChipLocked(DeviceContext* context, uint32& chip)
{
    // Cache the boot-chip identifier per context generation because all mapping capability checks use it.
    if (context->ChipKnown)
    {
        chip = context->Chip;

        return STATUS_SUCCESS;
    }

    if (context->Bar0Length <
        static_cast<uint64>(NvidiaPmcBoot0Offset) + sizeof(uint32))
    {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    PHYSICAL_ADDRESS bootAddress = { 0 };
    bootAddress.QuadPart         = context->Bar0.QuadPart + static_cast<LONGLONG>(NvidiaPmcBoot0Offset);

    HAWKHardwareAccessPacket packet = {};
    packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
    packet.Operation = HAWKHardwareAccessOperation::Read;
    packet.Length    = sizeof(uint32);
    packet.Address   = static_cast<uint64>(bootAddress.QuadPart);

    // PMC_BOOT_0 needs one ordered scalar read, not another permanent BAR mapping.
    const auto status = Device::AccessPhysicalMemory(packet);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto boot0 = static_cast<uint32>(packet.Value);

    chip               = (boot0 >> NvidiaPmcBoot0ChipShift) & NvidiaPmcBoot0ChipMask;
    context->Chip      = chip;
    context->ChipKnown = true;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::EnsureThermalMapping(DeviceContext* context, void*& mapping)
{
    // Fast path reads the atomically published shared view without taking MappingMutex.
    mapping = InterlockedCompareExchangePointer(&context->ThermalMapping, nullptr, nullptr);

    if (mapping != nullptr)
    {
        return STATUS_SUCCESS;
    }

    if (KeGetCurrentIrql() > APC_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    // Recheck after taking the mutex because another reader may have created the mapping while this thread waited.
    AcquireMutex(context->MappingMutex);

    mapping = InterlockedCompareExchangePointer(&context->ThermalMapping, nullptr, nullptr);

    if (mapping == nullptr)
    {
        const auto requiredLength = static_cast<uint64>(NvidiaThermalMmioBase) + NvidiaThermalMmioSize;

        if (context->Bar0Length < requiredLength)
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }

        uint32 chip   = 0;
        auto   status = ReadBootChipLocked(context, chip);

        if (!NT_SUCCESS(status))
        {
            ReleaseMutex(context->MappingMutex);

            return status;
        }

        // Reject chips whose thermal layout has not been verified before mapping family-specific register offsets.
        if (!IsGB20xChip(chip))
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_NOT_SUPPORTED;
        }

        PHYSICAL_ADDRESS thermalAddress = { 0 };
        thermalAddress.QuadPart         = context->Bar0.QuadPart + static_cast<LONGLONG>(NvidiaThermalMmioBase);

        // Map only the thermal subwindow after confirming it is contained in the translated BAR length.
        mapping = MmMapIoSpace(thermalAddress, NvidiaThermalMmioSize, MmNonCached);

        if (mapping == nullptr)
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_INSUFFICIENT_RESOURCES;
        }

        // Publish the fully initialized mapping to lock-free readers.
        InterlockedExchangePointer(&context->ThermalMapping, mapping);
    }

    ReleaseMutex(context->MappingMutex);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::ReadThermalRegisters(DeviceContext* context, uint32* rawValues)
{
    if (context == nullptr
     || rawValues == nullptr
     || KeGetCurrentIrql() > APC_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    void* mapping = nullptr;
    auto  status  = EnsureThermalMapping(context, mapping);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    auto thermalBytes = static_cast<uint8*>(mapping);

    // Read all channels from one retained mapping so the returned raw snapshot uses a consistent adapter generation.
    for (uint32 i = 0; i < NvidiaThermalChannelCount; ++i)
    {
        // Read each contiguous channel with the WDK's ordered device-register accessor.
        rawValues[i] = READ_REGISTER_ULONG(reinterpret_cast<volatile ULONG*>(thermalBytes + i * sizeof(uint32)));
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::EnsureMemoryTemperatureMapping(DeviceContext* context, void*& mapping)
{
    // Memory-temperature registers use a separate family-specific window and therefore a separate lazy mapping.
    mapping = InterlockedCompareExchangePointer(&context->MemoryTemperatureMapping, nullptr, nullptr);

    if (mapping != nullptr)
    {
        return STATUS_SUCCESS;
    }

    if (KeGetCurrentIrql() > APC_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    // Serialize publication with other mappings and repeat the fast-path check under the mutex.
    AcquireMutex(context->MappingMutex);

    mapping = InterlockedCompareExchangePointer(&context->MemoryTemperatureMapping, nullptr, nullptr);

    if (mapping == nullptr)
    {
        const auto requiredLength = static_cast<uint64>(NvidiaMemoryTemperatureMmioBase) + NvidiaMemoryTemperatureMmioSize;

        if (context->Bar0Length < requiredLength)
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }

        uint32 chip   = 0;
        auto   status = ReadBootChipLocked(context, chip);

        if (!NT_SUCCESS(status))
        {
            ReleaseMutex(context->MappingMutex);

            return status;
        }

        // Never interpret this register topology on an unverified chip family.
        if (!IsMemoryTemperatureChip(chip))
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_NOT_SUPPORTED;
        }

        PHYSICAL_ADDRESS memoryTemperatureAddress = { 0 };

        memoryTemperatureAddress.QuadPart = context->Bar0.QuadPart + static_cast<LONGLONG>(NvidiaMemoryTemperatureMmioBase);

        // Map only the verified memory-temperature subwindow, not the complete adapter BAR.
        mapping = MmMapIoSpace(memoryTemperatureAddress, NvidiaMemoryTemperatureMmioSize, MmNonCached);

        if (mapping == nullptr)
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_INSUFFICIENT_RESOURCES;
        }

        // Publish the fully initialized mapping to lock-free readers.
        InterlockedExchangePointer(&context->MemoryTemperatureMapping, mapping);
    }

    ReleaseMutex(context->MappingMutex);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::ReadMemoryTemperatures(DeviceContext* context, uint32& topology, int32* temperatures)
{
    // The topology register selects how logical sensor slots map to memory groups, chips, and inputs.
    if (context == nullptr
     || temperatures == nullptr
     || KeGetCurrentIrql() > APC_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    void* mapping = nullptr;
    auto  status  = EnsureMemoryTemperatureMapping(context, mapping);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    auto registerBytes = static_cast<uint8*>(mapping);

    // Both native backends use this decoder so topology, availability masks, and scaling remain identical.
    const auto succeeded = NvidiaGpuMemoryTemperature::TryRead(
        [registerBytes](uint32_t offset)
        {
            return static_cast<uint32_t>(READ_REGISTER_ULONG(
                reinterpret_cast<volatile ULONG*>(registerBytes + offset)));
        },
        topology,
        temperatures);

    return succeeded ? STATUS_SUCCESS : STATUS_DEVICE_DATA_ERROR;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::EnsureI2CMappingLocked(DeviceContext* context, void*& mapping)
{
    // The I2C controller lies near BAR0 start; one shared mapping covers every supported route.
    mapping = InterlockedCompareExchangePointer(&context->I2CMapping, nullptr, nullptr);

    if (mapping != nullptr)
    {
        return STATUS_SUCCESS;
    }

    // MappingMutex protects creation, while I2CTransactionMutex held by the caller protects bus signaling.
    AcquireMutex(context->MappingMutex);

    mapping = InterlockedCompareExchangePointer(&context->I2CMapping, nullptr, nullptr);

    if (mapping == nullptr)
    {
        if (context->Bar0Length < NvidiaI2CMmioSize)
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }

        uint32 chip   = 0;
        auto   status = ReadBootChipLocked(context, chip);

        if (!NT_SUCCESS(status))
        {
            ReleaseMutex(context->MappingMutex);

            return status;
        }

        if (chip < 0x50)
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_NOT_SUPPORTED;
        }

        // Map only after the boot-chip generation check proves this GPIO-style controller layout is supported.
        mapping = MmMapIoSpace(context->Bar0, NvidiaI2CMmioSize, MmNonCached);

        if (mapping == nullptr)
        {
            ReleaseMutex(context->MappingMutex);

            return STATUS_INSUFFICIENT_RESOURCES;
        }

        // Publish the fully initialized mapping while both mapping and I2C transaction locks are held.
        InterlockedExchangePointer(&context->I2CMapping, mapping);
    }

    ReleaseMutex(context->MappingMutex);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
void NvidiaGPUAccess::DelayI2C(uint32 microseconds)
{
    // I2C bit phases are shorter than scheduler granularity and must not yield halfway through a transaction.
    KeStallExecutionProcessor(microseconds);
}

/// <inheritdoc/>
bool NvidiaGPUAccess::WaitI2CClock(volatile UCHAR* control, uint8 dataLevel, uint32 timeout)
{
    // Release SCL high while holding the requested SDA level, then wait for target clock stretching to end.
    WRITE_REGISTER_UCHAR(control, static_cast<UCHAR>((dataLevel << 1) | 5));

    DelayI2C(1);

    // Poll one microsecond at a time so a target that holds SCL low cannot wedge the kernel request indefinitely.
    for (uint32 i = 0; i < timeout; ++i)
    {
        if ((READ_REGISTER_UCHAR(control) & 1) != 0)
        {
            return true;
        }

        DelayI2C(1);
    }

    return false;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::TransferI2CBit(volatile UCHAR* control, uint8 dataLevel, uint32 timeout)
{
    // Set SDA while SCL is low, raise SCL for the sample window, then return the bus to its low phase.
    const auto command = static_cast<UCHAR>((dataLevel | 2) << 1);

    WRITE_REGISTER_UCHAR(control, command);
    DelayI2C(1);

    const auto result = WaitI2CClock(control, dataLevel, timeout);
    DelayI2C(5);

    WRITE_REGISTER_UCHAR(control, command);
    DelayI2C(5);

    return result;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::StartI2C(volatile UCHAR* control)
{
    // START is SDA falling while SCL remains high; first verify that the clock line can actually be released.
    if (!WaitI2CClock(control, 1, 0x226))
    {
        return false;
    }

    WRITE_REGISTER_UCHAR(control, 5);
    DelayI2C(5);

    WRITE_REGISTER_UCHAR(control, 4);
    DelayI2C(5);

    return true;
}

/// <inheritdoc/>
void NvidiaGPUAccess::StopI2C(volatile UCHAR* control)
{
    // STOP is SDA rising while SCL is high, followed by the controller's idle state with both lines released.
    WRITE_REGISTER_UCHAR(control, 4);
    DelayI2C(1);

    WRITE_REGISTER_UCHAR(control, 5);
    DelayI2C(5);

    WRITE_REGISTER_UCHAR(control, 7);
    DelayI2C(5);
}

/// <inheritdoc/>
bool NvidiaGPUAccess::WriteI2CByte(volatile UCHAR* control, uint8 value)
{
    // Shift most-significant bit first, as required by I2C, and stop immediately if clock stretching times out.
    for (int bit = 7; bit >= 0; --bit)
    {
        if (!TransferI2CBit(control, static_cast<uint8>((value >> bit) & 1), 0x28))
        {
            return false;
        }
    }

    WRITE_REGISTER_UCHAR(control, 6);
    DelayI2C(1);

    // Release SDA for the ninth clock so the target can pull it low to acknowledge the byte.
    const auto clockReady   = WaitI2CClock(control, 1, 5);
    bool       acknowledged = false;

    if (clockReady)
    {
        // Sample the released data line up to eight times, with five-microsecond delays, for the target's ACK.
        for (uint32 i = 0; i < 8; ++i)
        {
            DelayI2C(5);

            if ((READ_REGISTER_UCHAR(control) & 2) == 0)
            {
                acknowledged = true;
                break;
            }
        }
    }

    WRITE_REGISTER_UCHAR(control, 6);
    DelayI2C(5);

    return clockReady && acknowledged;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::ReadI2CBit(volatile UCHAR* control, uint8& value)
{
    // Release SDA while raising SCL, then sample the target-driven data level during the high clock phase.
    const auto result = WaitI2CClock(control, 1, 5);
    DelayI2C(5);

    value = static_cast<uint8>((READ_REGISTER_UCHAR(control) >> 1) & 1);
    WRITE_REGISTER_UCHAR(control, 6);
    DelayI2C(5);

    return result;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::ReadI2CByte(volatile UCHAR* control, bool lastByte, uint8& value)
{
    value = 0;

    WRITE_REGISTER_UCHAR(control, 6);
    DelayI2C(1);

    // Clock in all eight bits from most significant to least significant order.
    for (int bit = 7; bit >= 0; --bit)
    {
        uint8 currentBit = 0;

        if (!ReadI2CBit(control, currentBit))
        {
            return false;
        }

        value = static_cast<uint8>(value | (currentBit << bit));
    }

    // ACK requests another byte; NACK on the final byte tells the target the read is complete.
    return TransferI2CBit(control, lastByte ? 1 : 0, 0x28);
}

/// <inheritdoc/>
bool NvidiaGPUAccess::SendI2CAddress(volatile UCHAR* control, uint8 address)
{
    if (!StartI2C(control))
    {
        return false;
    }

    if (WriteI2CByte(control, address))
    {
        return true;
    }

    // A failed address acknowledgement still owns an active bus transaction and must be terminated explicitly.
    StopI2C(control);

    return false;
}

/// <inheritdoc/>
bool NvidiaGPUAccess::ReadI2CRegister(volatile UCHAR* control, uint8 deviceAddress, uint8 registerAddress, uint8& value)
{
    const auto writeAddress = static_cast<uint8>(deviceAddress << 1);
    bool       result       = false;

    if (SendI2CAddress(control, writeAddress))
    {
        // Select the register in write direction, then issue a repeated START and read one byte from the same target.
        if (WriteI2CByte(control, registerAddress)
         && SendI2CAddress(control, static_cast<uint8>(writeAddress | 1)))
        {
            result = ReadI2CByte(control, true, value);
        }

        StopI2C(control);
    }

    return result;
}

/// <inheritdoc/>
NTSTATUS NvidiaGPUAccess::ReadI2CRegister(
    DeviceContext* context,
    uint8 route,
    uint8 deviceAddress,
    uint8 registerAddress,
    uint8& value)
{
    if (context == nullptr
     || route >= NvidiaI2CControllerCount
     || KeGetCurrentIrql() > APC_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    // Hold the route transaction lock across mapping lookup and the complete bit-banged bus sequence.
    AcquireMutex(context->I2CTransactionMutex);

    void* mapping = nullptr;
    auto  status  = EnsureI2CMappingLocked(context, mapping);

    if (NT_SUCCESS(status))
    {
        // Each route has an identical control byte at a fixed stride within BAR0.
        auto registerBytes = static_cast<uint8*>(mapping);
        auto control       = reinterpret_cast<volatile UCHAR*>(registerBytes + NvidiaI2CControllerOffset + route * NvidiaI2CControllerStride);

        // Convert bit-level timeout or NACK failures into one stable driver status for the IOCTL boundary.
        status = ReadI2CRegister(control, deviceAddress, registerAddress, value)
               ? STATUS_SUCCESS
               : STATUS_IO_DEVICE_ERROR;
    }

    ReleaseMutex(context->I2CTransactionMutex);

    return status;
}
