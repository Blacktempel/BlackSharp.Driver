// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <cerrno>
#include <mutex>
#include <utility>

#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

/// <summary>
/// Retains one kernel-device connection for a native backend instance.
/// </summary>
class BackendContext final
{
public:
    /// <summary>
    /// Initializes a context whose kernel connection opens on its first request.
    /// </summary>
    BackendContext() = default;

    /// <summary>
    /// Closes the retained descriptor once, invoking the kernel file's cleanup.
    /// </summary>
    /// <remarks>
    /// All requests must have completed before the context is destroyed.
    /// </remarks>
    ~BackendContext() noexcept
    {
        const int descriptor = std::exchange(_kernelDescriptor, -1);

        if (descriptor >= 0)
        {
            // A failed close must not cause another close of a descriptor that Linux may have reused.
            ::close(descriptor);
        }
    }

    /// <summary>
    /// Prevents copying ownership of the kernel connection.
    /// </summary>
    BackendContext(const BackendContext&) = delete;

    /// <summary>
    /// Prevents assigning ownership of the kernel connection.
    /// </summary>
    /// <returns>Copy assignment is unavailable.</returns>
    BackendContext& operator=(const BackendContext&) = delete;

    /// <summary>
    /// Executes a kernel request through the connection retained by this context.
    /// </summary>
    /// <param name="command">The kernel I/O control request.</param>
    /// <param name="packet">The mutable request packet.</param>
    /// <param name="error">Receives errno on failure, or zero on success.</param>
    /// <returns>Whether the kernel completed the request.</returns>
    bool KernelIoctl(unsigned long command, void* packet, int& error)
    {
        std::lock_guard<std::mutex> guard(_kernelMutex);

        if (_kernelDescriptor < 0)
        {
            _kernelDescriptor = ::open("/dev/blacksharp-hw", O_RDWR | O_CLOEXEC);

            if (_kernelDescriptor < 0)
            {
                error = errno;

                return false;
            }
        }

        // Keep the descriptor after a failed request so its kernel-owned snapshot remains available for recovery.
        if (::ioctl(_kernelDescriptor, command, packet) < 0)
        {
            error = errno;

            return false;
        }

        error = 0;

        return true;
    }

private:
    /// <summary>
    /// Serializes connection creation plus kernel requests on this context.
    /// </summary>
    std::mutex _kernelMutex;

    /// <summary>
    /// Descriptor whose kernel file retains this backend's controller session, or minus one before opening.
    /// </summary>
    int _kernelDescriptor = -1;
};
