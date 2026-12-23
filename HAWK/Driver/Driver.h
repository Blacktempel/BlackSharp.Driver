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

#include <IOCTL.h>

/// <summary>
/// Owns the HAWK control device, deferred hardware subsystems, session lifecycle, and published initialization state.
/// </summary>
class Driver
{
public:
    /// <summary>
    /// Creates and publishes the singleton HAWK control device.
    /// </summary>
    /// <param name="driver">The Windows driver object that receives dispatch and unload callbacks.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    static NTSTATUS Create(_In_ PDRIVER_OBJECT driver);

    /// <summary>
    /// Unloads the singleton driver instance and releases every initialized subsystem.
    /// </summary>
    /// <param name="driver">The driver used by the operation.</param>
    _Function_class_(DRIVER_UNLOAD)
    _IRQL_requires_(PASSIVE_LEVEL)
    static void Destroy(_In_ PDRIVER_OBJECT driver);

    /// <summary>
    /// Registers a newly opened file object. Its session starts uninitialized.
    /// </summary>
    /// <param name="fileObject">The file object receiving the open request.</param>
    /// <returns>Success or the status that rejected the open.</returns>
    _IRQL_requires_(PASSIVE_LEVEL)
    static NTSTATUS OpenFile(_In_ PFILE_OBJECT fileObject);

    /// <summary>
    /// Releases the open count for a file object, after outstanding requests finish.
    /// </summary>
    /// <param name="fileObject">The file object receiving the close request, or null.</param>
    _IRQL_requires_(PASSIVE_LEVEL)
    static void CloseFile(_In_opt_ PFILE_OBJECT fileObject);

    /// <summary>
    /// Temporarily blocks new opens if only the requesting file object is open.
    /// </summary>
    /// <param name="fileObject">The requesting file object. Its session must be uninitialized.</param>
    /// <returns>Success or the status that rejected the preparation.</returns>
    _IRQL_requires_(PASSIVE_LEVEL)
    static NTSTATUS PrepareForStop(_In_ PFILE_OBJECT fileObject);

    /// <summary>
    /// Marks the file session as closed. Releases its controller state and any NVIDIA monitoring reference.
    /// </summary>
    /// <param name="fileObject">The file object receiving cleanup, or null.</param>
    _IRQL_requires_(PASSIVE_LEVEL)
    static void CleanupSession(_In_opt_ PFILE_OBJECT fileObject);

    /// <summary>
    /// Initializes deferred subsystems as needed. Attaches at most one NVIDIA monitoring reference to the file object.
    /// </summary>
    /// <param name="fileObject">The file object requesting a session.</param>
    /// <param name="result">Receives the structured initialization result.</param>
    _IRQL_requires_(PASSIVE_LEVEL)
    static void InitializeForSession(_In_ PFILE_OBJECT fileObject, _Out_ HAWKInitializationResult& result);

    /// <summary>
    /// Checks the file object's session marker.
    /// </summary>
    /// <param name="fileObject">The file object to inspect, or null.</param>
    /// <returns>True if the file object has an attached session.</returns>
    static bool HasInitializedSession(_In_opt_ PFILE_OBJECT fileObject);

    /// <summary>
    /// Determines whether deferred subsystem initialization completed successfully.
    /// </summary>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool IsInitialized();

    /// <summary>
    /// Initializes deferred hardware-access subsystems in dependency order.
    /// </summary>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS Initialize();

    /// <summary>
    /// Cleans up every deferred subsystem while preserving the published control device.
    /// </summary>
    void CleanupSubsystems();

    /// <summary>
    /// Copies current initialization state into the public protocol structure.
    /// </summary>
    /// <param name="result">Receives the structured initialization result.</param>
    void CopyInitializationResult(_Out_ HAWKInitializationResult& result) const;

    /// <summary>
    /// Records an initialization failure in driver state and the Windows System event log.
    /// </summary>
    /// <param name="stage">The stage that failed.</param>
    /// <param name="status">The native status returned by the stage.</param>
    void RecordInitializationFailure(HAWKInitializationStage stage, NTSTATUS status);

    /// <summary>
    /// Transitions the driver to unloading state and removes all subsystem, link and device resources.
    /// </summary>
    void Cleanup();

private:
    /// <summary>
    /// Checks the stop preparation duration under the initialization mutex.
    /// </summary>
    /// <returns>True if a stop preparation still blocks new sessions.</returns>
    bool IsStopPreparationActive() const;

    /// <summary>
    /// Singleton driver state referenced by static dispatch lifecycle entry points.
    /// </summary>
    static Driver* instance;

    /// <summary>
    /// Owning Windows driver object.
    /// </summary>
    PDRIVER_OBJECT driverObject        = nullptr;

    /// <summary>
    /// Published HAWK control device object.
    /// </summary>
    PDEVICE_OBJECT deviceObject        = nullptr;

    /// <summary>
    /// Whether the DOS-device symbolic link must be removed during cleanup.
    /// </summary>
    bool           symbolicLinkCreated = false;

    /// <summary>
    /// Serializes file admission and lifecycle changes.
    /// </summary>
    KMUTEX          initializationMutex = { };

    /// <summary>
    /// Counts file objects from successful creation to close.
    /// </summary>
    ULONG           openFileCount = 0;

    /// <summary>
    /// Stores the performance-counter deadline for stop preparation.
    /// </summary>
    uint64          stopPreparationDeadline = 0;

    /// <summary>
    /// Stores the current initialization state.
    /// </summary>
    volatile LONG  initializationState = static_cast<LONG>(HAWKInitializationState::Uninitialized);

    /// <summary>
    /// Stores the stage completed or failed most recently.
    /// </summary>
    HAWKInitializationStage initializationStage = HAWKInitializationStage::None;

    /// <summary>
    /// Stores the status returned by the last initialization attempt.
    /// </summary>
    NTSTATUS        initializationStatus = STATUS_SUCCESS;

    /// <summary>
    /// Stores the number of full initialization attempts.
    /// </summary>
    uint32          initializationAttempt = 0;
};
