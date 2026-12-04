// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

/// <summary>
/// Owns a kernel allocation and releases it through the configured deleter.
/// </summary>
/// <remarks>
/// Uses the kernel <c>operator delete</c> implementation by default and accepts a custom deleter for allocations
/// that require a different release routine.
/// </remarks>
template<typename T>
class KernelUniquePtr
{
public:
    /// <summary>
    /// Defines the native deleter type alias.
    /// </summary>
    using Deleter = void (*)(T* ptr);

    /// <summary>
    /// Takes ownership of a raw pointer and an optional custom deleter.
    /// </summary>
    /// <param name="ptr">The pointer whose ownership is transferred to this instance.</param>
    /// <param name="deleter">The optional routine used to release <paramref name="ptr"/>.</param>
    explicit KernelUniquePtr(T* ptr = nullptr, Deleter deleter = nullptr) noexcept
        : _ptr(ptr)
        , _deleter(deleter)
    {
    }

    /// <summary>
    /// Transfers ownership from another <c>KernelUniquePtr</c>.
    /// </summary>
    /// <param name="other">The instance whose pointer and deleter are transferred.</param>
    KernelUniquePtr(KernelUniquePtr&& other) noexcept
        : _ptr(other._ptr)
        , _deleter(other._deleter)
    {
        other._ptr     = nullptr;
        other._deleter = nullptr;
    }

    /// <summary>
    /// Releases the current pointer and transfers ownership from another instance.
    /// </summary>
    /// <param name="other">The instance whose pointer and deleter are transferred.</param>
    /// <returns>A reference to this instance.</returns>
    KernelUniquePtr& operator=(KernelUniquePtr&& other) noexcept
    {
        if (this != &other)
        {
            Reset();

            _ptr           = other._ptr;
            _deleter       = other._deleter;
            other._ptr     = nullptr;
            other._deleter = nullptr;
        }

        return *this;
    }

    /// <summary>
    /// Releases and returns the owned pointer to the caller.
    /// </summary>
    /// <returns>A reference to this empty instance.</returns>
    KernelUniquePtr& operator=(decltype(nullptr)) noexcept
    {
        Reset();

        return *this;
    }

    /// <summary>
    /// Releases resources held by the <c>KernelUniquePtr</c> instance.
    /// </summary>
    ~KernelUniquePtr()
    {
        Reset();
    }

    /// <summary>
    /// Prevents copy construction because ownership is exclusive.
    /// </summary>
    KernelUniquePtr(const KernelUniquePtr&)            = delete;

    /// <summary>
    /// Prevents copy assignment because ownership is exclusive.
    /// </summary>
    /// <returns>A reference to this instance.</returns>
    KernelUniquePtr& operator=(const KernelUniquePtr&) = delete;

    /// <summary>
    /// Dereferences the owned pointer.
    /// </summary>
    /// <returns>A reference to the owned object.</returns>
    T& operator*() const noexcept
    {
        return *_ptr;
    }

    /// <summary>
    /// Provides member access to the owned object.
    /// </summary>
    /// <returns>The owned pointer.</returns>
    T* operator->() const noexcept
    {
        return _ptr;
    }

    /// <summary>
    /// Indicates whether this instance owns a pointer.
    /// </summary>
    /// <returns><see langword="true"/> when a pointer is owned; otherwise, <see langword="false"/>.</returns>
    explicit operator bool() const noexcept
    {
        return _ptr != nullptr;
    }

    /// <summary>
    /// Retrieves the raw pointer while retaining ownership.
    /// </summary>
    /// <returns>The owned pointer, or <see langword="null"/> when this instance is empty.</returns>
    T* Get() const noexcept
    {
        return _ptr;
    }

    /// <summary>
    /// Transfers ownership of the raw pointer to the caller.
    /// </summary>
    /// <returns>The previously owned pointer.</returns>
    /// <remarks>The caller becomes responsible for releasing the returned pointer.</remarks>
    T* Release() noexcept
    {
        auto ptr = _ptr;

        _ptr = nullptr;

        return ptr;
    }

    /// <summary>
    /// Releases the current pointer and optionally takes ownership of a replacement.
    /// </summary>
    /// <param name="ptr">The optional replacement pointer.</param>
    void Reset(T* ptr = nullptr) noexcept
    {
        if (_ptr != nullptr)
        {
            if (_deleter != nullptr)
            {
                _deleter(_ptr);
            }
            else
            {
                delete _ptr;
            }
        }

        _ptr = ptr;
    }

private:
    /// <summary>
    /// Exclusively owned kernel object pointer.
    /// </summary>
    T*      _ptr;

    /// <summary>
    /// Stores the callback used to release an owned item.
    /// </summary>
    Deleter _deleter;
};

/// <summary>
/// Allocates a kernel object and returns it with exclusive ownership.
/// </summary>
/// <param name="args">The arguments forwarded to the object constructor.</param>
/// <returns>A <c>KernelUniquePtr</c> owning the newly allocated object.</returns>
template<typename T, typename... Args>
KernelUniquePtr<T> MakeKernelUnique(Args&&... args)
{
    return KernelUniquePtr<T>(new T(static_cast<Args&&>(args)...));
}
