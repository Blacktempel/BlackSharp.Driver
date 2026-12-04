// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <ntintsafe.h>
#include <ntstrsafe.h>

/// <summary>
/// Tags nonpaged allocations owned by <see cref="KernelBasicString"/> for kernel pool diagnostics.
/// </summary>
constexpr auto KERNELBASICSTRING_TAG = 'weNK';

/// <summary>
/// Owns a kernel-allocated string with checked allocation sizes and a maximum character capacity.
/// </summary>
template<typename CharT>
class KernelBasicString
{
public:
    /// <summary>
    /// Initializes a new <c>KernelBasicString</c> instance.
    /// </summary>
    KernelBasicString(const KernelBasicString&)            = delete;

    /// <summary>
    /// Prevents copy assignment because this type owns its kernel allocation exclusively.
    /// </summary>
    /// <returns>The value produced by operator =.</returns>
    KernelBasicString& operator=(const KernelBasicString&) = delete;

    /// <summary>
    /// Initializes a new <c>KernelBasicString</c> instance.
    /// </summary>
    KernelBasicString()
        : m_buffer(nullptr), m_length(0), m_capacity(0)
    {
    }

    /// <summary>
    /// Releases resources held by the <c>KernelBasicString</c> instance.
    /// </summary>
    ~KernelBasicString()
    {
        if (m_buffer)
        {
            ExFreePoolWithTag(m_buffer, KERNELBASICSTRING_TAG);
        }
    }

    /// <summary>
    /// Checks the source length, reserves storage and replaces the current null-terminated contents.
    /// </summary>
    /// <param name="str">The str used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool Set(const CharT* str)
    {
        if (!str)
        {
            return false;
        }

        size_t len = 0;

        if (!TryGetStringLength(str, len))
        {
            return false;
        }

        size_t requiredCapacity = 0;
        size_t copySize         = 0;

        if (!NT_SUCCESS(RtlSizeTAdd(len, 1, &requiredCapacity))
         || !NT_SUCCESS(RtlSizeTMult(len, sizeof(CharT), &copySize))
         || !Reserve(requiredCapacity))
        {
            return false;
        }

        RtlMoveMemory(m_buffer, str, copySize);

        m_buffer[len] = 0;
        m_length      = len;

        return true;
    }

    /// <summary>
    /// Ensures that the string owns capacity for the requested number of characters, including the terminator.
    /// </summary>
    /// <param name="newCapacity">The new capacity used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool Reserve(size_t newCapacity)
    {
        if (newCapacity <= m_capacity)
        {
            return true;
        }

        if (newCapacity > MaximumCapacity)
        {
            return false;
        }

        size_t allocationSize = 0;

        if (!NT_SUCCESS(RtlSizeTMult(newCapacity, sizeof(CharT), &allocationSize)))
        {
            return false;
        }

        size_t currentSize = 0;

        if (m_buffer)
        {
            size_t currentCapacity = 0;

            if (!NT_SUCCESS(RtlSizeTAdd(m_length, 1, &currentCapacity))
             || currentCapacity > newCapacity
             || !NT_SUCCESS(RtlSizeTMult(currentCapacity, sizeof(CharT), &currentSize)))
            {
                return false;
            }
        }

        // Allocate string storage from nonpaged pool because the object may be used by kernel callbacks.
        auto newBuffer = static_cast<CharT*>(ExAllocatePoolZero(
            NonPagedPoolNx,
            allocationSize,
            KERNELBASICSTRING_TAG));

        if (!newBuffer)
        {
            return false;
        }

        if (m_buffer)
        {
            RtlCopyMemory(newBuffer, m_buffer, currentSize);
            ExFreePoolWithTag(m_buffer, KERNELBASICSTRING_TAG);
        }

        m_buffer   = newBuffer;
        m_capacity = newCapacity;

        return true;
    }

    /// <summary>
    /// Checks the source length and appends its characters, preserving sources inside the current buffer during reallocation.
    /// </summary>
    /// <param name="str">The str used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool Append(const CharT* str)
    {
        if (!str)
        {
            return false;
        }

        size_t len = 0;

        if (!TryGetStringLength(str, len))
        {
            return false;
        }

        bool   sourceInCurrentBuffer = false;
        size_t sourceOffset          = 0;

        if (m_buffer)
        {
            const auto bufferAddress = reinterpret_cast<ULONG_PTR>(m_buffer);
            const auto sourceAddress = reinterpret_cast<ULONG_PTR>(str);

            if (sourceAddress >= bufferAddress)
            {
                const ULONG_PTR byteOffset        = sourceAddress - bufferAddress;
                size_t          currentLengthSize = 0;

                if (!NT_SUCCESS(RtlSizeTMult(m_length, sizeof(CharT), &currentLengthSize)))
                {
                    return false;
                }

                if (byteOffset <= currentLengthSize
                 && byteOffset % sizeof(CharT) == 0)
                {
                    sourceOffset = static_cast<size_t>(byteOffset / sizeof(CharT));

                    if (len > m_length - sourceOffset)
                    {
                        return false;
                    }

                    sourceInCurrentBuffer = true;
                }
            }
        }

        size_t newLength        = 0;
        size_t requiredCapacity = 0;
        size_t copyCharacters   = 0;
        size_t copySize         = 0;

        if (!NT_SUCCESS(RtlSizeTAdd(m_length, len, &newLength))
         || !NT_SUCCESS(RtlSizeTAdd(newLength, 1, &requiredCapacity))
         || !NT_SUCCESS(RtlSizeTAdd(len, 1, &copyCharacters))
         || !NT_SUCCESS(RtlSizeTMult(copyCharacters, sizeof(CharT), &copySize))
         || !Reserve(requiredCapacity))
        {
            return false;
        }

        if (sourceInCurrentBuffer)
        {
            str = m_buffer + sourceOffset;
        }

        RtlMoveMemory(m_buffer + m_length, str, copySize);
        m_length = newLength;

        return true;
    }

    /// <summary>
    /// Returns a stable null-terminated view of the current contents.
    /// </summary>
    /// <returns>The value produced by c str.</returns>
    const CharT* c_str() const
    {
        static const CharT empty = 0;

        return m_buffer ? m_buffer : &empty;
    }

    /// <summary>
    /// Returns the number of characters excluding the null terminator.
    /// </summary>
    /// <returns>The value produced by length.</returns>
    size_t length() const
    {
        return m_length;
    }

    /// <summary>
    /// Determines whether the string contains no characters.
    /// </summary>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool empty() const
    {
        return m_length == 0;
    }

    /// <summary>
    /// Resets the logical string length while retaining the allocated capacity.
    /// </summary>
    void clear()
    {
        if (m_buffer)
        {
            m_buffer[0] = 0;
            m_length    = 0;
        }
    }

private:
    /// <summary>
    /// Caps allocated character capacity at the limit accepted by the kernel safe-string routines.
    /// </summary>
    static constexpr size_t MaximumCapacity = static_cast<size_t>(NTSTRSAFE_MAX_CCH);

    /// <summary>
    /// Reserves one character from <see cref="MaximumCapacity"/> for the null terminator.
    /// </summary>
    static constexpr size_t MaximumLength   = MaximumCapacity - 1;

    /// <summary>
    /// Owns the null-terminated nonpaged character buffer, or is null before allocation.
    /// </summary>
    CharT* m_buffer;

    /// <summary>
    /// Tracks the number of characters currently stored, excluding the null terminator.
    /// </summary>
    size_t m_length;

    /// <summary>
    /// Tracks the allocated character count, including space for the null terminator.
    /// </summary>
    size_t m_capacity;

    /// <summary>
    /// Finds the source terminator within the maximum supported string length.
    /// </summary>
    /// <param name="str">The str used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    static bool TryGetStringLength(const CharT* str, size_t& length)
    {
        length = 0;

        if (!str)
        {
            return false;
        }

        while (length < MaximumLength)
        {
            if (str[length] == 0)
            {
                return true;
            }

            ++length;
        }

        return false;
    }
};

/// <summary>
/// Defines the native string type alias.
/// </summary>
using string  = KernelBasicString<char>;

/// <summary>
/// Defines the native wstring type alias.
/// </summary>
using wstring = KernelBasicString<wchar_t>;
