// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Selects an AMD SMN register and transfers its value under the caller's access lock.
/// </summary>
/// <param name="configPath">The host bridge PCI configuration path.</param>
/// <param name="smnRegister">The SMN register address.</param>
/// <param name="write">Whether to write to the selected register.</param>
/// <param name="value">The value to write or the destination for a read.</param>
/// <param name="error">Receives the error code on failure.</param>
/// <returns>True when the selector and data transfers succeed.</returns>
bool access_amd_smn_raw_locked(
    const std::string& configPath,
    std::uint32_t smnRegister,
    bool write,
    std::uint32_t& value,
    int& error)
{
    if (!write_binary_at(
            configPath,
            AmdSmnAddress,
            &smnRegister,
            sizeof(smnRegister),
            error))
    {
        return false;
    }

    return write
        ? write_binary_at(
            configPath,
            AmdSmnData,
            &value,
            sizeof(value),
            error)
        : read_binary_at(
            configPath,
            AmdSmnData,
            &value,
            sizeof(value),
            error);
}

/// <summary>
/// Reads reported temperature through the Family 15h root complex's indirect PCI registers.
/// </summary>
/// <param name="value">Receives the reported temperature register value.</param>
/// <param name="error">Receives the error code on failure.</param>
/// <returns>True when the AMD root complex accepts the selector and returns the data.</returns>
bool read_amd_family15_temperature(std::uint32_t& value, int& error)
{
    const auto configPath = pci_config_path(0, 0, 0, 0);
    std::uint16_t vendor = 0;

    if (!read_binary_at(configPath, 0, &vendor, sizeof(vendor), error))
    {
        return false;
    }

    if (vendor != PciVendorIdentifiers::AmdVendorID)
    {
        error = ENODEV;

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    // Select the reported temperature register through the Family 15h PCI address register.
    constexpr auto temperatureRegister = AmdThermalHardware::AmdFamily15ReportedTemperatureRegister;

    if (!write_binary_at(
            configPath,
            AmdThermalHardware::AmdFamily15TemperatureAddressOffset,
            &temperatureRegister,
            sizeof(temperatureRegister),
            error))
    {
        return false;
    }

    return read_binary_at(
        configPath,
        AmdThermalHardware::AmdFamily15TemperatureDataOffset,
        &value,
        sizeof(value),
        error);
}

/// <summary>
/// Dispatches AMD SMN requests to the matching PCI interface for the current processor family.
/// </summary>
/// <param name="input">The request packet.</param>
/// <param name="inputSize">The available request bytes.</param>
/// <param name="output">The destination for a read response.</param>
/// <param name="outputSize">The available response bytes.</param>
/// <param name="write">Whether the request writes the selected register.</param>
/// <param name="bytesReturned">Receives the response size for a successful read.</param>
/// <param name="error">Receives zero on success or the error code on failure.</param>
/// <returns>True when the request succeeds on a supported AMD processor.</returns>
bool handle_amd_smn(
    const void* input,
    std::uint32_t inputSize,
    void* output,
    std::uint32_t outputSize,
    bool write,
    std::uint32_t& bytesReturned,
    int& error)
{
    CpuAmdSmnPacket packet {};

    if (!read_packet(input, inputSize, packet, error)
     || (!write && !validate_packet_output<CpuAmdSmnPacket>(output, outputSize, error)))
    {
        return false;
    }

    CpuInfo info;

    if (!query_current_cpu_info(info, error))
    {
        return false;
    }

    if (info.Vendor != CpuVendor::Amd)
    {
        error = ENOTSUP;

        return false;
    }

    if (packet.Register == AmdThermalHardware::AmdFamily15ReportedTemperatureRegister)
    {
        if (write || packet.HostBridgeIndex != 0
         || !AmdThermalHardware::IsAmdFamily15IndirectTemperatureModel(info.Family, info.Model))
        {
            error = ENOTSUP;

            return false;
        }

        return read_amd_family15_temperature(packet.Value, error)
            && write_packet(packet, output, outputSize, bytesReturned, error);
    }

    if (!AmdThermalHardware::IsAmdZenSmnFamily(info.Family))
    {
        error = ENOTSUP;

        return false;
    }

    const auto hostBridges = discover_amd_host_bridges();

    if (packet.HostBridgeIndex >= hostBridges.size())
    {
        error = ENODEV;

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    if (!access_amd_smn_raw_locked(hostBridges[packet.HostBridgeIndex], packet.Register, write, packet.Value, error))
    {
        return false;
    }

    if (!write)
    {
        return write_packet(packet, output, outputSize, bytesReturned, error);
    }

    error = 0;

    return true;
}
