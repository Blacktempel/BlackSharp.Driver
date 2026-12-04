// SPDX-License-Identifier: MPL-2.0

#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include <sys/ioctl.h>
#include <unistd.h>

namespace
{
    /// <summary>
    /// Stores syscall responses plus recorded descriptor operations for one test.
    /// </summary>
    struct SyscallFixture
    {
        /// <summary>
        /// Protects the fake syscall records accessed by worker threads.
        /// </summary>
        std::mutex                 Sync;

        /// <summary>
        /// Signals overlapping fake ioctl calls during the concurrency check.
        /// </summary>
        std::condition_variable    Changed;

        /// <summary>
        /// Supplies the next successful open result.
        /// </summary>
        int                        NextDescriptor     = 7;

        /// <summary>
        /// Counts remaining open attempts that fail.
        /// </summary>
        int                        FailedOpenAttempts = 0;

        /// <summary>
        /// Supplies errno for failed opens.
        /// </summary>
        int                        OpenError          = EACCES;

        /// <summary>
        /// Supplies the result returned by each fake ioctl.
        /// </summary>
        int                        IoctlResult        = 0;

        /// <summary>
        /// Supplies errno after each fake ioctl.
        /// </summary>
        int                        IoctlError         = EIO;

        /// <summary>
        /// Supplies the result returned by each fake close.
        /// </summary>
        int                        CloseResult        = 0;

        /// <summary>
        /// Counts open attempts, including failed attempts.
        /// </summary>
        int                        OpenCount          = 0;

        /// <summary>
        /// Counts fake ioctl calls that have entered but not returned.
        /// </summary>
        int                        ActiveIoctls       = 0;

        /// <summary>
        /// Stores the largest number of overlapping fake ioctl calls.
        /// </summary>
        int                        MaximumActive      = 0;

        /// <summary>
        /// Makes fake ioctl calls briefly wait for an overlapping call.
        /// </summary>
        bool                       CheckOverlap       = false;

        /// <summary>
        /// Records whether every open used the kernel device path with read/write close-on-exec flags.
        /// </summary>
        bool                       ValidOpenArguments = true;

        /// <summary>
        /// Records the descriptor supplied to each ioctl.
        /// </summary>
        std::vector<int>           IoctlDescriptors;

        /// <summary>
        /// Records the command supplied to each ioctl.
        /// </summary>
        std::vector<unsigned long> Commands;

        /// <summary>
        /// Records each attempted close, including failed closes.
        /// </summary>
        std::vector<int>           ClosedDescriptors;
    };

    /// <summary>
    /// Identifies the fixture used by the redirected system calls.
    /// </summary>
    SyscallFixture* s_fixture = nullptr;

    /// <summary>
    /// Prints the supplied message when an assertion fails.
    /// </summary>
    /// <param name="condition">The tested result.</param>
    /// <param name="message">The failed behavior to report.</param>
    /// <returns>Whether the assertion passed.</returns>
    bool Expect(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "%s\n", message);
        }

        return condition;
    }
}

/// <summary>
/// Returns the configured descriptor or an injected open failure.
/// </summary>
/// <param name="path">The requested device path.</param>
/// <param name="flags">The requested open flags.</param>
/// <returns>The fake descriptor, or minus one on failure.</returns>
static int TestOpen(const char* path, int flags)
{
    auto& fixture = *s_fixture;
    std::lock_guard<std::mutex> lock(fixture.Sync);

    ++fixture.OpenCount;

    fixture.ValidOpenArguments = fixture.ValidOpenArguments
        && std::strcmp(path, "/dev/blacksharp-hw") == 0
        && flags == (O_RDWR | O_CLOEXEC);

    if (fixture.FailedOpenAttempts > 0)
    {
        --fixture.FailedOpenAttempts;

        errno = fixture.OpenError;

        return -1;
    }

    errno = fixture.OpenError;

    return fixture.NextDescriptor++;
}

/// <summary>
/// Records a simulated ioctl and advances its integer payload.
/// </summary>
/// <param name="descriptor">The retained device descriptor.</param>
/// <param name="command">The forwarded kernel command.</param>
/// <param name="packet">The test's mutable integer payload.</param>
/// <returns>The configured ioctl result.</returns>
static int TestIoctl(int descriptor, unsigned long command, void* packet)
{
    auto& fixture = *s_fixture;
    std::unique_lock<std::mutex> lock(fixture.Sync);

    fixture.IoctlDescriptors.push_back(descriptor);
    fixture.Commands.push_back(command);

    ++fixture.ActiveIoctls;

    if (fixture.ActiveIoctls > fixture.MaximumActive)
    {
        fixture.MaximumActive = fixture.ActiveIoctls;
    }

    fixture.Changed.notify_all();

    if (fixture.CheckOverlap)
    {
        fixture.Changed.wait_for(lock, std::chrono::milliseconds(2), [&fixture]
        {
            return fixture.ActiveIoctls > 1;
        });
    }

    ++*static_cast<int*>(packet);
    --fixture.ActiveIoctls;

    errno = fixture.IoctlError;

    return fixture.IoctlResult;
}

/// <summary>
/// Records a close attempt and returns its configured result.
/// </summary>
/// <param name="descriptor">The descriptor being released.</param>
/// <returns>The configured close result.</returns>
static int TestClose(int descriptor)
{
    auto& fixture = *s_fixture;
    std::lock_guard<std::mutex> lock(fixture.Sync);
    fixture.ClosedDescriptors.push_back(descriptor);
    errno = EBADF;

    return fixture.CloseResult;
}

// Redirect only this translation unit's production context to the syscall fixture.
#define open TestOpen
#define ioctl TestIoctl
#define close TestClose

#include "BlackSharp.Native.Linux/src/BackendContext.h"

#undef close
#undef ioctl
#undef open

namespace
{
    /// <summary>
    /// Verifies lazy opening, reuse of descriptor zero and one close on destruction.
    /// </summary>
    /// <returns>Whether the descriptor lifetime assertions passed.</returns>
    bool TestLazyDescriptorLifetime()
    {
        // Arrange: let the first successful open return the valid descriptor zero.
        SyscallFixture fixture;
        fixture.NextDescriptor = 0;
        s_fixture = &fixture;

        {
            BackendContext context;

            // Assert: construction does not open the device.
            if (!Expect(fixture.OpenCount == 0, "Context construction opened the kernel device."))
            {
                return false;
            }

            // Act: exchange two commands through the same context.
            int packet = 0;
            int error = EIO;

            const auto first = context.KernelIoctl(0x1234UL, &packet, error);
            const auto firstError = error;
            const auto second = context.KernelIoctl(0x5678UL, &packet, error);

            // Assert: both commands reused descriptor zero, success cleared errno from the fake calls.
            if (!Expect(first && second && firstError == 0 && error == 0 && packet == 2
                     && fixture.OpenCount == 1 && fixture.ValidOpenArguments
                     && fixture.IoctlDescriptors == std::vector<int> { 0, 0 }
                     && fixture.Commands == std::vector<unsigned long> { 0x1234UL, 0x5678UL }
                     && fixture.ClosedDescriptors.empty(), "Requests did not retain the valid descriptor zero."))
            {
                return false;
            }
        }

        // Assert: destruction closes the retained descriptor once.
        return Expect(fixture.ClosedDescriptors == std::vector<int> { 0 },
                      "Context destruction did not close the retained descriptor exactly once.");
    }

    /// <summary>
    /// Verifies an unused context has no descriptor to close.
    /// </summary>
    /// <returns>Whether all syscall records remained empty.</returns>
    bool TestUnusedContext()
    {
        // Arrange: initialize the syscall records.
        SyscallFixture fixture;
        s_fixture = &fixture;

        // Act: construct then destroy an unused context.
        {
            BackendContext context;
        }

        // Assert: no descriptor operation occurred.
        return Expect(fixture.OpenCount == 0 && fixture.IoctlDescriptors.empty()
                   && fixture.ClosedDescriptors.empty(), "An unused context performed a descriptor operation.");
    }

    /// <summary>
    /// Verifies that a failed open preserves errno and a subsequent request retries it.
    /// </summary>
    /// <returns>Whether the open retry assertions passed.</returns>
    bool TestFailedOpenRetry()
    {
        // Arrange: fail the first open with a permission error.
        SyscallFixture fixture;
        fixture.FailedOpenAttempts = 1;
        fixture.OpenError = EACCES;

        s_fixture = &fixture;
        {
            BackendContext context;
            int packet = 0;
            int error = 0;

            // Act: issue the request with the simulated device open set to fail.
            const auto first = context.KernelIoctl(1, &packet, error);

            // Assert: the failed open does not dispatch ioctl or create a cached descriptor.
            if (!Expect(!first && error == EACCES && packet == 0 && fixture.OpenCount == 1
                     && fixture.IoctlDescriptors.empty() && fixture.ClosedDescriptors.empty(),
                        "A failed open did not preserve its error or dispatched an ioctl."))
            {
                return false;
            }

            // Act: retry the request after the injected open failure was consumed.
            const auto second = context.KernelIoctl(2, &packet, error);

            // Assert: the retry opens a descriptor then completes the exchange.
            if (!Expect(second && error == 0 && packet == 1 && fixture.OpenCount == 2
                     && fixture.IoctlDescriptors == std::vector<int> { 7 }, "A failed open was not retried."))
            {
                return false;
            }
        }

        // Assert: only the successful open has a matching close.
        return Expect(fixture.ClosedDescriptors == std::vector<int> { 7 },
                      "Open failure cleanup closed an invalid descriptor.");
    }

    /// <summary>
    /// Verifies that a failed ioctl preserves errno and leaves its descriptor available for a later request.
    /// </summary>
    /// <returns>Whether the failure recovery assertions passed.</returns>
    bool TestFailedIoctlRetainsDescriptor()
    {
        // Arrange: fail ioctl with EINTR to verify no automatic replay occurs.
        SyscallFixture fixture;
        fixture.IoctlResult = -1;
        fixture.IoctlError = EINTR;

        s_fixture = &fixture;
        {
            BackendContext context;
            int packet = 0;
            int error = 0;

            // Act: exchange the failing command once.
            const auto first = context.KernelIoctl(3, &packet, error);

            // Assert: the original errno is returned, the descriptor stays retained.
            if (!Expect(!first && error == EINTR && fixture.OpenCount == 1
                     && fixture.IoctlDescriptors == std::vector<int> { 7 }
                     && fixture.ClosedDescriptors.empty(), "A failed ioctl was replayed or lost its descriptor/error."))
            {
                return false;
            }

            // Arrange: permit the next ioctl to succeed on the retained descriptor.
            fixture.IoctlResult = 0;

            // Act: exchange a later command.
            const auto second = context.KernelIoctl(4, &packet, error);

            // Assert: the next request succeeds on the retained descriptor.
            if (!Expect(second && error == 0 && packet == 2 && fixture.OpenCount == 1
                     && fixture.IoctlDescriptors == std::vector<int> { 7, 7 },
                        "The request following an ioctl failure did not reuse the retained descriptor."))
            {
                return false;
            }
        }

        // Assert: the retained descriptor closes once after both requests.
        return Expect(fixture.ClosedDescriptors == std::vector<int> { 7 },
                      "Ioctl failure cleanup closed the descriptor more than once.");
    }

    /// <summary>
    /// Verifies descriptor isolation and a single close attempt per context.
    /// </summary>
    /// <returns>Whether the isolation assertions passed.</returns>
    bool TestContextIsolation()
    {
        // Arrange: make close fail to check that destruction still makes one attempt per owner.
        SyscallFixture fixture;
        fixture.CloseResult = -1;

        s_fixture = &fixture;
        {
            BackendContext first;
            int packet = 0;
            int error = 0;

            {
                BackendContext second;

                // Act: issue a request through each live context.
                const auto firstResult = first.KernelIoctl(5, &packet, error);
                const auto secondResult = second.KernelIoctl(6, &packet, error);

                // Assert: each owner opened its own descriptor.
                if (!Expect(firstResult && secondResult && fixture.OpenCount == 2
                         && fixture.IoctlDescriptors == std::vector<int> { 7, 8 },
                            "Separate contexts shared a kernel descriptor."))
                {
                    return false;
                }
            }

            // Act: continue using the surviving context after the other context closed.
            const auto succeeded = first.KernelIoctl(7, &packet, error);

            // Assert: the surviving owner kept its original descriptor despite the other close failure.
            if (!Expect(succeeded && error == 0 && fixture.OpenCount == 2
                     && fixture.IoctlDescriptors == std::vector<int> { 7, 8, 7 }
                     && fixture.ClosedDescriptors == std::vector<int> { 8 },
                        "Destroying one context changed the other context's descriptor."))
            {
                return false;
            }
        }

        // Assert: neither failed close was retried.
        return Expect(fixture.ClosedDescriptors == std::vector<int> { 8, 7 },
                      "A failed close was retried or an independent descriptor was not closed.");
    }

    /// <summary>
    /// Verifies that concurrent requests reuse one descriptor and serialize ioctl calls.
    /// </summary>
    /// <returns>Whether every worker completed with serialized descriptor access.</returns>
    bool TestConcurrentRequests()
    {
        // Arrange: release all workers together, let fake ioctl calls wait briefly for overlapping entries.
        constexpr int WorkerCount = 16;

        SyscallFixture fixture;
        fixture.CheckOverlap = true;

        s_fixture = &fixture;

        std::mutex startMutex;
        std::condition_variable startChanged;

        int ready = 0;
        bool start = false;

        std::atomic<bool> succeeded { true };
        std::vector<std::thread> workers;

        {
            BackendContext context;

            // Create each request worker before releasing the shared start gate.
            for (int index = 0; index < WorkerCount; ++index)
            {
                workers.emplace_back([&]
                {
                    {
                        std::unique_lock<std::mutex> lock(startMutex);
                        ++ready;

                        startChanged.notify_all();
                        startChanged.wait(lock, [&start]
                        {
                            return start;
                        });
                    }

                    int packet = 0;
                    int error = EIO;

                    // Act: submit one request from this worker.
                    if (!context.KernelIoctl(8, &packet, error) || error != 0 || packet != 1)
                    {
                        succeeded = false;
                    }
                });
            }

            bool allReady;
            {
                std::unique_lock<std::mutex> lock(startMutex);

                allReady = startChanged.wait_for(lock, std::chrono::seconds(10), [&ready, WorkerCount]
                {
                    return ready == WorkerCount;
                });

                start = true;
                startChanged.notify_all();
            }

            // Wait for every worker to finish before destroying its shared context.
            for (auto& worker : workers)
            {
                worker.join();
            }

            // Assert: requests share one open file, the fake syscall observed no overlap.
            if (!Expect(allReady && succeeded && fixture.OpenCount == 1 && fixture.MaximumActive == 1
                     && fixture.IoctlDescriptors.size() == WorkerCount
                     && fixture.ClosedDescriptors.empty(), "Concurrent requests were not serialized on one descriptor."))
            {
                return false;
            }
        }

        // Assert: close occurs only after every request has completed.
        return Expect(fixture.ClosedDescriptors == std::vector<int> { 7 },
                      "Concurrent request cleanup did not close the retained descriptor once.");
    }
}

/// <summary>
/// Runs the production context against fake descriptor operations.
/// </summary>
/// <returns>Whether all descriptor lifecycle assertions passed.</returns>
bool TestBackendContext()
{
    return TestUnusedContext()
        && TestLazyDescriptorLifetime()
        && TestFailedOpenRetry()
        && TestFailedIoctlRetainsDescriptor()
        && TestContextIsolation()
        && TestConcurrentRequests();
}
