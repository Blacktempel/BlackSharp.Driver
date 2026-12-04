// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <Limits.h>

namespace HardwareAccessSynchronization
{
    /// <summary>
    /// Defines the supported resource values.
    /// </summary>
    /// <remarks>
    /// When a transport aliases multiple resources, locks must be acquired in
    /// this order: SuperIo, EmbeddedController. SMI uses an independent top-level lock.
    /// </remarks>
    enum class Resource : uint8
    {
        /// <summary>
        /// Indicates that no resource option is selected.
        /// </summary>
        None = 0,

        /// <summary>
        /// Selects the super I/O resource option.
        /// </summary>
        SuperIo,

        /// <summary>
        /// Selects the embedded controller resource option.
        /// </summary>
        EmbeddedController,

        /// <summary>
        /// Selects the SMI resource option.
        /// </summary>
        Smi,

        /// <summary>
        /// Serializes complete BMC KCS transactions.
        /// </summary>
        IPMI,
    };

    /// <summary>
    /// Initializes the independent mutexes that protect shared hardware selector/data protocols.
    /// </summary>
    void Initialize();

    /// <summary>
    /// Determines whether a port participates in a Super I/O transaction that requires serialization.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSuperIoPort(uint16 port);

    /// <summary>
    /// Determines whether a port participates in an embedded-controller transaction that requires serialization.
    /// </summary>
    /// <param name="port">The port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsEmbeddedControllerPort(uint16 port);

    /// <summary>
    /// Determines whether an index port selects Super I/O registers through an adjacent data port.
    /// </summary>
    /// <param name="indexPort">The index port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsSuperIoIndexedPort(uint16 indexPort);

    /// <summary>
    /// Determines whether an index port selects embedded-controller registers through an adjacent data port.
    /// </summary>
    /// <param name="indexPort">The index port used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsEmbeddedControllerIndexedPort(uint16 indexPort);

    /// <summary>
    /// Scopes acquisition and release of one shared hardware protocol mutex.
    /// </summary>
    class Guard
    {
    public:
        /// <summary>
        /// Acquires the mutex associated with the selected hardware protocol resource.
        /// </summary>
        /// <param name="resource">The resource used by the operation.</param>
        explicit Guard(Resource resource);

        /// <summary>
        /// Releases resources held by the <c>Guard</c> instance.
        /// </summary>
        ~Guard();

        /// <summary>
        /// Keeps each mutex acquisition owned by a single guard instance.
        /// </summary>
        Guard(const Guard&)            = delete;

        /// <summary>
        /// Disables copy assignment to preserve single-guard mutex ownership.
        /// </summary>
        /// <returns>The value produced by operator =.</returns>
        Guard& operator=(const Guard&) = delete;

        /// <summary>
        /// Returns the result of acquiring the selected hardware protocol mutex.
        /// </summary>
        /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
        NTSTATUS Status() const;

        /// <summary>
        /// Determines whether the selected mutex was acquired successfully.
        /// </summary>
        /// <returns>
        /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
        /// </returns>
        bool IsAcquired() const;

    private:
        /// <summary>
        /// Synchronizes access to hardware or state shared by concurrent requests.
        /// </summary>
        KMUTEX*  _Mutex;

        /// <summary>
        /// Records whether mutex acquisition succeeded so callers can avoid issuing an unlocked transaction.
        /// </summary>
        NTSTATUS _Status;
    };
}
