// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

namespace SynchronousIoRequest
{
    namespace Detail
    {
        /// <summary>
        /// Tracks which side owns final completion of the request.
        /// </summary>
        enum class RequestState : LONG
        {
            /// <summary>
            /// The request can still be claimed for cancellation.
            /// </summary>
            Pending,

            /// <summary>
            /// The waiting thread is requesting cancellation.
            /// </summary>
            CancelInProgress,

            /// <summary>
            /// The cancellation call has returned.
            /// </summary>
            CancelReturned,

            /// <summary>
            /// The lower stack has reached the completion routine.
            /// </summary>
            Completed,
        };

        /// <summary>
        /// Defers final completion if the waiting thread owns the cancellation call.
        /// </summary>
        /// <param name="device">The device object supplied by the I/O manager.</param>
        /// <param name="request">The completed child request.</param>
        /// <param name="context">The shared request state.</param>
        /// <returns>The completion disposition.</returns>
        inline NTSTATUS NTAPI Complete(_In_ PDEVICE_OBJECT device, _In_ PIRP request, _In_ PVOID context)
        {
            UNREFERENCED_PARAMETER(device);
            UNREFERENCED_PARAMETER(request);

            auto state = static_cast<volatile LONG*>(context);

            const auto prior = InterlockedExchange(state, static_cast<LONG>(RequestState::Completed));

            return prior == static_cast<LONG>(RequestState::CancelInProgress)
                 ? STATUS_MORE_PROCESSING_REQUIRED
                 : STATUS_CONTINUE_COMPLETION;
        }
    }

    /// <summary>
    /// Sends a synchronous child IRP. Requests cancellation if its pending wait expires.
    /// </summary>
    /// <param name="device">The lower device object.</param>
    /// <param name="request">The IRP built with the supplied event and status block.</param>
    /// <param name="event">The initialized completion event.</param>
    /// <param name="ioStatus">The completion status block.</param>
    /// <param name="timeoutSeconds">The pending wait limit in seconds.</param>
    /// <returns>The final status, or <c>STATUS_IO_TIMEOUT</c> if the wait expired.</returns>
    /// <remarks>The call retains the IRP context until the lower stack completes the request.</remarks>
    _IRQL_requires_(PASSIVE_LEVEL)
    inline NTSTATUS Send(
        _In_ PDEVICE_OBJECT device,
        _In_ PIRP request,
        _Inout_ KEVENT& event,
        _Inout_ IO_STATUS_BLOCK& ioStatus,
        ULONG timeoutSeconds)
    {
        using Detail::RequestState;

        volatile LONG state = static_cast<LONG>(RequestState::Pending);
        IoSetCompletionRoutine(request, Detail::Complete, const_cast<LONG*>(&state), TRUE, TRUE, TRUE);

        const auto dispatchStatus = IoCallDriver(device, request);

        if (dispatchStatus != STATUS_PENDING)
        {
            return ioStatus.Status;
        }

        constexpr LONGLONG InterruptTimeUnitsPerSecond = 10'000'000;

        LARGE_INTEGER timeout = {};
        timeout.QuadPart      = -static_cast<LONGLONG>(timeoutSeconds) * InterruptTimeUnitsPerSecond;

        const auto waitStatus = KeWaitForSingleObject(&event, Executive, KernelMode, FALSE, &timeout);

        if (waitStatus != STATUS_TIMEOUT)
        {
            return ioStatus.Status;
        }

        // Claim cancellation before calling IoCancelIrp. Completion can defer freeing the IRP during this call.
        if (InterlockedCompareExchange(&state, static_cast<LONG>(RequestState::CancelInProgress),
                static_cast<LONG>(RequestState::Pending)) == static_cast<LONG>(RequestState::Pending))
        {
            IoCancelIrp(request);

            if (InterlockedExchange(&state, static_cast<LONG>(RequestState::CancelReturned))
                == static_cast<LONG>(RequestState::Completed))
            {
                IoCompleteRequest(request, IO_NO_INCREMENT);
            }
        }

        // Keep the event, status block and request buffers valid through final completion.
        KeWaitForSingleObject(&event, Executive, KernelMode, FALSE, nullptr);
        return STATUS_IO_TIMEOUT;
    }
}
