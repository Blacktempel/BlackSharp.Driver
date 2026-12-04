// SPDX-License-Identifier: MPL-2.0

#include <Core/SmbiosTable.h>

#include <aux_klib.h>

namespace
{
    /// <summary>
    /// Identifies the Windows raw SMBIOS provider.
    /// </summary>
    constexpr ULONG SmbiosProvider = 'RSMB';

    /// <summary>
    /// Defines the maximum firmware-query allocation size of four MiB.
    /// </summary>
    constexpr ULONG MaximumSmbiosTableBytes = 4 * 1024 * 1024;

    /// <summary>
    /// Defines the Windows raw SMBIOS wrapper length in bytes.
    /// </summary>
    constexpr ULONG SmbiosWrapperBytes = 8;

    /// <summary>
    /// Locates the unaligned structure stream length inside the Windows wrapper.
    /// </summary>
    constexpr ULONG SmbiosLengthOffset = 4;

    /// <summary>
    /// Tags the owned SMBIOS query allocation.
    /// </summary>
    constexpr ULONG SmbiosPoolTag = 'FcEH';
}

/// <inheritdoc/>
SmbiosTable::SmbiosTable()
    : _Buffer(nullptr)
    , _Length(0)
    , _Status(STATUS_INVALID_DEVICE_STATE)
{
    if (KeGetCurrentIrql() != PASSIVE_LEVEL)
    {
        return;
    }

    _Status = AuxKlibInitialize();

    if (!NT_SUCCESS(_Status))
    {
        return;
    }

    ULONG required = 0;
    auto status    = AuxKlibGetSystemFirmwareTable(SmbiosProvider, 0, nullptr, 0, &required);

    if ((status != STATUS_BUFFER_TOO_SMALL && !NT_SUCCESS(status))
     || required <= SmbiosWrapperBytes || required > MaximumSmbiosTableBytes)
    {
        _Status = STATUS_NOT_FOUND;
        return;
    }

#pragma warning(push)
#pragma warning(disable: 4996)
    _Buffer = static_cast<uint8*>(ExAllocatePoolWithTag(NonPagedPoolNx, required, SmbiosPoolTag));
#pragma warning(pop)

    if (_Buffer == nullptr)
    {
        _Status = STATUS_INSUFFICIENT_RESOURCES;
        return;
    }

    ULONG returned = required;

    _Status = AuxKlibGetSystemFirmwareTable(SmbiosProvider, 0, _Buffer, required, &returned);

    if (!NT_SUCCESS(_Status))
    {
        return;
    }

    if (returned <= SmbiosWrapperBytes || returned > required)
    {
        _Status = STATUS_NOT_FOUND;
        return;
    }

    // Copy the wrapper's unaligned length before checking it against the returned bytes.
    uint32 length = 0;
    RtlCopyMemory(&length, _Buffer + SmbiosLengthOffset, sizeof(length));

    if (length == 0 || length > returned - SmbiosWrapperBytes)
    {
        _Status = STATUS_NOT_FOUND;
        return;
    }

    _Length = length;
}

/// <inheritdoc/>
SmbiosTable::~SmbiosTable()
{
    if (_Buffer != nullptr)
    {
        ExFreePoolWithTag(_Buffer, SmbiosPoolTag);
    }
}

/// <inheritdoc/>
const uint8* SmbiosTable::Data() const
{
    return _Length != 0 ? _Buffer + SmbiosWrapperBytes : nullptr;
}

/// <inheritdoc/>
uint32 SmbiosTable::Length() const
{
    return _Length;
}

/// <inheritdoc/>
NTSTATUS SmbiosTable::Status() const
{
    return _Status;
}
