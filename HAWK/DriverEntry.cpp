// SPDX-License-Identifier: MPL-2.0

#include <Driver.h>

/// <summary>
/// Declares the WDM entry point invoked by the Windows kernel when HAWK is loaded.
/// </summary>
extern "C" DRIVER_INITIALIZE DriverEntry;

/// <summary>
/// Creates the HAWK control device and its deferred-initialization state.
/// </summary>
/// <param name="driver">The driver used by the operation.</param>
/// <param name="registryPath">The registry path used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
_Use_decl_annotations_
NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING registryPath)
{
    // Initialize the down-level pool-zeroing support before any driver allocation can occur.
    ExInitializeDriverRuntime(0);

    UNREFERENCED_PARAMETER(registryPath);

    // Delegate all device creation and rollback handling to the singleton driver lifecycle object.
    return Driver::Create(driver);
}
