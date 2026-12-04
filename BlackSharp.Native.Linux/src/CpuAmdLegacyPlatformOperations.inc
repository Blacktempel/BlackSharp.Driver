// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Reads the selected Family 0Fh core only after CPU and northbridge identity validation.
/// </summary>
/// <param name="input">Contains the versioned selector packet.</param>
/// <param name="inputSize">Specifies the input capacity.</param>
/// <param name="output">Receives the raw thermtrip register.</param>
/// <param name="outputSize">Specifies the output capacity.</param>
/// <param name="bytesReturned">Receives the successful packet size.</param>
/// <param name="error">Receives validation, unsupported-device, or I/O errors.</param>
/// <returns>Whether the allowlisted transaction completed.</returns>
bool handle_amd_legacy_thermtrip(const void* input, std::uint32_t inputSize, void* output,
    std::uint32_t outputSize, std::uint32_t& bytesReturned, int& error)
{
    if (!copy_input_to_output(input, inputSize, output, outputSize, sizeof(CpuAmdLegacyThermtripPacket), error))
    {
        return false;
    }

    auto& packet = *static_cast<CpuAmdLegacyThermtripPacket*>(output);

    if (packet.Size < sizeof(packet) || packet.Version != 1 || packet.CpuIndex > 1 || packet.CoreIndex > 1)
    {
        error = EINVAL;

        return false;
    }

    packet.Value = 0;

    CpuInfo info;

    if (!query_current_cpu_info(info, error))
    {
        return false;
    }

    if (info.Vendor != CpuVendor::Amd || info.Family != 0x0F)
    {
        error = ENOTSUP;

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);
    const auto device = static_cast<std::uint8_t>(AmdLegacyHardware::AmdLegacyBaseDevice + packet.CpuIndex);

    std::uint32_t identity = 0;

    if (!read_pci_u32(0, 0, device, AmdLegacyHardware::AmdLegacyMiscControlFunction, 0, identity, error))
    {
        return false;
    }

    if (identity != (static_cast<std::uint32_t>(AmdLegacyHardware::AmdFamily0FMiscControlDeviceID) << 16
        | PciVendorIdentifiers::AmdVendorID))
    {
        error = ENOTSUP;

        return false;
    }

    // Preserve HAWK's selector polarity: the historical cutoff is model 40 (decimal).
    const std::uint32_t selector = (packet.CoreIndex == 0) == (info.Model >= 40) ? 4u : 0u;

    if (!write_pci_u32(0, 0, device, AmdLegacyHardware::AmdLegacyMiscControlFunction,
            AmdLegacyHardware::AmdLegacyThermtripStatusOffset, selector, error)
     || !read_pci_u32(0, 0, device, AmdLegacyHardware::AmdLegacyMiscControlFunction,
            AmdLegacyHardware::AmdLegacyThermtripStatusOffset, packet.Value, error))
    {
        return false;
    }

    bytesReturned = sizeof(packet);

    return true;
}

/// <summary>
/// Reads adjacent legacy C2/C3 PM counters only for supported AMD CPUs and southbridges.
/// </summary>
/// <param name="input">Contains the versioned counter packet.</param>
/// <param name="inputSize">Specifies the input capacity.</param>
/// <param name="output">Receives the packed C2/C3 bytes.</param>
/// <param name="outputSize">Specifies the output capacity.</param>
/// <param name="bytesReturned">Receives the successful packet size.</param>
/// <param name="error">Receives validation, unsupported-device, or I/O errors.</param>
/// <returns>Whether both allowlisted counter reads completed.</returns>
bool handle_amd_legacy_cstate(const void* input, std::uint32_t inputSize, void* output,
    std::uint32_t outputSize, std::uint32_t& bytesReturned, int& error)
{
    if (!copy_input_to_output(input, inputSize, output, outputSize, sizeof(CpuAmdLegacyCstateResidencyPacket), error))
    {
        return false;
    }

    auto& packet = *static_cast<CpuAmdLegacyCstateResidencyPacket*>(output);

    if (packet.Size < sizeof(packet) || packet.Version != 1)
    {
        error = EINVAL;

        return false;
    }

    packet.Value = 0;

    CpuInfo info;

    if (!query_current_cpu_info(info, error))
    {
        return false;
    }

    if (info.Vendor != CpuVendor::Amd || info.Family < 0x10 || info.Family > 0x16)
    {
        error = ENOTSUP;

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);
    std::uint32_t identity = 0;

    if (!read_pci_u32(0, 0, AmdLegacyHardware::AmdLegacySouthbridgeDevice, 0, 0, identity, error))
    {
        return false;
    }

    std::uint8_t index = 0x9C;

    if (identity == AmdLegacyHardware::AmdLegacyAtiSbDevice)
    {
        std::uint8_t revision = 0;

        if (!read_binary_at(pci_config_path(0, 0, AmdLegacyHardware::AmdLegacySouthbridgeDevice, 0),
                8, &revision, sizeof(revision), error))
        {
            return false;
        }

        index = revision < 0x40 ? 0xB3 : 0x9C;
    }
    else if (identity != AmdLegacyHardware::AmdLegacyHudson2Device
          && identity != AmdLegacyHardware::AmdLegacyBoltonDevice)
    {
        error = ENOTSUP;

        return false;
    }

    std::uint8_t c2 = 0;
    std::uint8_t c3 = 0;

    if (!write_binary_at("/dev/port", AmdLegacyHardware::AmdLegacyCstateIndexPort, &index, sizeof(index), error)
     || !read_binary_at("/dev/port", AmdLegacyHardware::AmdLegacyCstateDataPort, &c2, sizeof(c2), error))
    {
        return false;
    }

    ++index;

    if (!write_binary_at("/dev/port", AmdLegacyHardware::AmdLegacyCstateIndexPort, &index, sizeof(index), error)
     || !read_binary_at("/dev/port", AmdLegacyHardware::AmdLegacyCstateDataPort, &c3, sizeof(c3), error))
    {
        return false;
    }

    packet.Value = c2 | (static_cast<std::uint32_t>(c3) << 8);
    bytesReturned = sizeof(packet);

    return true;
}
