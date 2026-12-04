// SPDX-License-Identifier: MPL-2.0

#include <ntifs.h>

#include <Storage/StorageSmartAccess.h>
#include <Storage/StorageSmartPacket.h>
#include <Core/KernelUniquePtr.h>
#include <Core/SynchronousIoRequest.h>

#include <ntdddisk.h>
#include <ntddscsi.h>
#include <ntddstor.h>
#include <srb.h>

namespace
{
    /// <summary>
    /// Defines the maximum accepted physical disk number.
    /// </summary>
    constexpr ULONG MaximumDiskNumber = 4095;

    /// <summary>
    /// The pending wait limit in seconds for each storage request.
    /// </summary>
    constexpr ULONG RequestTimeoutSeconds = 5;

    /// <summary>
    /// Identifies the miniport control code for reading SMART attributes.
    /// </summary>
    constexpr ULONG ReadAttributesControlCode = 0x001B0502;

    /// <summary>
    /// Identifies the miniport control code for reading SMART thresholds.
    /// </summary>
    constexpr ULONG ReadThresholdsControlCode = 0x001B0503;

    /// <summary>
    /// Carries the legacy miniport control header and one ATA SMART sector.
    /// </summary>
    struct SmartMiniportRequest
    {
        SRB_IO_CONTROL Control;
        UCHAR          Payload[sizeof(SENDCMDOUTPARAMS) - 1 + sizeof(StorageSmartPacket::Data)];
    };

    /// <summary>
    /// Sends a device-control request to the supplied device and waits for completion.
    /// </summary>
    /// <param name="device">The disk device object.</param>
    /// <param name="code">The storage control code.</param>
    /// <param name="input">The optional input buffer.</param>
    /// <param name="inputLength">The input buffer size.</param>
    /// <param name="output">The output buffer.</param>
    /// <param name="outputLength">The output buffer size.</param>
    /// <param name="returned">Receives the returned byte count.</param>
    /// <returns>The completed request status.</returns>
    NTSTATUS QueryDisk(PDEVICE_OBJECT device, ULONG code, void* input, ULONG inputLength,
        void* output, ULONG outputLength, ULONG_PTR& returned)
    {
        KEVENT event;
        IO_STATUS_BLOCK ioStatus = { 0 };
        KeInitializeEvent(&event, NotificationEvent, FALSE);

        auto* irp = IoBuildDeviceIoControlRequest(code, device, input, inputLength,
            output, outputLength, FALSE, &event, &ioStatus);

        if (irp == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        const auto status = SynchronousIoRequest::Send(device, irp, event, ioStatus, RequestTimeoutSeconds);

        returned = NT_SUCCESS(status) ? ioStatus.Information : 0;
        return status;
    }
}

/// <inheritdoc/>
NTSTATUS StorageSmartAccess::HandleReadIoctl(void* buffer, ULONG inputLength, ULONG outputLength,
    ULONG_PTR& information)
{
    information = 0;

    if (KeGetCurrentIrql() != PASSIVE_LEVEL || buffer == nullptr
     || inputLength < FIELD_OFFSET(StorageSmartPacket, Data)
     || outputLength < sizeof(StorageSmartPacket))
    {
        return STATUS_INVALID_PARAMETER;
    }

    auto* packet = static_cast<StorageSmartPacket*>(buffer);

    if (packet->Size != sizeof(StorageSmartPacket)
     || packet->Version != StorageSmartPacket::PacketVersion
     || packet->DiskNumber > MaximumDiskNumber
     || (packet->Feature != READ_ATTRIBUTES && packet->Feature != READ_THRESHOLDS))
    {
        return STATUS_INVALID_PARAMETER;
    }

    constexpr WCHAR DiskPrefix[] = L"\\Device\\Harddisk";
    constexpr WCHAR DiskSuffix[] = L"\\Partition0";

    WCHAR path[RTL_NUMBER_OF(DiskPrefix) + 10 + RTL_NUMBER_OF(DiskSuffix)] = { 0 };
    RtlCopyMemory(path, DiskPrefix, sizeof(DiskPrefix) - sizeof(WCHAR));

    SIZE_T position = RTL_NUMBER_OF(DiskPrefix) - 1;

    WCHAR digits[10] = { 0 };
    SIZE_T digitCount = 0;

    auto diskNumber = packet->DiskNumber;

    // Collect the decimal digits from least significant to most significant.
    do
    {
        digits[digitCount++] = static_cast<WCHAR>(L'0' + diskNumber % 10);

        diskNumber /= 10;
    }
    while (diskNumber != 0);

    // Append the digits in display order to form the disk device path.
    while (digitCount != 0)
    {
        path[position++] = digits[--digitCount];
    }

    RtlCopyMemory(path + position, DiskSuffix, sizeof(DiskSuffix));

    UNICODE_STRING deviceName;
    RtlInitUnicodeString(&deviceName, path);

    PFILE_OBJECT   fileObject = nullptr;
    PDEVICE_OBJECT diskDevice = nullptr;

    // Open the disk path for read access and obtain its file and device objects.
    auto status = IoGetDeviceObjectPointer(&deviceName, FILE_READ_DATA, &fileObject, &diskDevice);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    SCSI_ADDRESS address = { 0 };
    ULONG_PTR returned = 0;

    // Query the disk's SCSI address, including its path ID, target ID and logical unit number.
    status = QueryDisk(diskDevice, IOCTL_SCSI_GET_ADDRESS, nullptr, 0,
        &address, sizeof(address), returned);

    if (!NT_SUCCESS(status) || returned < sizeof(address) || address.Length != sizeof(address))
    {
        ObDereferenceObject(fileObject);
        return NT_SUCCESS(status) ? STATUS_INVALID_DEVICE_STATE : status;
    }

    STORAGE_PROPERTY_QUERY propertyQuery = { };
    propertyQuery.PropertyId = StorageAdapterProperty;
    propertyQuery.QueryType  = PropertyStandardQuery;

    STORAGE_ADAPTER_DESCRIPTOR adapter = { 0 };

    // Query the storage adapter descriptor for the supported SRB format.
    status = QueryDisk(diskDevice, IOCTL_STORAGE_QUERY_PROPERTY, &propertyQuery,
        sizeof(propertyQuery), &adapter, sizeof(adapter), returned);

    // Require support for legacy SCSI_REQUEST_BLOCK requests.
    if (!NT_SUCCESS(status)
     || returned <= FIELD_OFFSET(STORAGE_ADAPTER_DESCRIPTOR, SrbType)
     || adapter.SrbType != SRB_TYPE_SCSI_REQUEST_BLOCK)
    {
        ObDereferenceObject(fileObject);
        return NT_SUCCESS(status) ? STATUS_NOT_SUPPORTED : status;
    }

    // Hold a separate reference to the base device for the SCSI request.
    PDEVICE_OBJECT portDevice = IoGetDeviceAttachmentBaseRef(diskDevice);
    ObDereferenceObject(fileObject);

    if (portDevice == nullptr)
    {
        return STATUS_NOT_FOUND;
    }

    KernelUniquePtr<SmartMiniportRequest> request(new SmartMiniportRequest());

    if (!request)
    {
        ObDereferenceObject(portDevice);

        return STATUS_INSUFFICIENT_RESOURCES;
    }

    request->Control.HeaderLength = sizeof(SRB_IO_CONTROL);

    RtlCopyMemory(request->Control.Signature, "SCSIDISK", sizeof(request->Control.Signature));

    request->Control.Timeout     = RequestTimeoutSeconds;
    request->Control.ControlCode = packet->Feature == READ_ATTRIBUTES
        ? ReadAttributesControlCode : ReadThresholdsControlCode;
    request->Control.Length      = sizeof(request->Payload);

    // The miniport request uses the same payload buffer for the ATA command and its response.
    auto* command = reinterpret_cast<SENDCMDINPARAMS*>(request->Payload);
    command->irDriveRegs.bCommandReg = SMART_CMD;
    command->bDriveNumber = address.TargetId;

    KernelUniquePtr<SCSI_REQUEST_BLOCK> srb(new SCSI_REQUEST_BLOCK());

    if (!srb)
    {
        ObDereferenceObject(portDevice);

        return STATUS_INSUFFICIENT_RESOURCES;
    }

    srb->Length             = sizeof(SCSI_REQUEST_BLOCK);
    srb->Function           = SRB_FUNCTION_IO_CONTROL;
    srb->PathId             = address.PathId;
    srb->TargetId           = address.TargetId;
    srb->Lun                = address.Lun;
    srb->SrbFlags           = SRB_FLAGS_DATA_IN | SRB_FLAGS_NO_QUEUE_FREEZE | SRB_FLAGS_NO_KEEP_AWAKE;
    srb->TimeOutValue       = RequestTimeoutSeconds;
    srb->DataBuffer         = &request->Control;
    srb->DataTransferLength = sizeof(SmartMiniportRequest);

    KEVENT event;
    IO_STATUS_BLOCK ioStatus = { 0 };

    KeInitializeEvent(&event, NotificationEvent, FALSE);

    // Build a synchronous SCSI IRP for the base device with the miniport request as its buffer.
    auto* irp = IoBuildSynchronousFsdRequest(IRP_MJ_SCSI, portDevice,
        &request->Control, sizeof(SmartMiniportRequest), nullptr, &event, &ioStatus);

    if (irp == nullptr)
    {
        ObDereferenceObject(portDevice);

        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Attach the SRB to the IRP's next stack location.
    IoGetNextIrpStackLocation(irp)->Parameters.Scsi.Srb = srb.Get();

    //Record the IRP as the SRB's original request.
    srb->OriginalRequest = irp;

    status = SynchronousIoRequest::Send(portDevice, irp, event, ioStatus, RequestTimeoutSeconds);

    ObDereferenceObject(portDevice);

    auto* result = reinterpret_cast<SENDCMDOUTPARAMS*>(request->Payload);

    // Check the IRP status, SRB status, miniport return code, SMART status and transfer size.
    if (!NT_SUCCESS(status)
     || SRB_STATUS(srb->SrbStatus) != SRB_STATUS_SUCCESS
     || request->Control.ReturnCode != 0
     || result->DriverStatus.bDriverError != SMART_NO_ERROR
     || srb->DataTransferLength < sizeof(SmartMiniportRequest))
    {
        return NT_SUCCESS(status) ? STATUS_IO_DEVICE_ERROR : status;
    }

    // Copy the SMART sector data to the output packet and return the completed size.
    RtlCopyMemory(packet->Data, result->bBuffer, sizeof(packet->Data));
    information = sizeof(StorageSmartPacket);

    return STATUS_SUCCESS;
}
