// SPDX-License-Identifier: MPL-2.0

#include <Driver/HardwareAccessSynchronization.h>

#include <HardwareAccessPorts.h>

namespace
{
    using namespace HardwareAccessPorts;

    /// <summary>
    /// Serializes Super I/O selector/data sequences and configuration-mode transitions.
    /// </summary>
    KMUTEX g_SuperIoMutex;

    /// <summary>
    /// Serializes embedded-controller command, status and data-port transactions.
    /// </summary>
    KMUTEX g_EmbeddedControllerMutex;

    /// <summary>
    /// Serializes firmware SMI register frames across all callers and processors.
    /// </summary>
    KMUTEX g_SmiMutex;

    /// <summary>
    /// Serializes complete IPMI KCS transactions across HAWK clients.
    /// </summary>
    KMUTEX g_IPMIMutex;

    /// <summary>
    /// Resolves the kernel mutex that owns the selected hardware protocol.
    /// </summary>
    /// <param name="resource">The resource used by the operation.</param>
    /// <returns>The matching mutex, or <see langword="nullptr"/> for a no-op resource.</returns>
    KMUTEX* GetMutex(HardwareAccessSynchronization::Resource resource)
    {
        // Resource::None deliberately maps to no mutex so callers can construct one conditional guard uniformly.
        switch (resource)
        {
            case HardwareAccessSynchronization::Resource::SuperIo:
                return &g_SuperIoMutex;
            case HardwareAccessSynchronization::Resource::EmbeddedController:
                return &g_EmbeddedControllerMutex;
            case HardwareAccessSynchronization::Resource::Smi:
                return &g_SmiMutex;
            case HardwareAccessSynchronization::Resource::IPMI:
                return &g_IPMIMutex;
            default:
                return nullptr;
        }
    }
}

namespace HardwareAccessSynchronization
{
    using namespace HardwareAccessPorts;

    /// <inheritdoc/>
    void Initialize()
    {
        // Separate protocol locks allow independent hardware families to progress without sharing one global mutex.
        // Initialize the Super I/O protocol mutex used around every selector/data sequence.
        KeInitializeMutex(&g_SuperIoMutex, 0);

        // Initialize the embedded-controller mutex independently so unrelated buses can make progress concurrently.
        KeInitializeMutex(&g_EmbeddedControllerMutex, 0);

        // Initialize the non-nested SMI mutex that protects firmware register frames.
        KeInitializeMutex(&g_SmiMutex, 0);
        KeInitializeMutex(&g_IPMIMutex, 0);
    }

    /// <inheritdoc/>
    bool IsSuperIoPort(uint16 port)
    {
        // Include configuration, runtime, and eSIO page ports whose selector state can be corrupted by interleaving.
        switch (port)
        {
            case SuperIoPrimaryIndexPort:
            case SuperIoPrimaryDataPort:
            case SuperIoSecondaryIndexPort:
            case SuperIoSecondaryDataPort:
            case SuperIoLegacyHighIndexPort:
            case SuperIoLegacyHighDataPort:
            case SuperIoLegacyLowIndexPort:
            case SuperIoLegacyLowDataPort:
            case NuvotonEsioPagePort:
            case NuvotonEsioIndexPort:
            case NuvotonEsioDataPort:
                return true;
            default:
                return false;
        }
    }

    /// <inheritdoc/>
    bool IsEmbeddedControllerPort(uint16 port)
    {
        // Some mailbox ports alias legacy Super I/O ports and may therefore require both guards in caller lock order.
        switch (port)
        {
            case AcpiEcPrimaryDataPort:
            case AcpiEcPrimaryCommandStatusPort:
            case AcpiEcSecondaryDataPort:
            case AcpiEcSecondaryCommandStatusPort:
            case SuperIoLegacyLowIndexPort:
            case GigabyteEcMailboxStatusPort:
            case AsusEcMailboxCommandLowPort:
            case AsusEcMailboxCommandMiddlePort:
            case AsusEcMailboxCommandHighPort:
            case AsusEcMailboxDataPort:
                return true;
            default:
                return false;
        }
    }

    /// <inheritdoc/>
    bool IsSuperIoIndexedPort(uint16 indexPort)
    {
        switch (indexPort)
        {
            case SuperIoPrimaryIndexPort:
            case SuperIoSecondaryIndexPort:
            case SuperIoLegacyHighIndexPort:
            case SuperIoLegacyLowIndexPort:
                return true;
            default:
                return false;
        }
    }

    /// <inheritdoc/>
    bool IsEmbeddedControllerIndexedPort(uint16 indexPort)
    {
        return indexPort == DellBiosMailboxIndexPort;
    }

    /// <inheritdoc/>
    Guard::Guard(Resource resource)
        : _Mutex(GetMutex(resource))
        , _Status(STATUS_SUCCESS)
    {
        if (_Mutex == nullptr)
        {
            return;
        }

        if (KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            // Kernel mutex waits can block and are therefore invalid above PASSIVE_LEVEL.
            _Status = STATUS_INVALID_DEVICE_STATE;
            _Mutex  = nullptr;

            return;
        }

        // Wait without a timeout; a successfully acquired mutex is released by the guard's destructor.
        // Acquire the selected protocol mutex before the caller begins a multi-register hardware transaction.
        _Status = KeWaitForSingleObject(_Mutex, Executive, KernelMode, FALSE, nullptr);

        if (!NT_SUCCESS(_Status))
        {
            _Mutex = nullptr;
        }
    }

    /// <inheritdoc/>
    Guard::~Guard()
    {
        if (_Mutex != nullptr)
        {
            // A non-null pointer records successful acquisition; failed or no-op guards release nothing.
            // Release the protocol mutex only when construction acquired it successfully.
            KeReleaseMutex(_Mutex, FALSE);
        }
    }

    /// <inheritdoc/>
    NTSTATUS Guard::Status() const
    {
        return _Status;
    }

    /// <inheritdoc/>
    bool Guard::IsAcquired() const
    {
        return NT_SUCCESS(_Status);
    }
}
