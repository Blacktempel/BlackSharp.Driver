// SPDX-License-Identifier: MPL-2.0

#include <Driver.h>
#include <Core.h>
#include <Device.h>
#include <CPU/CPUAccess.h>
#include <EmbeddedController/EmbeddedControllerAccess.h>
#include <EmbeddedController/LenovoLegionEcAccess.h>
#include <Driver/HardwareAccessSynchronization.h>
#include <GPU/AmdGPUAccess.h>
#include <GPU/NvidiaGPUAccess.h>
#include <Network/AquantiaThermalAccess.h>
#include <SMBusManager.h>
#include <SuperIO/SuperIOManager.h>

#include <IOCTL.h>

#include <ntiologc.h>
#include <wdmsec.h>

/// <inheritdoc/>
Driver* Driver::instance = nullptr;

/// <inheritdoc/>
SMBusManager* g_SMBusManager = nullptr;

namespace
{
    /// <summary>
    /// Stores the kernel namespace name used when creating the HAWK control device.
    /// </summary>
    UNICODE_STRING g_DeviceName       = RTL_CONSTANT_STRING(L"\\Device\\HAWK");

    /// <summary>
    /// Stores the DOS-device link through which user mode opens the HAWK control device.
    /// </summary>
    UNICODE_STRING g_SymbolicLinkName = RTL_CONSTANT_STRING(L"\\DosDevices\\HAWK");

    /// <summary>
    /// The marker for an admitted file object that has not initialized its session.
    /// </summary>
    ULONG g_UninitializedFileContextMarker = 0;

    /// <summary>
    /// The marker for a file object with an attached NVIDIA monitoring reference.
    /// </summary>
    ULONG g_InitializedFileContextMarker = 0;

    /// <summary>
    /// The marker for a file object that has started cleanup.
    /// </summary>
    ULONG g_ClosedFileContextMarker = 0;

    /// <summary>
    /// Sets the number of seconds before an unused stop preparation expires.
    /// </summary>
    constexpr uint64 StopPreparationDurationSeconds = 10;

    /// <summary>
    /// Identifies the HAWK device interface class published to Plug and Play consumers.
    /// </summary>
    /// <remarks>
    /// Private HAWK device setup class used only by IoCreateDeviceSecure for
    /// per-class security overrides. This must not reuse a system setup class.
    /// </remarks>
    constexpr GUID g_DeviceClassGuid =
    {
        0xDA46F693,
        0xE520,
        0x4F72,
        { 0xAC, 0x33, 0x9C, 0xB9, 0x1F, 0x5F, 0x79, 0x10 }
    };

    /// <summary>
    /// Carries structured HAWK initialization failure data in a System event-log entry.
    /// </summary>
    struct InitializationErrorDump
    {
        ULONG Version;
        ULONG Stage;
        ULONG Attempt;
    };

    /// <summary>
    /// Retrieves a stable Event Viewer insertion string for an initialization stage.
    /// </summary>
    /// <param name="stage">The initialization stage used by the operation.</param>
    /// <returns>The stage-qualified HAWK name.</returns>
    PCWSTR GetInitializationErrorName(HAWKInitializationStage stage)
    {
        switch (stage)
        {
            case HAWKInitializationStage::CreateDevice:
                return L"HAWK/CreateDevice";
            case HAWKInitializationStage::CreateSymbolicLink:
                return L"HAWK/CreateSymbolicLink";
            case HAWKInitializationStage::NvidiaInitialize:
                return L"HAWK/NvidiaInitialize";
            case HAWKInitializationStage::AllocateSMBusManager:
                return L"HAWK/AllocateSMBusManager";
            case HAWKInitializationStage::AllocateSuperIOManager:
                return L"HAWK/AllocateSuperIOManager";
            case HAWKInitializationStage::NvidiaOpenSession:
                return L"HAWK/NvidiaOpenSession";
            default:
                return L"HAWK/UnknownInitializationStage";
        }
    }

    /// <summary>
    /// Writes an initialization failure through the I/O manager error-log facility.
    /// </summary>
    /// <param name="driverObject">The driver object associated with the failure.</param>
    /// <param name="stage">The initialization stage that failed.</param>
    /// <param name="status">The native status returned by the stage.</param>
    /// <param name="attempt">The full initialization attempt number.</param>
    void WriteInitializationErrorLogEntry(
        PDRIVER_OBJECT driverObject,
        HAWKInitializationStage stage,
        NTSTATUS status,
        uint32 attempt)
    {
        const InitializationErrorDump dump =
        {
            HAWK_INITIALIZATION_RESULT_VERSION,
            static_cast<ULONG>(stage),
            attempt,
        };

        constexpr auto dumpOffset   = sizeof(IO_ERROR_LOG_PACKET) - sizeof(ULONG);
        constexpr auto stringOffset = dumpOffset + sizeof(InitializationErrorDump);

        static_assert(ERROR_LOG_MAXIMUM_SIZE <= MAXUCHAR, "I/O error-log packets must fit in UCHAR.");

        UNICODE_STRING insertionString;

        RtlInitUnicodeString(&insertionString, GetInitializationErrorName(stage));

        const auto packetSize = stringOffset + insertionString.Length + sizeof(WCHAR);

        if (packetSize > ERROR_LOG_MAXIMUM_SIZE)
        {
            return;
        }

        // Allocate an I/O-manager-owned error-log packet large enough for the structured dump and stage name.
        auto packet = static_cast<PIO_ERROR_LOG_PACKET>(
            IoAllocateErrorLogEntry(driverObject, static_cast<UCHAR>(packetSize)));

        if (packet == nullptr)
        {
            return;
        }

        RtlZeroMemory(packet, packetSize);

        packet->ErrorCode        = status == STATUS_INSUFFICIENT_RESOURCES
                                 ? IO_ERR_INSUFFICIENT_RESOURCES
                                 : IO_ERR_DRIVER_ERROR;
        packet->FinalStatus      = status;
        packet->UniqueErrorValue = static_cast<ULONG>(stage);

        const auto dumpCopyStatus = kernel_memcpy_s(packet->DumpData, sizeof(dump), &dump, sizeof(dump));

        const auto insertionBuffer     = reinterpret_cast<PWCHAR>(reinterpret_cast<PUCHAR>(packet) + stringOffset);
        const auto insertionBufferSize = packetSize - stringOffset;

        const auto stringCopyStatus    = kernel_memcpy_s(
            insertionBuffer,
            insertionBufferSize,
            insertionString.Buffer,
            insertionString.Length);

        if (!NT_SUCCESS(dumpCopyStatus) || !NT_SUCCESS(stringCopyStatus))
        {
            // Submit the base error information even if optional diagnostic payload construction failed.
            IoWriteErrorLogEntry(packet);

            return;
        }

        insertionBuffer[insertionString.Length / sizeof(WCHAR)] = L'\0';

        packet->DumpDataSize    = static_cast<USHORT>(sizeof(dump));
        packet->NumberOfStrings = 1;
        packet->StringOffset    = static_cast<USHORT>(stringOffset);

        // Transfer the completed diagnostic packet to the Windows system event log.
        IoWriteErrorLogEntry(packet);
    }
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Driver::Create(PDRIVER_OBJECT driver)
{
    // WDM exposes one process-lifetime Driver instance; static storage avoids allocation failure during DriverEntry.
    static Driver staticDriver;

    instance = &staticDriver;

    instance->driverObject = driver;

    return instance->Initialize();
}

/// <inheritdoc/>
_Use_decl_annotations_
void Driver::Destroy(PDRIVER_OBJECT driver)
{
    UNREFERENCED_PARAMETER(driver);

    if (instance != nullptr)
    {
        // Cleanup is idempotent for partially initialized state and is also used by initialization failure paths.
        instance->Cleanup();
    }
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Driver::OpenFile(PFILE_OBJECT fileObject)
{
    if (instance == nullptr || fileObject == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    KeWaitForSingleObject(&instance->initializationMutex, Executive, KernelMode, FALSE, nullptr);

    NTSTATUS status = STATUS_SUCCESS;

    if (instance->initializationState == static_cast<LONG>(HAWKInitializationState::Unloading))
    {
        status = STATUS_DELETE_PENDING;
    }
    else if (instance->IsStopPreparationActive())
    {
        status = STATUS_DEVICE_BUSY;
    }
    else if (instance->openFileCount == MAXULONG)
    {
        status = STATUS_INTEGER_OVERFLOW;
    }
    else
    {
        InterlockedExchangePointer(&fileObject->FsContext, &g_UninitializedFileContextMarker);

        ++instance->openFileCount;
    }

    KeReleaseMutex(&instance->initializationMutex, FALSE);

    return status;
}

/// <inheritdoc/>
_Use_decl_annotations_
void Driver::CloseFile(PFILE_OBJECT fileObject)
{
    if (instance == nullptr || fileObject == nullptr)
    {
        return;
    }

    KeWaitForSingleObject(&instance->initializationMutex, Executive, KernelMode, FALSE, nullptr);

    const auto context = InterlockedExchangePointer(&fileObject->FsContext, nullptr);

    if (context == &g_UninitializedFileContextMarker
     || context == &g_InitializedFileContextMarker
     || context == &g_ClosedFileContextMarker)
    {
        --instance->openFileCount;
    }

    // Keep the stop deadline in force, after the management file closes.
    KeReleaseMutex(&instance->initializationMutex, FALSE);
}

/// <inheritdoc/>
_Use_decl_annotations_
NTSTATUS Driver::PrepareForStop(PFILE_OBJECT fileObject)
{
    if (instance == nullptr || fileObject == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    KeWaitForSingleObject(&instance->initializationMutex, Executive, KernelMode, FALSE, nullptr);

    const auto context = InterlockedCompareExchangePointer(&fileObject->FsContext, nullptr, nullptr);
    NTSTATUS   status  = STATUS_SUCCESS;

    if (instance->initializationState == static_cast<LONG>(HAWKInitializationState::Unloading))
    {
        status = STATUS_DELETE_PENDING;
    }
    else if (context != &g_UninitializedFileContextMarker)
    {
        status = STATUS_INVALID_DEVICE_STATE;
    }
    else if (instance->openFileCount != 1 || instance->IsStopPreparationActive())
    {
        status = STATUS_DEVICE_BUSY;
    }
    else
    {
        LARGE_INTEGER frequency = { };
        const auto    timestamp = static_cast<uint64>(KeQueryPerformanceCounter(&frequency).QuadPart);

        instance->stopPreparationDeadline = timestamp + (static_cast<uint64>(frequency.QuadPart) * StopPreparationDurationSeconds);
    }

    KeReleaseMutex(&instance->initializationMutex, FALSE);

    return status;
}

/// <inheritdoc/>
_Use_decl_annotations_
void Driver::CleanupSession(PFILE_OBJECT fileObject)
{
    if (instance == nullptr || fileObject == nullptr)
    {
        return;
    }

    // Close the file session under the initialization mutex.
    // The previous marker identifies the owned reference.
    KeWaitForSingleObject(&instance->initializationMutex, Executive, KernelMode, FALSE, nullptr);

    const auto previousContext = InterlockedCompareExchangePointer(&fileObject->FsContext, nullptr, nullptr);

    if (previousContext != &g_UninitializedFileContextMarker && previousContext != &g_InitializedFileContextMarker)
    {
        KeReleaseMutex(&instance->initializationMutex, FALSE);

        return;
    }

    InterlockedExchangePointer(&fileObject->FsContext, &g_ClosedFileContextMarker);
    KeReleaseMutex(&instance->initializationMutex, FALSE);

    // Release per-file hardware state outside the initialization mutex.
    CpuAccess::CleanupSession(fileObject);

    if (previousContext == &g_InitializedFileContextMarker)
    {
        EmbeddedControllerAccess::CleanupSession(fileObject);
        LenovoLegionEcAccess::CleanupSession(fileObject);
        NvidiaGPUAccess::CloseSession();
    }
}

/// <inheritdoc/>
_Use_decl_annotations_
void Driver::InitializeForSession(PFILE_OBJECT fileObject, HAWKInitializationResult& result)
{
    if (instance == nullptr)
    {
        RtlZeroMemory(&result, sizeof(result));

        result.Size    = sizeof(result);
        result.Version = HAWK_INITIALIZATION_RESULT_VERSION;
        result.State   = HAWKInitializationState::Failed;
        result.Stage   = HAWKInitializationStage::None;
        result.Status  = STATUS_INVALID_DEVICE_STATE;

        return;
    }

    // Serialize deferred initialization with file session cleanup.
    KeWaitForSingleObject(&instance->initializationMutex, Executive, KernelMode, FALSE, nullptr);

    if (instance->initializationState == static_cast<LONG>(HAWKInitializationState::Unloading))
    {
        instance->CopyInitializationResult(result);
        result.Status = STATUS_DELETE_PENDING;

        KeReleaseMutex(&instance->initializationMutex, FALSE);

        return;
    }

    const auto context = InterlockedCompareExchangePointer(&fileObject->FsContext, nullptr, nullptr);

    if (context == &g_ClosedFileContextMarker || context == &g_InitializedFileContextMarker)
    {
        instance->CopyInitializationResult(result);

        if (context == &g_ClosedFileContextMarker)
        {
            result.Status = STATUS_FILE_CLOSED;
        }

        KeReleaseMutex(&instance->initializationMutex, FALSE);

        return;
    }

    if (context != &g_UninitializedFileContextMarker || instance->IsStopPreparationActive())
    {
        instance->CopyInitializationResult(result);
        result.Status = context != &g_UninitializedFileContextMarker ? STATUS_INVALID_DEVICE_STATE : STATUS_DEVICE_BUSY;

        KeReleaseMutex(&instance->initializationMutex, FALSE);

        return;
    }

    if (instance->initializationState == static_cast<LONG>(HAWKInitializationState::Initialized))
    {
        // Attach this file handle to the already initialized NVIDIA monitoring infrastructure.
        const auto status = NvidiaGPUAccess::OpenSession();

        instance->CopyInitializationResult(result);

        if (NT_SUCCESS(status))
        {
            InterlockedExchangePointer(&fileObject->FsContext, &g_InitializedFileContextMarker);
        }
        else
        {
            result.Stage  = HAWKInitializationStage::NvidiaOpenSession;
            result.Status = status;

            WriteInitializationErrorLogEntry(
                instance->driverObject,
                result.Stage,
                status,
                instance->initializationAttempt);
        }

        KeReleaseMutex(&instance->initializationMutex, FALSE);

        return;
    }

    // A failed attempt releases all deferred resources before entering this path, making an explicit retry safe.
    instance->CleanupSubsystems();

    instance->initializationAttempt++;
    instance->initializationStage  = HAWKInitializationStage::None;
    instance->initializationStatus = STATUS_PENDING;

    // Publish the initializing state atomically so lock-free readiness checks cannot observe a stale terminal state.
    InterlockedExchange(
        &instance->initializationState,
        static_cast<LONG>(HAWKInitializationState::Initializing));

    NTSTATUS status = STATUS_SUCCESS;

    HAWKInitializationStage stage  = HAWKInitializationStage::NvidiaInitialize;

    // Initialize each deferred subsystem.
    do
    {
        // Register NVIDIA display and power notifications before any monitoring session is opened.
        status = NvidiaGPUAccess::Initialize(instance->driverObject, instance->deviceObject);

        if (!NT_SUCCESS(status))
        {
            break;
        }

        stage = HAWKInitializationStage::AllocateSMBusManager;
        g_SMBusManager = new SMBusManager();

        if (g_SMBusManager == nullptr)
        {
            status = STATUS_INSUFFICIENT_RESOURCES;
            break;
        }

        // SMBus discovery may temporarily enable controller decoding and transfers restoration ownership to manager
        // entries.
        const auto start = getHighResolutionTimestamp();

        // Enumerate PCI and Super I/O SMBus controllers and retain any reversible configuration changes.
        const auto smbusCount = g_SMBusManager->DetectSMBuses();

        const auto detectionTimeNs = getElapsedNanoseconds(start);

        auto detectionTimeUs = detectionTimeNs == 0 ? 0 : detectionTimeNs / 1'000;
        auto detectionTimeMs = detectionTimeNs == 0 ? 0 : detectionTimeNs / 1'000'000;

        UNREFERENCED_PARAMETER(start);
        UNREFERENCED_PARAMETER(smbusCount);
        UNREFERENCED_PARAMETER(detectionTimeNs);
        UNREFERENCED_PARAMETER(detectionTimeUs);
        UNREFERENCED_PARAMETER(detectionTimeMs);

        DRIVER_LOG_INFO(
            "SMBus detection complete. Found %u controller(s). Time: %llu ns (%llu us, %llu ms)\n",
            smbusCount,
            static_cast<unsigned long long>(detectionTimeNs),
            static_cast<unsigned long long>(detectionTimeUs),
            static_cast<unsigned long long>(detectionTimeMs));

        stage = HAWKInitializationStage::AllocateSuperIOManager;

        // Mainboard probing remains deferred to its IOCTL because entering Super I/O configuration mode is intrusive.
        g_SuperIOManager = new SuperIOManager();

        if (g_SuperIOManager == nullptr)
        {
            status = STATUS_INSUFFICIENT_RESOURCES;
            break;
        }

        stage  = HAWKInitializationStage::NvidiaOpenSession;
        status = NvidiaGPUAccess::OpenSession();
    }
    while (false);

    if (NT_SUCCESS(status))
    {
        instance->initializationStage  = HAWKInitializationStage::Complete;
        instance->initializationStatus = STATUS_SUCCESS;

        // Publish global readiness. Attach the first file session under the same lock.
        InterlockedExchange(
            &instance->initializationState,
            static_cast<LONG>(HAWKInitializationState::Initialized));

        InterlockedExchangePointer(&fileObject->FsContext, &g_InitializedFileContextMarker);
    }
    else
    {
        instance->CleanupSubsystems();
        instance->RecordInitializationFailure(stage, status);
    }

    instance->CopyInitializationResult(result);

    // Release the initialization lock only after the complete structured result is stable.
    KeReleaseMutex(&instance->initializationMutex, FALSE);
}

/// <inheritdoc/>
_Use_decl_annotations_
bool Driver::HasInitializedSession(PFILE_OBJECT fileObject)
{
    return fileObject != nullptr
        && InterlockedCompareExchangePointer(&fileObject->FsContext, nullptr, nullptr) == &g_InitializedFileContextMarker;
}

/// <inheritdoc/>
bool Driver::IsInitialized()
{
    // Read the initialization state atomically without changing it.
    return instance != nullptr
        && InterlockedCompareExchange(
            &instance->initializationState,
            static_cast<LONG>(HAWKInitializationState::Initialized),
            static_cast<LONG>(HAWKInitializationState::Initialized))
        == static_cast<LONG>(HAWKInitializationState::Initialized);
}

/// <inheritdoc/>
bool Driver::IsStopPreparationActive() const
{
    return stopPreparationDeadline != 0 && getHighResolutionTimestamp() < stopPreparationDeadline;
}

/// <inheritdoc/>
NTSTATUS Driver::Initialize()
{
    // Initialize the mutex that serializes deferred initialization, retries, result reads and unload.
    KeInitializeMutex(&initializationMutex, 0);

    // These initializers only establish fixed synchronization and optional platform helpers. Hardware-facing
    // operations remain unreachable until the explicit deferred initialization request succeeds.
    // Initialize global locks shared by raw I/O-port, PCI and firmware transactions.
    HardwareAccessSynchronization::Initialize();

    // Initialize CPU-access serialization and optional ACPI firmware-table support.
    CpuAccess::Initialize();

    // Initialize AMD GPU access synchronization; no GPU hardware is touched at this stage.
    AmdGPUAccess::Initialize();

    // Cache only adapter interface identities; MMIO mappings remain scoped to individual requests.
    AquantiaThermalAccess::Initialize();

    // Create the control device with an administrator/system ACL before any user-visible symbolic link exists.
    auto status = IoCreateDeviceSecure(
        driverObject,
        0,
        &g_DeviceName,
        HAWK_DEVICE_TYPE,
        FILE_DEVICE_SECURE_OPEN,
        FALSE,
        &SDDL_DEVOBJ_SYS_ALL_ADM_ALL,
        &g_DeviceClassGuid,
        &deviceObject
    );

    if (!NT_SUCCESS(status))
    {
        RecordInitializationFailure(HAWKInitializationStage::CreateDevice, status);

        return status;
    }

    // IOCTL packet structures are exchanged through one I/O-manager-owned nonpaged system buffer.
    deviceObject->Flags |= DO_BUFFERED_IO;

#pragma warning(push)
#pragma warning(disable : 28175) // Legacy WDM drivers initialize DRIVER_OBJECT dispatch and unload members directly.

    // Begin with a safe rejecting dispatch table, then opt in only the IRP majors this control device supports.
    for (int i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; ++i)
    {
#pragma warning(suppress : 28168) // The generic unsupported handler covers every unimplemented IRP major function.

        driverObject->MajorFunction[i] = Device::DispatchUnsupported;
    }

    driverObject->MajorFunction[IRP_MJ_CREATE]         = Device::DispatchCreate;
    driverObject->MajorFunction[IRP_MJ_CLOSE]          = Device::DispatchClose;
    driverObject->MajorFunction[IRP_MJ_CLEANUP]        = Device::DispatchCleanup;
    driverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = Device::DispatchIoctl;

    driverObject->DriverUnload = Destroy;

#pragma warning(pop)

    // Publish the control device before initializing the hardware subsystems.
    status = IoCreateSymbolicLink(&g_SymbolicLinkName, &g_DeviceName);

    if (!NT_SUCCESS(status))
    {
        RecordInitializationFailure(HAWKInitializationStage::CreateSymbolicLink, status);

        // Roll back the unpublished control device when its user-visible symbolic link cannot be created.
        IoDeleteDevice(deviceObject);
        deviceObject = nullptr;

        return status;
    }

    symbolicLinkCreated = true;

    // Allow opens on the control device.
    deviceObject->Flags &= ~DO_DEVICE_INITIALIZING;

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
void Driver::CleanupSubsystems()
{
    // Disable asynchronous GPU users before releasing any storage used by hardware requests.
    // Stop notifications and wait for outstanding NVIDIA register borrowers before unmapping GPU apertures.
    NvidiaGPUAccess::Cleanup();

    // Restore and release any embedded-controller session that survived a client disconnect.
    EmbeddedControllerAccess::Cleanup();
    LenovoLegionEcAccess::Cleanup();

    if (g_SMBusManager != nullptr)
    {
        // SMBus destructors restore any PCI configuration decoding that discovery temporarily changed.
        delete g_SMBusManager;
        g_SMBusManager = nullptr;
    }

    if (g_SuperIOManager != nullptr)
    {
        // Release discovered Super I/O controllers and their associated nonpaged descriptors.
        delete g_SuperIOManager;
        g_SuperIOManager = nullptr;
    }
}

/// <inheritdoc/>
_Use_decl_annotations_
void Driver::CopyInitializationResult(HAWKInitializationResult& result) const
{
    result.Size    = sizeof(result);
    result.Version = HAWK_INITIALIZATION_RESULT_VERSION;
    result.State   = static_cast<HAWKInitializationState>(initializationState);
    result.Stage   = initializationStage;
    result.Status  = initializationStatus;
    result.Attempt = initializationAttempt;
}

/// <inheritdoc/>
void Driver::RecordInitializationFailure(HAWKInitializationStage stage, NTSTATUS status)
{
    initializationStage  = stage;
    initializationStatus = status;
    // Publish failure only after the detailed stage and status fields have been stored.
    InterlockedExchange(&initializationState, static_cast<LONG>(HAWKInitializationState::Failed));

    WriteInitializationErrorLogEntry(driverObject, stage, status, initializationAttempt);
}

/// <inheritdoc/>
void Driver::Cleanup()
{
    // Exclude new initialization and result snapshots while global subsystem state is dismantled.
    KeWaitForSingleObject(&initializationMutex, Executive, KernelMode, FALSE, nullptr);

    // Publish unloading atomically before making any hardware subsystem unavailable.
    InterlockedExchange(&initializationState, static_cast<LONG>(HAWKInitializationState::Unloading));

    initializationStatus = STATUS_DELETE_PENDING;

    CleanupSubsystems();

    AquantiaThermalAccess::Cleanup();

    // Release the lifecycle lock after all deferred subsystem state has been destroyed.
    KeReleaseMutex(&initializationMutex, FALSE);

    if (symbolicLinkCreated)
    {
        // Remove the user-visible name before deleting the underlying device object.
        // Remove the user-visible DOS-device link before deleting its backing control device.
        IoDeleteSymbolicLink(&g_SymbolicLinkName);
        symbolicLinkCreated = false;
    }

    if (deviceObject != nullptr)
    {
        // Delete the WDM control device after it can no longer be reached through the symbolic link.
        IoDeleteDevice(deviceObject);
        deviceObject = nullptr;
    }

}
