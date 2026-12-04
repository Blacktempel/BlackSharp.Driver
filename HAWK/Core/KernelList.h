// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>
#include <Limits.h>

/// <summary>
/// Provides a synchronized kernel-resident collection of owned items.
/// </summary>
template<typename T>
class KernelList
{
public:
    /// <summary>
    /// Defines the native item deleter type alias.
    /// </summary>
    using ItemDeleter = void (*)(T* item);

    /// <summary>
    /// Defines the native visitor type alias.
    /// </summary>
    using Visitor     = bool (*)(T* item, void* context);

    /// <summary>
    /// Initializes a new <c>KernelList</c> instance.
    /// </summary>
    /// <param name="deleter">The deleter used by the operation.</param>
    KernelList(ItemDeleter deleter = nullptr)
        : _size(0)
        , _deleter(deleter)
    {
        InitializeListHead(&_head);
        ExInitializeFastMutex(&_mutex);
    }

    /// <summary>
    /// Releases resources held by the <c>KernelList</c> instance.
    /// </summary>
    ~KernelList()
    {
        Clear();
    }

    /// <summary>
    /// Initializes a new <c>KernelList</c> instance.
    /// </summary>
    KernelList(const KernelList&)            = delete;

    /// <summary>
    /// Prevents copy assignment because the intrusive nodes and mutex cannot be shared safely.
    /// </summary>
    /// <returns>The value produced by operator =.</returns>
    KernelList& operator=(const KernelList&) = delete;

    /// <summary>
    /// Adds an owned item to the collection.
    /// </summary>
    /// <param name="item">The item owned or processed by the collection.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS Add(T* item)
    {
        if (item == nullptr)
        {
            return STATUS_INVALID_PARAMETER_1;
        }

        // Allocate list metadata from nonpaged pool so collection operations remain valid in kernel execution paths.
        auto node = static_cast<Node*>(ExAllocatePoolZero(NonPagedPoolNx, sizeof(Node), 'tLpK'));

        if (node == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        node->Item = item;

        // Link the fully initialized nonpaged node only while size and tail pointers are protected.
        ExAcquireFastMutex(&_mutex);

        if (_size == MAXULONG)
        {
            ExReleaseFastMutex(&_mutex);
            ExFreePoolWithTag(node, 'tLpK');

            return STATUS_INTEGER_OVERFLOW;
        }

        InsertTailList(&_head, &node->Link);
        ++_size;

        ExReleaseFastMutex(&_mutex);

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Retrieves the item at the specified index.
    /// </summary>
    /// <remarks>
    /// The collection is append-only after construction. Returned item pointers
    /// therefore remain valid until the KernelList itself is destroyed.
    /// </remarks>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <returns>The requested item, or <see langword="null"/> when no matching item exists.</returns>
    T* Get(uint32 index) const
    {
        // Hold the mutex until the indexed node has been resolved to its append-only item pointer.
        ExAcquireFastMutex(&_mutex);
        auto node   = FindNodeByIndexUnsafe(index);
        auto result = (node != nullptr) ? node->Item : nullptr;

        ExReleaseFastMutex(&_mutex);

        return result;
    }

    /// <summary>
    /// Retrieves the first item in the collection.
    /// </summary>
    /// <returns>The requested item, or <see langword="null"/> when no matching item exists.</returns>
    T* First() const
    {
        return Get(0);
    }

    /// <summary>
    /// Retrieves the last item in the collection.
    /// </summary>
    /// <returns>The requested item, or <see langword="null"/> when no matching item exists.</returns>
    T* Last() const
    {
        // Read the tail link and its item atomically with respect to Clear.
        ExAcquireFastMutex(&_mutex);

        if (_size == 0)
        {
            ExReleaseFastMutex(&_mutex);

            return nullptr;
        }

        auto node   = CONTAINING_RECORD(_head.Blink, Node, Link);
        auto result = node->Item;

        ExReleaseFastMutex(&_mutex);

        return result;
    }

private:
    /// <summary>
    /// Removes and destroys all items in the collection.
    /// </summary>
    void Clear()
    {
        // Remove and release every node until the intrusive list is empty.
        for (;;)
        {
            Node* node = nullptr;

            // Detach one node under the lock, then invoke the external deleter after releasing it.
            ExAcquireFastMutex(&_mutex);

            if (IsListEmpty(&_head))
            {
                ExReleaseFastMutex(&_mutex);
                break;
            }

            auto entry = RemoveHeadList(&_head);

            --_size;
            node = CONTAINING_RECORD(entry, Node, Link);

            ExReleaseFastMutex(&_mutex);

            DestroyItem(node->Item);
            ExFreePoolWithTag(node, 'tLpK');
        }
    }

public:
    /// <summary>
    /// Invokes a visitor for each item while the collection remains locked.
    /// </summary>
    /// <param name="visitor">The callback invoked for each collection item.</param>
    /// <param name="context">Optional state passed to the visitor callback.</param>
    void ForEach(Visitor visitor, void* context = nullptr) const
    {
        if (visitor == nullptr)
        {
            return;
        }

        // Keep the collection locked for the full traversal so Clear cannot invalidate the current intrusive link.
        ExAcquireFastMutex(&_mutex);

        for (PLIST_ENTRY entry = _head.Flink; entry != &_head; entry = entry->Flink)
        {
            auto node = CONTAINING_RECORD(entry, Node, Link);

            if (!visitor(node->Item, context))
            {
                break;
            }
        }

        ExReleaseFastMutex(&_mutex);
    }

    /// <summary>
    /// Retrieves the number of items in the collection.
    /// </summary>
    /// <returns>The number of items currently stored in the collection.</returns>
    uint32 Size() const
    {
        // Read the mutable count under the same mutex used for insertions and removal.
        ExAcquireFastMutex(&_mutex);
        auto size = _size;

        ExReleaseFastMutex(&_mutex);

        return size;
    }

    /// <summary>
    /// Determines whether the collection contains no items.
    /// </summary>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsEmpty() const
    {
        return Size() == 0;
    }

private:
    /// <summary>
    /// Links one externally allocated item into the kernel LIST_ENTRY chain.
    /// </summary>
    struct Node
    {
        /// <summary>
        /// Provides the intrusive forward and backward links managed by the kernel list helpers.
        /// </summary>
        LIST_ENTRY Link;

        /// <summary>
        /// References the item associated with this node; disposal follows the configured deleter policy.
        /// </summary>
        T*         Item;
    };

    /// <summary>
    /// Locates a list node while the caller holds the collection lock.
    /// </summary>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <returns>The matching node, or <see langword="nullptr"/> when the index is outside the collection.</returns>
    Node* FindNodeByIndexUnsafe(uint32 index) const
    {
        if (index >= _size)
        {
            return nullptr;
        }

        uint32 currentIndex = 0;

        for (PLIST_ENTRY entry = _head.Flink; entry != &_head; entry = entry->Flink)
        {
            if (currentIndex == index)
            {
                return CONTAINING_RECORD(entry, Node, Link);
            }

            ++currentIndex;
        }

        return nullptr;
    }

    /// <summary>
    /// Releases an item through the configured deleter.
    /// </summary>
    /// <param name="item">The item owned or processed by the collection.</param>
    void DestroyItem(T* item)
    {
        if (item == nullptr)
        {
            return;
        }

        if (_deleter != nullptr)
        {
            _deleter(item);
        }
    }

private:
    /// <summary>
    /// Synchronizes access to hardware or state shared by concurrent requests.
    /// </summary>
    mutable FAST_MUTEX _mutex;

    /// <summary>
    /// Anchors the circular kernel LIST_ENTRY chain.
    /// </summary>
    LIST_ENTRY         _head;

    /// <summary>
    /// Tracks the number of linked items while protected by <see cref="_mutex"/>.
    /// </summary>
    uint32             _size;

    /// <summary>
    /// Optionally releases items removed from the collection; a null callback leaves item lifetime to the caller.
    /// </summary>
    const ItemDeleter  _deleter;
};
