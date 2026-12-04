// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Executes an allowlisted AMD SMU message against the validated register-BAR mapping.
/// </summary>
/// <param name="mapping">Contains the two SMU mailbox triplets.</param>
/// <param name="alternate">Selects the alternate mailbox.</param>
/// <param name="message">The backend-selected telemetry command.</param>
/// <param name="hasArgument">Whether the argument supplies command input.</param>
/// <param name="argument">Supplies optional input and receives firmware output.</param>
/// <param name="error">Receives ETIMEDOUT when mailbox polling expires or EPROTO when firmware rejects the exchange.</param>
/// <returns>Whether firmware acknowledged the message.</returns>
bool send_amd_gpu_message(MappedPciResource& mapping, bool alternate, std::uint32_t message,
    bool hasArgument, std::uint32_t& argument, int& error)
{
    using namespace AmdGpuMemoryTemperature;

    const auto result = SendMessage(
        [&mapping](std::uint32_t offset)
        {
            return read_gpu_u32(mapping.data() + offset - MailboxMappingBase);
        },
        [&mapping](std::uint32_t offset, std::uint32_t value)
        {
            auto address = reinterpret_cast<volatile std::uint32_t*>(mapping.data() + offset - MailboxMappingBase);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            *address = value;
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
        },
        [](std::uint32_t microseconds)
        {
            delay_gpu_i2c(microseconds);
        },
        alternate, message, hasArgument, argument);

    if (result != MessageResult::Success)
    {
        error = result == MessageResult::Timeout ? ETIMEDOUT : EPROTO;

        return false;
    }

    return true;
}

/// <summary>
/// Reads and decodes Cedar GPU telemetry through the display adapter's read-only BAR2 mapping.
/// </summary>
/// <param name="input">The versioned PCI-address request.</param>
/// <param name="inputSize">The input packet capacity in bytes.</param>
/// <param name="output">Receives the completed telemetry packet.</param>
/// <param name="outputSize">The output packet capacity in bytes.</param>
/// <param name="bytesReturned">Receives the packet size on success.</param>
/// <param name="error">Receives the validation or resource error.</param>
/// <returns>Whether the adapter's telemetry window was validated and read.</returns>
bool handle_amd_cedar_telemetry_read(const void* input, std::uint32_t inputSize, void* output,
    std::uint32_t outputSize, std::uint32_t& bytesReturned, int& error)
{
    using namespace AmdCedarGpuTelemetry;

    if (!copy_input_to_output(input, inputSize, output, outputSize, sizeof(AmdCedarGpuTelemetryPacket), error))
    {
        return false;
    }

    auto& packet = *static_cast<AmdCedarGpuTelemetryPacket*>(output);

    if (packet.Size < sizeof(packet) || packet.Version != 1 || packet.Device >= 32 || packet.Function >= 8
     || packet.Reserved0 != 0 || packet.Reserved1 != 0)
    {
        error = EINVAL;

        return false;
    }

    std::lock_guard<std::mutex> guard(g_accessMutex);

    const auto devicePath = std::filesystem::path(
        pci_config_path(packet.Segment, packet.Bus, packet.Device, packet.Function)).parent_path();

    if (read_text_file(devicePath / "power_state") != "D0")
    {
        error = ENODEV;

        return false;
    }

    std::uint32_t identity      = 0;
    std::uint32_t classRevision = 0;
    std::uint32_t registerBar   = 0;
    std::uint16_t command       = 0;

    if (!read_pci_u32(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciVendorIDOffset, identity, error)
     || !read_pci_u32(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciClassOffset   , classRevision, error)
     || !read_pci_u16(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciCommandOffset , command, error)
     || !read_pci_u32(packet.Segment, packet.Bus, packet.Device, packet.Function, RegisterBarOffset, registerBar, error))
    {
        return false;
    }

    if (static_cast<std::uint16_t>(identity) != PciVendorIdentifiers::AtiVendorID
     || static_cast<std::uint16_t>(identity >> 16) != CedarDeviceID
     || (classRevision >> 24) != AmdGpuMemoryTemperature::PciDisplayBaseClass
     || (registerBar & AmdGpuMemoryTemperature::PciBarIoSpace) != 0)
    {
        error = ENOTSUP;

        return false;
    }

    if ((command & AmdGpuMemoryTemperature::PciCommandMemory) == 0
     || read_text_file(devicePath / "power_state") != "D0")
    {
        error = ENODEV;

        return false;
    }

    MappedPciResource registers((devicePath / "resource2").string(), RegisterWindowOffset, RegisterWindowSize, false, error);

    if (!registers.valid())
    {
        return false;
    }

    if (read_text_file(devicePath / "power_state") != "D0")
    {
        error = ENODEV;

        return false;
    }

    ReadTelemetry([&registers](std::uint32_t offset)
    {
        return read_gpu_u32(registers.data() + offset - RegisterWindowOffset);
    }, packet);

    bytesReturned = sizeof(packet);

    return true;
}

/// <summary>
/// Copies individual AMD memory temperatures from an exact supported firmware table.
/// </summary>
/// <param name="input">Identifies the requested PCI display adapter.</param>
/// <param name="inputSize">Specifies the input packet capacity.</param>
/// <param name="output">Receives the validated table metadata and raw temperature bit patterns.</param>
/// <param name="outputSize">Specifies the output packet capacity.</param>
/// <param name="bytesReturned">Receives the complete successful packet size.</param>
/// <param name="error">Receives validation, device, mapping, or firmware errors.</param>
/// <returns>Whether a supported table was refreshed and copied.</returns>
bool handle_amd_memory_temperature_read(const void* input, std::uint32_t inputSize, void* output,
    std::uint32_t outputSize, std::uint32_t& bytesReturned, int& error)
{
    using namespace AmdGpuMemoryTemperature;

    if (!copy_input_to_output(input, inputSize, output, outputSize, sizeof(AmdGpuMemoryTemperaturePacket), error))
    {
        return false;
    }

    auto& packet = *static_cast<AmdGpuMemoryTemperaturePacket*>(output);

    if (packet.Size < sizeof(packet) || packet.Version != 1 || packet.Device >= 32 || packet.Function >= 8
     || packet.Reserved0 != 0 || packet.Reserved1 != 0)
    {
        error = EINVAL;

        return false;
    }

    packet.TableVersion = 0;
    packet.Family = 0;
    packet.SensorCount = 0;

    std::fill(std::begin(packet.TemperatureRawValues), std::end(packet.TemperatureRawValues), 0u);

    // Serialize the complete mailbox, aperture translation, and VRAM copy, not just individual register accesses.
    std::lock_guard<std::mutex> guard(g_accessMutex);

    std::uint32_t identity = 0;
    std::uint32_t classRevision = 0;
    std::uint16_t command = 0;
    std::uint32_t vramBar = 0;
    std::uint32_t registerBar = 0;

    if (!read_pci_u32(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciVendorIDOffset   , identity     , error)
     || !read_pci_u32(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciClassOffset      , classRevision, error)
     || !read_pci_u16(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciCommandOffset    , command      , error)
     || !read_pci_u32(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciVramBarOffset    , vramBar      , error)
     || !read_pci_u32(packet.Segment, packet.Bus, packet.Device, packet.Function, AmdGpuMemoryTemperature::PciRegisterBarOffset, registerBar  , error))
    {
        return false;
    }

    const auto deviceID = static_cast<std::uint16_t>(identity >> 16);

    if ((identity & 0xFFFFu) != PciVendorIdentifiers::AtiVendorID
     || (classRevision >> 24) != AmdGpuMemoryTemperature::PciDisplayBaseClass || !IsSupportedDevice(deviceID)
     || (vramBar & AmdGpuMemoryTemperature::PciBarIoSpace) != 0
     || (registerBar & AmdGpuMemoryTemperature::PciBarIoSpace) != 0)
    {
        error = ENOTSUP;

        return false;
    }

    if ((command & AmdGpuMemoryTemperature::PciCommandMemory) == 0)
    {
        error = ENODEV;

        return false;
    }

    const auto devicePath = std::filesystem::path(
        pci_config_path(packet.Segment, packet.Bus, packet.Device, packet.Function)).parent_path();

    const auto registerPath = (devicePath / "resource5").string();

    MappedPciResource mailbox(registerPath, MailboxMappingBase, MailboxMappingSize, true, error);

    if (!mailbox.valid())
    {
        return false;
    }

    // Only HAWK's fixed telemetry queries and refresh message reach the shared mailbox implementation.
    std::uint32_t smuVersion   = 0;
    std::uint32_t tableVersion = 0;

    if (!send_amd_gpu_message(mailbox, false, 2, false, smuVersion, error)
     || !send_amd_gpu_message(mailbox, true, GetTableVersionMessage(deviceID), false, tableVersion, error))
    {
        return false;
    }

    TableLayout layout {};

    if (!TryGetLayout(tableVersion, layout))
    {
        error = ENOTSUP;

        return false;
    }

    std::uint32_t addressHigh = 0;
    std::uint32_t addressLow = 0;
    std::uint32_t updateArgument = layout.Family <= 6 ? 5 : 4;

    if (!send_amd_gpu_message(mailbox, true, 7, false, addressHigh, error)
     || !send_amd_gpu_message(mailbox, true, 8, false, addressLow, error)
     || !send_amd_gpu_message(mailbox, true, 9, true, updateArgument, error))
    {
        return false;
    }

    MappedPciResource aperture(registerPath, ApertureMappingBase, ApertureMappingSize, false, error);

    if (!aperture.valid())
    {
        return false;
    }

    std::uint64_t apertureStart = 0;
    std::uint64_t apertureEnd = 0;

    if (layout.Family == 4)
    {
        const auto value = read_gpu_u32(aperture.data() + ApertureLegacy - ApertureMappingBase);

        apertureStart = static_cast<std::uint64_t>(value & 0xFFFFu) << 24;
        apertureEnd   = static_cast<std::uint64_t>(value >> 16) << 24;
    }
    else
    {
        const auto index = layout.Family == 8 ? 1u : 0u;

        apertureStart = static_cast<std::uint64_t>(read_gpu_u32(aperture.data() + ApertureStarts[index] - ApertureMappingBase) & 0xFFFFFFu) << 24;
        apertureEnd   = static_cast<std::uint64_t>(read_gpu_u32(aperture.data() + ApertureEnds  [index] - ApertureMappingBase) & 0xFFFFFFu) << 24;
    }

    const auto tableAddress = (static_cast<std::uint64_t>(addressHigh) << 32) | addressLow;

    std::uint64_t tableOffset = 0;

    if (!TryGetTableOffset(apertureStart, apertureEnd, tableAddress, tableOffset))
    {
        error = EIO;

        return false;
    }

    // resource0 is the kernel-resolved VRAM BAR: no firmware address is ever passed directly to /dev/mem.
    MappedPciResource table((devicePath / "resource0").string(), tableOffset, TableMappingSize, false, error);

    if (!table.valid())
    {
        return false;
    }

    for (std::uint32_t index = 0; index < layout.Count; ++index)
    {
        packet.TemperatureRawValues[index] = read_gpu_u32(table.data() + layout.FirstOffset + layout.Stride * index);
    }

    packet.TableVersion = tableVersion;
    packet.Family       = layout.Family;
    packet.SensorCount  = layout.Count;

    bytesReturned = sizeof(packet);

    return true;
}
