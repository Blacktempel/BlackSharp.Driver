// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Serializes H13SRA-TF SPD operations within this native library.
/// </summary>
std::mutex g_h13SraSpdMutex;

/// <summary>
/// Stores successful SPD hub identity checks by DIMM slot.
/// </summary>
bool g_h13SraThermalHubVerified[H13SRASpdProtocol::SlotCount] {};

/// <summary>
/// Tracks one open BMC device for an H13SRA-TF SPD operation.
/// </summary>
struct LinuxH13SraSpdExchange
{
    /// <summary>
    /// Holds the descriptor for the primary Linux IPMI interface.
    /// </summary>
    int Descriptor;

    /// <summary>
    /// Identifies the next command on the descriptor's response queue.
    /// </summary>
    long NextMessageID = 1;

    /// <summary>
    /// Stores the most recent IPMI exchange failure.
    /// </summary>
    int Error = 0;
};

/// <summary>
/// Exchanges one BMC bridge command on the operation's IPMI descriptor.
/// </summary>
/// <param name="context">The current Linux IPMI exchange state.</param>
/// <param name="packet">The command and its response.</param>
/// <returns>Whether the correlated response arrived.</returns>
bool exchange_linux_h13sra_spd(void* context, IPMI::Packet& packet)
{
    auto& state = *static_cast<LinuxH13SraSpdExchange*>(context);

    // Each request needs a distinct ID.
    const auto messageID = state.NextMessageID++;

    return exchange_linux_ipmi(state.Descriptor, messageID, packet, state.Error);
}

/// <summary>
/// Converts a BMC SPD operation result to a Linux error.
/// </summary>
/// <param name="result">The result from the shared SPD operation.</param>
/// <param name="transportError">The most recent Linux IPMI exchange error.</param>
/// <returns>Zero on success or the corresponding errno.</returns>
int get_linux_h13sra_spd_error(H13SRASpdProtocol::ReadResult result, int transportError)
{
    using H13SRASpdProtocol::ReadResult;

    switch (result)
    {
        case ReadResult::Success:
            return 0;
        case ReadResult::TransportFailure:
            return transportError != 0 ? transportError : EIO;
        case ReadResult::UnsupportedHub:
            return ENODATA;
        case ReadResult::Retry:
            return EAGAIN;
        case ReadResult::InvalidResponse:
            return EBADMSG;
        case ReadResult::RestoreFailure:
            return EIO;
    }

    return EIO;
}

/// <summary>
/// Validates a typed H13SRA-TF SPD request. Runs it through the local BMC on matching systems.
/// </summary>
/// <param name="thermal">Whether the request reads a thermal register.</param>
/// <param name="input">The caller's request.</param>
/// <param name="inputSize">The available input size.</param>
/// <param name="output">The caller's response buffer.</param>
/// <param name="outputSize">The available output size.</param>
/// <param name="bytesReturned">Receives the returned packet size.</param>
/// <param name="error">Receives the Linux error.</param>
/// <returns>Whether the operation returned an SPD result or a BMC completion code.</returns>
bool handle_h13sra_spd_read(bool thermal, const void* input, std::uint32_t inputSize,
                           void* output, std::uint32_t outputSize,
                           std::uint32_t& bytesReturned, int& error)
{
    if (!copy_input_to_output(input, inputSize, output, outputSize, sizeof(IPMI::Packet), error))
    {
        return false;
    }

    auto& packet = *static_cast<IPMI::Packet*>(output);

    const auto validRequest = thermal
        ? H13SRASpdProtocol::IsThermalReadRequest(packet)
        : H13SRASpdProtocol::IsPageReadRequest(packet);

    if (!validRequest)
    {
        error = EINVAL;
        return false;
    }

    const auto manufacturer = read_text_file("/sys/class/dmi/id/board_vendor");
    const auto product      = read_text_file("/sys/class/dmi/id/board_name");

    if (::strcasecmp(manufacturer.c_str(), "Supermicro") != 0
     || ::strcasecmp(product.c_str(), "H13SRA-TF") != 0)
    {
        error = ENODEV;
        return false;
    }

    std::lock_guard<std::mutex> guard(g_h13SraSpdMutex);

    const auto descriptor = open_linux_ipmi(packet.Index, error);

    if (descriptor < 0)
    {
        return false;
    }

    // Serialize cooperating users of the same device node. Closing the descriptor releases the advisory lock.
    if (::flock(descriptor, LOCK_EX | LOCK_NB) < 0)
    {
        error = errno == EWOULDBLOCK ? EBUSY : errno;
        ::close(descriptor);

        return false;
    }

    LinuxH13SraSpdExchange state { descriptor };

    const auto result = thermal
        ? H13SRASpdProtocol::ReadThermalRegister(
            packet, exchange_linux_h13sra_spd, &state, g_h13SraThermalHubVerified[packet.Request[0]])
        : H13SRASpdProtocol::ReadPage(packet, exchange_linux_h13sra_spd, &state);

    ::close(descriptor);

    error = get_linux_h13sra_spd_error(result, state.Error);

    if (error != 0)
    {
        return false;
    }

    bytesReturned = sizeof(packet);

    return true;
}
