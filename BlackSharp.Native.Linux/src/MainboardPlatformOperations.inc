// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Rebuilds the kernel's controller snapshot, returning its entry count.
/// </summary>
/// <param name="context">The backend's retained kernel connection.</param>
/// <param name="output">The destination for the detected controller count.</param>
/// <param name="outputSize">The output capacity in bytes.</param>
/// <param name="bytesReturned">Receives the controller-count field size on success.</param>
/// <param name="error">Receives a packet-validation or kernel error.</param>
/// <returns>Whether detection completed.</returns>
bool handle_mainboard_detect(
    BackendContext& context,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    if (output == nullptr || outputSize < sizeof(std::uint32_t))
    {
        error = EINVAL;

        return false;
    }

    blacksharp_sio_detect request {};
    request.size    = sizeof(request);
    request.version = BLACKSHARP_HW_ABI_VERSION;

    if (!context.KernelIoctl(
            BLACKSHARP_HW_IOC_SIO_DETECT,
            &request,
            error))
    {
        return false;
    }

    std::memcpy(output, &request.chip_count, sizeof(request.chip_count));
    bytesReturned = sizeof(request.chip_count);

    return true;
}

/// <summary>
/// Copies the kernel's detected-controller descriptions to the caller's buffer.
/// </summary>
/// <param name="context">The backend's retained kernel connection.</param>
/// <param name="output">The destination for controller descriptions, or null for a size query.</param>
/// <param name="outputSize">The output capacity in bytes.</param>
/// <param name="bytesReturned">Receives the required controller-description size.</param>
/// <param name="error">Receives a kernel, snapshot-validation or more-data error.</param>
/// <returns>Whether the complete snapshot was returned, including an empty snapshot.</returns>
bool handle_mainboard_identify(
    BackendContext& context,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    blacksharp_sio_snapshot snapshot {};

    if (!context.KernelIoctl(
            BLACKSHARP_HW_IOC_SIO_SNAPSHOT,
            &snapshot,
            error))
    {
        return false;
    }

    if (snapshot.version != BLACKSHARP_HW_ABI_VERSION
     || snapshot.chip_count > BLACKSHARP_HW_MAX_CHIPS)
    {
        error = EPROTO;

        return false;
    }

    const auto requiredSize = static_cast<std::uint32_t>(
        snapshot.chip_count * sizeof(snapshot.chips[0]));

    bytesReturned = requiredSize;

    if (requiredSize == 0)
    {
        error = 0;

        return true;
    }

    if (output == nullptr || outputSize < requiredSize)
    {
        error = ErrorMoreData;

        return false;
    }

    std::memcpy(output, snapshot.chips, requiredSize);
    error = 0;

    return true;
}

/// <summary>
/// Exchanges one typed packet through the backend's retained kernel connection.
/// </summary>
/// <typeparam name="T">The kernel request packet type.</typeparam>
/// <param name="context">The backend's retained kernel connection.</param>
/// <param name="kernelCommand">The kernel I/O control request.</param>
/// <param name="input">The request packet.</param>
/// <param name="inputSize">The input capacity in bytes.</param>
/// <param name="output">The destination for the returned packet.</param>
/// <param name="outputSize">The output capacity in bytes.</param>
/// <param name="bytesReturned">Receives the packet size on success.</param>
/// <param name="error">Receives a packet-validation or kernel error.</param>
/// <returns>Whether the kernel completed the packet exchange.</returns>
template<typename T>
bool handle_blacksharp_kernel_packet(
    BackendContext& context,
    unsigned long kernelCommand,
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    std::uint32_t& bytesReturned,
    int& error)
{
    if (input == nullptr || inputSize < sizeof(T)
     || output == nullptr || outputSize < sizeof(T))
    {
        error = EINVAL;

        return false;
    }

    T packet {};
    std::memcpy(&packet, input, sizeof(packet));

    if (!context.KernelIoctl(kernelCommand, &packet, error))
    {
        return false;
    }

    std::memcpy(output, &packet, sizeof(packet));
    bytesReturned = sizeof(packet);

    return true;
}
