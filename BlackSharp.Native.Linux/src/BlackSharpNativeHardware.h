// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/// <summary>
/// Allocates a native backend context with a deferred kernel-device connection.
/// </summary>
/// <param name="context">Receives the context pointer, or null on failure.</param>
/// <param name="error">Receives zero on success, EINVAL for a null context-output pointer, ENOMEM for allocation failure or EIO for another native exception.</param>
/// <returns>One on success, or zero on failure.</returns>
int blacksharp_backend_create(void** context, int* error);

/// <summary>
/// Dispatches a control request through the supplied backend context.
/// </summary>
/// <param name="context">The live context returned by blacksharp_backend_create.</param>
/// <param name="controlCode">The control code identifying the requested hardware operation.</param>
/// <param name="inputBuffer">The caller's input packet.</param>
/// <param name="inputBufferSize">The available input bytes.</param>
/// <param name="outputBuffer">The caller's output packet.</param>
/// <param name="outputBufferSize">The available output bytes.</param>
/// <param name="bytesReturned">Receives the output size, including required capacity when a size query returns more-data.</param>
/// <param name="error">Receives the operation's error code, or EIO for a native exception.</param>
/// <returns>One on success, or zero on failure.</returns>
int blacksharp_backend_control(
    void* context,
    uint32_t controlCode,
    const void* inputBuffer,
    uint32_t inputBufferSize,
    void* outputBuffer,
    uint32_t outputBufferSize,
    uint32_t* bytesReturned,
    int* error);

/// <summary>
/// Destroys a context after closing its retained kernel connection.
/// </summary>
/// <param name="context">The context to destroy, or null for no operation.</param>
/// <remarks>
/// The caller must destroy each context exactly once, after all control requests have completed.
/// </remarks>
void blacksharp_backend_destroy(void* context);

#ifdef __cplusplus
}
#endif
