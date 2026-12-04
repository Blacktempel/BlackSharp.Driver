// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <ntstatus.h>

#include <Limits.h>

#if defined(DEBUG) && DEBUG
    /// <summary>
    /// Emits verbose driver diagnostics to the kernel debugger in debug builds.
    /// </summary>
    #define DRIVER_LOG_TRACE(...)   DbgPrintEx(DPFLTR_TYPE::DPFLTR_IHVDRIVER_ID, DPFLTR_TRACE_LEVEL, __VA_ARGS__)

    /// <summary>
    /// Emits informational driver diagnostics to the kernel debugger in debug builds.
    /// </summary>
    #define DRIVER_LOG_INFO(...)    DbgPrintEx(DPFLTR_TYPE::DPFLTR_IHVDRIVER_ID, DPFLTR_INFO_LEVEL , __VA_ARGS__)

    /// <summary>
    /// Emits driver failures to the kernel debugger in debug builds.
    /// </summary>
    #define DRIVER_LOG_ERROR(...)   DbgPrintEx(DPFLTR_TYPE::DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL, __VA_ARGS__)
#else
    /// <summary>
    /// Compiles trace logging out of non-debug builds.
    /// </summary>
    #define DRIVER_LOG_TRACE(...) static_cast<void>(0)

    /// <summary>
    /// Compiles informational logging out of non-debug builds.
    /// </summary>
    #define DRIVER_LOG_INFO(...)  static_cast<void>(0)

    /// <summary>
    /// Compiles error logging out of non-debug builds.
    /// </summary>
    #define DRIVER_LOG_ERROR(...) static_cast<void>(0)
#endif

/// <summary>
/// Retrieves the compile-time element count of a fixed-size array.
/// </summary>
/// <returns>The value produced by const array size.</returns>
template<uint32 N, class T>
constexpr uint32 constArraySize(T (&)[N])
{
    return N;
}

/// <summary>
/// Determines whether a fixed-size array contains the requested value.
/// </summary>
/// <param name="values">The values used by the operation.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
template<typename T, uint32 N>
constexpr bool ContainsValue(const T (&values)[N], T value)
{
    for (uint32 index = 0; index < N; ++index)
    {
        if (values[index] == value)
        {
            return true;
        }
    }

    return false;
}

/// <summary>
/// Determines whether the requested bit flag is set.
/// </summary>
/// <param name="flags">The active option or access flags.</param>
/// <param name="flag">The flag to test.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
template<typename T>
bool hasFlag(T flags, T flag)
{
    return (static_cast<uint64>(flags) & static_cast<uint64>(flag)) != 0;
}

/// <summary>
/// Reads the current high-resolution kernel performance counter.
/// </summary>
/// <returns>The value produced by get high resolution timestamp.</returns>
inline uint64 getHighResolutionTimestamp()
{
    return static_cast<uint64>(KeQueryPerformanceCounter(nullptr).QuadPart);
}

/// <summary>
/// Calculates elapsed time in nanoseconds from high-resolution timestamps.
/// </summary>
/// <param name="startTimestamp">The start timestamp used by the operation.</param>
/// <param name="endTimestamp">The end timestamp used by the operation.</param>
/// <returns>The value produced by get elapsed nanoseconds.</returns>
inline uint64 getElapsedNanoseconds(uint64 startTimestamp, uint64 endTimestamp)
{
    if (endTimestamp < startTimestamp)
    {
        return 0;
    }

    LARGE_INTEGER frequency = { 0 };

    KeQueryPerformanceCounter(&frequency);

    if (frequency.QuadPart <= 0)
    {
        return 0;
    }

    const uint64 elapsedTicks = endTimestamp - startTimestamp;

    return (elapsedTicks * 1'000'000'000ull) / static_cast<uint64>(frequency.QuadPart);
}

/// <summary>
/// Calculates elapsed nanoseconds from a starting timestamp to the current performance counter.
/// </summary>
/// <param name="startTimestamp">The starting performance-counter value.</param>
/// <returns>The elapsed interval in nanoseconds, or zero when the counter state is invalid.</returns>
inline uint64 getElapsedNanoseconds(uint64 startTimestamp)
{
    return getElapsedNanoseconds(startTimestamp, getHighResolutionTimestamp());
}

/// <summary>
/// Copies a byte range with overlap handling and clears the destination when validation fails.
/// </summary>
/// <param name="dest">The destination buffer.</param>
/// <param name="destSize">The writable destination size, in bytes.</param>
/// <param name="src">The source buffer.</param>
/// <param name="count">The number of bytes to copy.</param>
/// <returns>An NTSTATUS code that describes success or the encountered validation failure.</returns>
inline NTSTATUS kernel_memcpy_s(
    void* dest,
    size_t destSize,
    const void* src,
    size_t count)
{
    if (dest == nullptr)
    {
        return STATUS_INVALID_PARAMETER_1;
    }

    if (src == nullptr)
    {
        RtlZeroMemory(dest, destSize);

        return STATUS_INVALID_PARAMETER_2;
    }

    if (count > destSize)
    {
        RtlZeroMemory(dest, destSize);

        return STATUS_BUFFER_TOO_SMALL;
    }

    if (count > 0)
    {
        const auto srcBytes  = static_cast<const uint8*>(src);
        auto       destBytes = static_cast<uint8*>(dest);

        if ((srcBytes < destBytes && (srcBytes + count) > destBytes)
         || (destBytes < srcBytes && (destBytes + count) > srcBytes))
        {
            RtlMoveMemory(dest, src, count);
        }
        else
        {
            RtlCopyMemory(dest, src, count);
        }
    }

    return STATUS_SUCCESS;
}

/// <summary>
/// Delays execution for a microsecond interval using an IRQL-appropriate kernel primitive.
/// </summary>
/// <param name="microseconds">The requested delay, in microseconds.</param>
inline void sleepUs(uint32 microseconds)
{
    if (KeGetCurrentIrql() >= APC_LEVEL)
    {
        // High-IRQL callers cannot block, so busy-wait on the current processor.
        KeStallExecutionProcessor(microseconds);
    }
    else
    {
        LARGE_INTEGER delay;
        delay.QuadPart = -10LL * microseconds;

        // At passive IRQL, yield the thread for the requested relative interval.
        KeDelayExecutionThread(MODE::KernelMode, FALSE, &delay);
    }
}

/// <summary>
/// Delays execution for a millisecond interval through the shared IRQL-aware microsecond helper.
/// </summary>
/// <param name="milliseconds">The requested delay, in milliseconds.</param>
inline void sleepMs(uint32 milliseconds)
{
    return sleepUs(milliseconds * 1000);
}
