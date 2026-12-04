// SPDX-License-Identifier: MPL-2.0

#include <ntddk.h>
#include <new>

/// <summary>
/// Tags allocations made through the global kernel-mode new operators for pool diagnostics.
/// </summary>
constexpr auto KERNEL_NEW_TAG = 'weNK';

#pragma warning(push)
#pragma warning(disable: 28251 28196 6387)

/// <summary>
/// Allocates a nonpaged kernel buffer for the scalar C++ allocation operator.
/// </summary>
/// <param name="size">The SMBus transfer size or protocol selector.</param>
void* __cdecl operator new(size_t size)
{
    if (size == 0)
    {
        size = 1;
    }

    // Allocate from nonpaged pool because callers may retain C++ objects across operations that cannot tolerate paging.
    return ExAllocatePoolZero(NonPagedPoolNx, size, KERNEL_NEW_TAG);
}

/// <summary>
/// Allocates a nonpaged kernel buffer for the array C++ allocation operator.
/// </summary>
void* __cdecl operator new[](size_t size)
{
    if (size == 0)
    {
        size = 1;
    }

    // Keep array allocations nonpaged as well, so both global allocation forms obey the same kernel lifetime rules.
    return ExAllocatePoolZero(NonPagedPoolNx, size, KERNEL_NEW_TAG);
}

void __cdecl operator delete(void* ptr) noexcept
{
    if (ptr != nullptr)
    {
        // Return scalar allocations to the same tagged kernel pool used by operator new.
        ExFreePoolWithTag(ptr, KERNEL_NEW_TAG);
    }
}

/// <summary>
/// Releases an array allocated by the kernel array allocation operator.
/// </summary>
void __cdecl operator delete[](void* ptr) noexcept
{
    if (ptr != nullptr)
    {
        // Return array allocations to the tagged nonpaged pool.
        ExFreePoolWithTag(ptr, KERNEL_NEW_TAG);
    }
}

void __cdecl operator delete(void* ptr, size_t) noexcept
{
    if (ptr != nullptr)
    {
        // Sized scalar deletion uses the same pool contract; the compiler-supplied size is not needed by the kernel.
        ExFreePoolWithTag(ptr, KERNEL_NEW_TAG);
    }
}

void __cdecl operator delete[](void* ptr, size_t) noexcept
{
    if (ptr != nullptr)
    {
        // Sized array deletion mirrors the unsized array path and releases the original tagged allocation.
        ExFreePoolWithTag(ptr, KERNEL_NEW_TAG);
    }
}

#pragma warning(pop)
