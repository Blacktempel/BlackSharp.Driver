// SPDX-License-Identifier: MPL-2.0

#include <ntifs.h>

#include <ACPI/AcpiThermalAccess.h>
#include <Core/SynchronousIoRequest.h>
#include <Driver/AccessPolicy.h>
#include <KernelUniquePtr.h>

#include <poclass.h>

namespace
{
    /// <summary>
    /// Identifies the device interface class for Windows thermal zones.
    /// </summary>
    constexpr GUID ThermalZoneInterfaceGuid = { 0x4AFA3D51, 0x74A7, 0x11D0, { 0xBE, 0x5E, 0x00, 0xA0, 0xC9, 0x06, 0x28, 0x57 } };

    /// <summary>
    /// Limits the device-interface name accepted from user mode to 512 UTF-16 code units.
    /// </summary>
    constexpr uint32 MaximumPathLength = 512;

    /// <summary>
    /// Locates CurrentTemperature in the extended thermal-information response.
    /// </summary>
    constexpr uint32 CurrentTemperatureOffset = 16;

    /// <summary>
    /// Accommodates the extended thermal-information response used by current Windows releases.
    /// </summary>
    constexpr uint32 InformationBufferLength = 256;

    /// <summary>
    /// The pending wait limit in seconds for one thermal-zone request.
    /// </summary>
    constexpr ULONG RequestTimeoutSeconds = 2;

    /// <summary>
    /// Rejects temperatures below minus 100 degrees Celsius.
    /// </summary>
    constexpr uint32 MinimumDecikelvin = 1731;

    /// <summary>
    /// Rejects temperatures above 200 degrees Celsius.
    /// </summary>
    constexpr uint32 MaximumDecikelvin = 4731;

    /// <summary>
    /// Owns the completion event, status and request buffers for a synchronous ACPI query.
    /// </summary>
    struct AcpiThermalRequestContext
    {
        /// <summary>
        /// Signals completion of a pending ACPI device-control request.
        /// </summary>
        KEVENT Event;

        /// <summary>
        /// Receives the final status and returned byte count.
        /// </summary>
        IO_STATUS_BLOCK Status;

        /// <summary>
        /// Receives the complete thermal-zone information response.
        /// </summary>
        UCHAR Information[InformationBufferLength];

        /// <summary>
        /// Supplies an immediate temperature-read request.
        /// </summary>
        THERMAL_WAIT_READ WaitRead;

        /// <summary>
        /// Receives the direct temperature-read response.
        /// </summary>
        ULONG Temperature;
    };

    /// <summary>
    /// Sends a synchronous device-control request to an ACPI thermal-zone stack.
    /// </summary>
    /// <param name="device">The resolved top-level thermal-zone device object.</param>
    /// <param name="file">The file object obtained with the device object.</param>
    /// <param name="code">The thermal-zone device-control code.</param>
    /// <param name="input">An optional request buffer in nonpaged memory.</param>
    /// <param name="inputLength">The number of input bytes.</param>
    /// <param name="output">The result buffer in nonpaged memory.</param>
    /// <param name="outputLength">The output capacity in bytes.</param>
    /// <param name="context">The nonpaged completion context.</param>
    /// <returns>The completed NTSTATUS value.</returns>
    NTSTATUS SendThermalIoctl(
        PDEVICE_OBJECT device,
        PFILE_OBJECT file,
        ULONG code,
        void* input,
        ULONG inputLength,
        void* output,
        ULONG outputLength,
        AcpiThermalRequestContext& context)
    {
        KeInitializeEvent(&context.Event, NotificationEvent, FALSE);
        context.Status = {};

        auto request = IoBuildDeviceIoControlRequest(
            code,
            device,
            input,
            inputLength,
            output,
            outputLength,
            FALSE,
            &context.Event,
            &context.Status);

        if (request == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        IoGetNextIrpStackLocation(request)->FileObject = file;

        return SynchronousIoRequest::Send(device, request, context.Event, context.Status, RequestTimeoutSeconds);
    }

    /// <summary>
    /// Validates the format of a Win32 interface lookup name.
    /// </summary>
    /// <param name="path">The null-terminated interface path.</param>
    /// <param name="characterCount">The number of UTF-16 code units including the terminator.</param>
    /// <returns>Whether the name has the Win32 interface prefix and exactly one trailing null.</returns>
    bool IsInterfaceLookupName(const WCHAR* path, uint32 characterCount)
    {
        constexpr uint32 PrefixLength = 4;

        if (characterCount <= PrefixLength + 1
         || path[0] != L'\\'
         || path[1] != L'\\'
         || path[2] != L'?'
         || path[3] != L'\\'
         || path[characterCount - 1] != L'\0')
        {
            return false;
        }

        // Check the interface name for an embedded terminator.
        for (uint32 index = PrefixLength; index < characterCount - 1; ++index)
        {
            if (path[index] == L'\0')
            {
                return false;
            }
        }

        return true;
    }

    /// <summary>
    /// Finds an enabled thermal interface by its complete symbolic name.
    /// </summary>
    /// <param name="physicalDevice">The optional PDO whose registrations are searched.</param>
    /// <param name="lookupName">The symbolic name to match, compared case-insensitively.</param>
    /// <param name="names">Owns the list of interface names returned by Plug and Play.</param>
    /// <param name="matchedName">Receives the matching name backed by the list.</param>
    /// <returns>The query status or <c>STATUS_OBJECT_NAME_NOT_FOUND</c> if the interface is absent.</returns>
    NTSTATUS FindActiveThermalZone(
        PDEVICE_OBJECT physicalDevice,
        const UNICODE_STRING& lookupName,
        KernelUniquePtr<WCHAR>& names,
        UNICODE_STRING& matchedName)
    {
        PZZWSTR nameList = nullptr;
        const auto status = IoGetDeviceInterfaces(&ThermalZoneInterfaceGuid, physicalDevice, 0, &nameList);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        names = KernelUniquePtr<WCHAR>(nameList, [](WCHAR* list) { ExFreePool(list); });
        UNICODE_STRING entryName = {};

        // Compare each complete symbolic name in the list of enabled interfaces.
        for (auto entry = nameList; *entry != L'\0'; entry += entryName.Length / sizeof(WCHAR) + 1)
        {
            const auto entryStatus = RtlInitUnicodeStringEx(&entryName, entry);

            if (!NT_SUCCESS(entryStatus))
            {
                return entryStatus;
            }

            if (RtlEqualUnicodeString(&entryName, &lookupName, TRUE))
            {
                matchedName = entryName;
                return STATUS_SUCCESS;
            }
        }

        return STATUS_OBJECT_NAME_NOT_FOUND;
    }

    /// <summary>
    /// Holds the lookup name and result of a thermal-zone open in system thread context.
    /// </summary>
    struct ThermalZoneOpenContext
    {
        /// <summary>
        /// Identifies the interface to find in the active thermal-zone list.
        /// </summary>
        UNICODE_STRING LookupName;

        /// <summary>
        /// Receives the status of the interface lookup, open or device verification.
        /// </summary>
        NTSTATUS Status;

        /// <summary>
        /// Holds the file object reference for the verified interface.
        /// </summary>
        PFILE_OBJECT File;

        /// <summary>
        /// Holds the top device object associated with the file object reference.
        /// </summary>
        PDEVICE_OBJECT Device;

        /// <summary>
        /// Signals that the system worker has finished opening the interface.
        /// </summary>
        KEVENT Completed;
    };

    /// <summary>
    /// Opens a registered thermal interface. Verifies the exact name against the opened stack's base device.
    /// </summary>
    /// <param name="context">Supplies the lookup name. Receives the verified file and device objects.</param>
    /// <returns>The status of the lookup, open or device verification.</returns>
    NTSTATUS OpenThermalZone(ThermalZoneOpenContext& context)
    {
        KernelUniquePtr<WCHAR> interfaces;
        UNICODE_STRING interfaceName = {};

        auto status = FindActiveThermalZone(nullptr, context.LookupName, interfaces, interfaceName);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Open the symbolic name returned by Plug and Play.
        PFILE_OBJECT file = nullptr;
        PDEVICE_OBJECT device = nullptr;

        status = IoGetDeviceObjectPointer(&interfaceName, FILE_READ_DATA, &file, &device);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Check that the opened stack still exposes this exact enabled interface.
        auto physicalDevice = IoGetDeviceAttachmentBaseRef(device);

        KernelUniquePtr<WCHAR> deviceInterfaces;
        UNICODE_STRING registeredName = {};

        status = FindActiveThermalZone(physicalDevice, interfaceName, deviceInterfaces, registeredName);
        ObDereferenceObject(physicalDevice);

        if (!NT_SUCCESS(status))
        {
            ObDereferenceObject(file);
            return status;
        }

        context.File   = file;
        context.Device = device;

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Opens the thermal zone in a system thread. Signals completion of the lookup.
    /// </summary>
    /// <param name="ioObject">The HAWK device object associated with the work item.</param>
    /// <param name="context">The thermal-zone lookup context.</param>
    /// <param name="workItem">The completed work item to release.</param>
    void NTAPI OpenThermalZoneWorker(PVOID ioObject, PVOID context, PIO_WORKITEM workItem)
    {
        UNREFERENCED_PARAMETER(ioObject);

        auto request = static_cast<ThermalZoneOpenContext*>(context);

        request->Status = OpenThermalZone(*request);
        IoFreeWorkItem(workItem);

        KeSetEvent(&request->Completed, IO_NO_INCREMENT, FALSE);
    }
}

/// <inheritdoc/>
NTSTATUS AcpiThermalAccess::HandleTemperatureReadIoctl(PIRP irp, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
{
    information = 0;

    if (KeGetCurrentIrql() != PASSIVE_LEVEL)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    const auto accessStatus = DriverAccessPolicy::ValidateIoctlAccess(irp, FILE_READ_ACCESS);

    if (!NT_SUCCESS(accessStatus))
    {
        return accessStatus;
    }

    // Validate the size and alignment of the UTF-16 lookup name.
    if (buffer == nullptr
     || inputLength < sizeof(WCHAR) * 5
     || inputLength > MaximumPathLength * sizeof(WCHAR)
     || (inputLength % sizeof(WCHAR)) != 0)
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (outputLength < sizeof(ULONG))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    auto path = static_cast<WCHAR*>(buffer);
    const auto characterCount = static_cast<uint32>(inputLength / sizeof(WCHAR));

    if (!IsInterfaceLookupName(path, characterCount))
    {
        return STATUS_INVALID_PARAMETER;
    }

    // Normalize the Win32 prefix for comparison with the PnP names.
    path[1] = L'?';

    ThermalZoneOpenContext open = {};

    RtlInitUnicodeString(&open.LookupName, path);
    KeInitializeEvent(&open.Completed, NotificationEvent, FALSE);

    // Enumerate and resolve the interface in a system thread with the global device namespace.
    auto workItem = IoAllocateWorkItem(IoGetCurrentIrpStackLocation(irp)->DeviceObject);

    if (workItem == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    IoQueueWorkItemEx(workItem, OpenThermalZoneWorker, DelayedWorkQueue, &open);
    KeWaitForSingleObject(&open.Completed, Executive, KernelMode, FALSE, nullptr);

    if (!NT_SUCCESS(open.Status))
    {
        return open.Status;
    }

    KernelUniquePtr<FILE_OBJECT> file(open.File, [](PFILE_OBJECT object) { ObDereferenceObject(object); });
    auto device = open.Device;

    if (!file || device == nullptr)
    {
        return STATUS_INVALID_DEVICE_STATE;
    }

    KernelUniquePtr<AcpiThermalRequestContext> context(new AcpiThermalRequestContext);

    if (!context)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Query the extended thermal-information structure.
    auto status = SendThermalIoctl(device, file.Get(), IOCTL_THERMAL_QUERY_INFORMATION, nullptr, 0, context->Information, sizeof(context->Information), *context);

    if (status == STATUS_IO_TIMEOUT)
    {
        return status;
    }

    ULONG temperature = 0;

    if (NT_SUCCESS(status)
     && context->Status.Information >= CurrentTemperatureOffset + sizeof(temperature)
     && context->Status.Information <= sizeof(context->Information))
    {
        RtlCopyMemory(&temperature, context->Information + CurrentTemperatureOffset, sizeof(temperature));
    }

    if (temperature < MinimumDecikelvin || temperature > MaximumDecikelvin)
    {
        // Some thermal stacks expose only the direct read operation, so try it before rejecting the zone.
        context->WaitRead.Timeout = 0;
        context->Temperature      = 0;

        // The direct read operation is not guaranteed to be supported by all thermal stacks, so accept a failure here.
        status = SendThermalIoctl(device, file.Get(), IOCTL_THERMAL_READ_TEMPERATURE,
            &context->WaitRead, sizeof(context->WaitRead), &context->Temperature, sizeof(context->Temperature), *context);

        temperature = NT_SUCCESS(status) && context->Status.Information == sizeof(temperature)
            ? context->Temperature
            : 0;
    }

    if (temperature < MinimumDecikelvin || temperature > MaximumDecikelvin)
    {
        return NT_SUCCESS(status) ? STATUS_NOT_SUPPORTED : status;
    }

    *static_cast<ULONG*>(buffer) = temperature;
    information = sizeof(temperature);

    return STATUS_SUCCESS;
}
