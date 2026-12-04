// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Exchanges a local BMC command through the Linux IPMI driver's per-file response queue.
/// </summary>
/// <param name="descriptor">The open IPMI character device.</param>
/// <param name="messageID">The request ID used to correlate the response.</param>
/// <param name="packet">The validated request and response.</param>
/// <param name="error">Receives a transport error.</param>
/// <returns>Whether a correlated response was received.</returns>
bool exchange_linux_ipmi(int descriptor, long messageID, IPMI::Packet& packet, int& error)
{
    ipmi_system_interface_addr address {};
    address.addr_type = IPMI_SYSTEM_INTERFACE_ADDR_TYPE;
    address.channel   = IPMI_BMC_CHANNEL;
    address.lun       = packet.Lun;

    ipmi_req_settime request {};
    request.req.addr         = reinterpret_cast<unsigned char*>(&address);
    request.req.addr_len     = sizeof(address);
    request.req.msgid        = messageID;
    request.req.msg.netfn    = packet.NetFn;
    request.req.msg.cmd      = packet.Command;
    request.req.msg.data_len = static_cast<unsigned short>(packet.RequestLength);
    request.req.msg.data     = packet.Request;

    request.retries = 0;
    request.retry_time_ms = 1000;

    if (ioctl(descriptor, IPMICTL_SEND_COMMAND_SETTIME, &request) < 0)
    {
        error = errno;
        return false;
    }

    // Apply one absolute deadline across interrupted waits and unrelated events.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);

    // Wait for this command's response on the descriptor's private queue, skipping asynchronous notifications.
    for (;;)
    {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()).count();

        if (remaining <= 0)
        {
            error = ETIMEDOUT;
            return false;
        }

        pollfd waitDescriptor { descriptor, POLLIN, 0 };
        const auto ready = poll(&waitDescriptor, 1, static_cast<int>(remaining));

        if (ready < 0 && errno == EINTR)
        {
            continue;
        }

        if (ready <= 0 || (waitDescriptor.revents & POLLIN) == 0)
        {
            error = ready == 0 ? ETIMEDOUT : ready < 0 ? errno : EIO;
            return false;
        }

        unsigned char response[IPMI::MaximumResponseLength + 1] {};
        ipmi_system_interface_addr responseAddress {};
        ipmi_recv received {};

        received.addr         = reinterpret_cast<unsigned char*>(&responseAddress);
        received.addr_len     = sizeof(responseAddress);
        received.msg.data     = response;
        received.msg.data_len = sizeof(response);

        if (ioctl(descriptor, IPMICTL_RECEIVE_MSG, &received) < 0)
        {
            if (errno == EINTR || errno == EAGAIN)
            {
                continue;
            }

            error = errno;
            return false;
        }

        // Match replies to this file's request.
        if (received.recv_type != IPMI_RESPONSE_RECV_TYPE || received.msgid != request.req.msgid)
        {
            continue;
        }

        if (received.msg.netfn != (packet.NetFn | 1) || received.msg.cmd != packet.Command
         || received.msg.data_len < 1 || received.msg.data_len > sizeof(response))
        {
            error = EPROTO;
            return false;
        }

        // Linux includes the completion code in message data; the shared packet exposes it separately.
        packet.CompletionCode = response[0];
        packet.ResponseLength = received.msg.data_len - 1;

        std::memset(packet.Response, 0, sizeof(packet.Response));
        std::memcpy(packet.Response, response + 1, packet.ResponseLength);

        return true;
    }
}

/// <summary>
/// Opens the given interface under one of the standard Linux IPMI device names.
/// </summary>
/// <param name="index">The Linux IPMI interface index.</param>
/// <param name="error">Receives the open failure.</param>
/// <returns>The open descriptor or a negative value if it could not be opened.</returns>
int open_linux_ipmi(std::uint32_t index, int& error)
{
    const char* formats[] = { "/dev/ipmi%u", "/dev/ipmi/%u", "/dev/ipmidev/%u" };

    // Try the standard Linux IPMI device naming schemes for the same interface index.
    for (const auto format : formats)
    {
        char path[64] {};
        std::snprintf(path, sizeof(path), format, index);

        const auto descriptor = open(path, O_RDWR | O_CLOEXEC | O_NONBLOCK);

        if (descriptor >= 0)
        {
            return descriptor;
        }

        error = errno;

        if (error != ENOENT && error != ENOTDIR)
        {
            break;
        }
    }

    return -1;
}

/// <summary>
/// Validates the shared IPMI packet.
/// </summary>
/// <param name="input">The caller's request.</param>
/// <param name="inputSize">The available input size.</param>
/// <param name="output">The caller's response buffer.</param>
/// <param name="outputSize">The available output size.</param>
/// <param name="bytesReturned">Receives the returned packet size.</param>
/// <param name="error">Receives a transport error.</param>
/// <returns>Whether the exchange completed.</returns>
bool handle_ipmi_read(const void* input, std::uint32_t inputSize, void* output, std::uint32_t outputSize,
                      std::uint32_t& bytesReturned, int& error)
{
    if (!copy_input_to_output(input, inputSize, output, outputSize, sizeof(IPMI::Packet), error))
    {
        return false;
    }

    auto& packet = *static_cast<IPMI::Packet*>(output);

    if (!IPMI::IsMonitoringRequest(packet))
    {
        error = EINVAL;
        return false;
    }

    const auto descriptor = open_linux_ipmi(packet.Index, error);

    if (descriptor < 0)
    {
        return false;
    }

    // A fresh descriptor gives each command its own response queue.
    const auto succeeded = exchange_linux_ipmi(descriptor, 1, packet, error);

    close(descriptor);

    if (succeeded)
    {
        error = 0;
        bytesReturned = sizeof(packet);
    }

    return succeeded;
}
