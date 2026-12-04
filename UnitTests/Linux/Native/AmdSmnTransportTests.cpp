// SPDX-License-Identifier: MPL-2.0

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "Shared/CPU/AmdCommonHardware.h"
#include "Shared/CPU/AmdThermalHardware.h"
#include "Shared/CPU/CpuIoctlPackets.h"
#include "Shared/PciVendorIdentifiers.h"

/// <summary>
/// Identifies simulated AMD and non-AMD CPUs.
/// </summary>
enum class CpuVendor
{
    /// <summary>
    /// Identifies a non-AMD processor that the handler must reject.
    /// </summary>
    NonAmd,

    /// <summary>
    /// Identifies an AMD processor.
    /// </summary>
    Amd
};

/// <summary>
/// Stores the decoded identity supplied to the production handler.
/// </summary>
struct CpuInfo
{
    /// <summary>
    /// Identifies the CPU vendor.
    /// </summary>
    CpuVendor Vendor;

    /// <summary>
    /// Identifies the CPUID family.
    /// </summary>
    std::uint32_t Family;

    /// <summary>
    /// Identifies the CPUID model.
    /// </summary>
    std::uint32_t Model;
};

/// <summary>
/// Serializes selector and data transfers in the handler.
/// </summary>
static std::mutex g_accessMutex;

/// <summary>
/// Stores the identity the CPUID test double returns.
/// </summary>
static CpuInfo s_cpu {};

/// <summary>
/// Stores the vendor ID the root complex test double returns.
/// </summary>
static std::uint16_t s_rootVendor = PciVendorIdentifiers::AmdVendorID;

/// <summary>
/// Contains each PCI register offset accessed during the request.
/// </summary>
static std::vector<std::uint64_t> s_offsets;

/// <summary>
/// Contains the last selector value written to simulated PCI configuration space.
/// </summary>
static std::uint32_t s_selector;

/// <summary>
/// Locates the generic SMN selector in simulated PCI configuration space.
/// </summary>
static constexpr auto AmdSmnAddress = AmdCommonHardware::AmdSmnAddressOffset;

/// <summary>
/// Locates the generic SMN data register in simulated PCI configuration space.
/// </summary>
static constexpr auto AmdSmnData = AmdCommonHardware::AmdSmnDataOffset;

/// <summary>
/// Copies and validates an input packet for the production handler.
/// </summary>
/// <typeparam name="T">The packet type containing size and version fields.</typeparam>
/// <param name="input">The request buffer.</param>
/// <param name="inputSize">The request capacity in bytes.</param>
/// <param name="packet">Receives the complete input packet before metadata validation.</param>
/// <param name="error">Receives EINVAL for an invalid buffer or packet metadata.</param>
/// <returns>Whether a complete version-one packet was copied.</returns>
template<typename T>
bool read_packet(const void* input, std::uint32_t inputSize, T& packet, int& error)
{
    if (input == nullptr || inputSize < sizeof(T))
    {
        error = EINVAL;

        return false;
    }

    std::memcpy(&packet, input, sizeof(T));

    if (packet.Size < sizeof(T) || packet.Version != 1)
    {
        error = EINVAL;

        return false;
    }

    return true;
}

/// <summary>
/// Checks the output buffer supplied to the production handler.
/// </summary>
/// <typeparam name="T">The response packet type.</typeparam>
/// <param name="output">The response buffer.</param>
/// <param name="outputSize">The available response capacity in bytes.</param>
/// <param name="error">Receives ENOBUFS for a missing or undersized response buffer.</param>
/// <returns>Whether the response buffer holds the complete packet.</returns>
template<typename T>
bool validate_packet_output(void* output, std::uint32_t outputSize, int& error)
{
    if (output == nullptr || outputSize < sizeof(T))
    {
        error = ENOBUFS;

        return false;
    }

    return true;
}

/// <summary>
/// Copies a successful response to the test's output buffer.
/// </summary>
/// <typeparam name="T">The response packet type.</typeparam>
/// <param name="packet">The packet to copy.</param>
/// <param name="output">The response destination.</param>
/// <param name="outputSize">The response capacity in bytes.</param>
/// <param name="bytesReturned">Receives the packet size on success.</param>
/// <param name="error">Receives zero on success, or ENOBUFS for an invalid destination.</param>
/// <returns>Whether the complete response was copied.</returns>
template<typename T>
bool write_packet(const T& packet, void* output, std::uint32_t outputSize, std::uint32_t& bytesReturned, int& error)
{
    if (!validate_packet_output<T>(output, outputSize, error))
    {
        return false;
    }

    std::memcpy(output, &packet, sizeof(T));
    bytesReturned = sizeof(T);
    error = 0;

    return true;
}

/// <summary>
/// Returns the simulated CPU identity.
/// </summary>
/// <param name="info">Receives the configured CPU vendor, family and model.</param>
/// <returns>True after copying the simulated identity.</returns>
static bool query_current_cpu_info(CpuInfo& info, int&)
{
    info = s_cpu;

    return true;
}

/// <summary>
/// Returns one host bridge for the generic SMN path.
/// </summary>
/// <returns>The fixed path identifying the simulated host bridge.</returns>
static std::vector<std::string> discover_amd_host_bridges()
{
    return { "simulated-host-bridge" };
}

/// <summary>
/// Accepts only the root-complex PCI address for the Family 15h path.
/// </summary>
/// <param name="segment">The PCI segment, which must be zero.</param>
/// <param name="bus">The PCI bus, which must be zero.</param>
/// <param name="device">The PCI device, which must be zero.</param>
/// <param name="function">The PCI function, which must be zero.</param>
/// <returns>The simulated root-complex configuration path.</returns>
static std::string pci_config_path(std::uint16_t segment, std::uint8_t bus, std::uint8_t device, std::uint8_t function)
{
    if (segment != 0 || bus != 0 || device != 0 || function != 0)
    {
        std::abort();
    }

    return "simulated-root-complex";
}

/// <summary>
/// Records and serves a simulated vendor ID or temperature data read.
/// </summary>
/// <param name="path">The root-complex or generic host-bridge path.</param>
/// <param name="offset">The PCI register offset to record.</param>
/// <param name="value">Receives the simulated vendor ID or register data.</param>
/// <param name="size">The expected register width in bytes.</param>
/// <returns>True for an expected register read.</returns>
static bool read_binary_at(const std::string& path, std::uint64_t offset, void* value, std::size_t size, int&)
{
    s_offsets.push_back(offset);

    if (path == "simulated-root-complex" && offset == 0 && size == sizeof(std::uint16_t))
    {
        *static_cast<std::uint16_t*>(value) = s_rootVendor;

        return true;
    }

    if (size == sizeof(std::uint32_t)
     && ((path == "simulated-root-complex" && offset == 0xBC)
      || (path == "simulated-host-bridge" && offset == 0x64)))
    {
        *static_cast<std::uint32_t*>(value) = 0x12340000;

        return true;
    }

    std::abort();
}

/// <summary>
/// Records a write to either supported SMN address selector.
/// </summary>
/// <param name="path">The root-complex or generic host-bridge path.</param>
/// <param name="offset">The PCI register offset to record.</param>
/// <param name="value">The selector value to store.</param>
/// <param name="size">The register width, which must be four bytes.</param>
/// <returns>True after recording an expected selector write.</returns>
static bool write_binary_at(const std::string& path, std::uint64_t offset, const void* value, std::size_t size, int&)
{
    s_offsets.push_back(offset);

    if (size != sizeof(std::uint32_t)
     || !((path == "simulated-root-complex" && offset == 0xB8)
       || (path == "simulated-host-bridge" && offset == 0x60)))
    {
        std::abort();
    }

    s_selector = *static_cast<const std::uint32_t*>(value);

    return true;
}

#include "BlackSharp.Native.Linux/src/CpuAmdSmnPlatformOperations.inc"

/// <summary>
/// Reports a failed test condition in both debug and release builds.
/// </summary>
/// <param name="condition">The tested result.</param>
/// <param name="message">The diagnostic printed when the result is false.</param>
/// <returns>Whether the assertion passed.</returns>
static bool expect(bool condition, const char* message)
{
    if (!condition)
    {
        std::fprintf(stderr, "%s\n", message);
    }

    return condition;
}

/// <summary>
/// Verifies that the legacy SMN selector is used only for Family 15h models 60h–7Fh.
/// </summary>
/// <returns>True if the tested requests use or skip the legacy selector as expected.</returns>
static bool test_family15_temperature()
{
    // Arrange: prepare an indirect temperature read through the first host bridge.
    CpuAmdSmnPacket packet { sizeof(packet), 1, 0, 0xD8200CA4, 0, 0 };
    CpuAmdSmnPacket response {};

    std::uint32_t bytes = 0;
    int error = 0;

    // Exercise the first and last models of each supported model range.
    for (const auto model : { 0x60u, 0x6Fu, 0x70u, 0x7Fu })
    {
        s_cpu = { CpuVendor::Amd, 0x15, model };
        s_offsets.clear();

        // Act: read the reported temperature through the production handler.
        const auto succeeded = handle_amd_smn(&packet, sizeof(packet), &response, sizeof(response), false, bytes, error);

        // Assert: verify the root complex identity, selector and returned data.
        if (!expect(succeeded && error == 0 && bytes == sizeof(response) && response.Value == 0x12340000
                 && s_selector == packet.Register && s_offsets == std::vector<std::uint64_t> { 0, 0xB8, 0xBC },
                    "The Family 15h reported temperature did not use the legacy indirect registers."))
        {
            return false;
        }
    }

    // Exercise CPUs outside the supported model ranges.
    for (const auto cpu : { CpuInfo { CpuVendor::Amd, 0x15, 0x5F }, CpuInfo { CpuVendor::Amd, 0x15, 0x80 },
                            CpuInfo { CpuVendor::Amd, 0x19, 0x61 }, CpuInfo { CpuVendor::NonAmd, 0x15, 0x61 } })
    {
        s_cpu = cpu;
        s_offsets.clear();

        // Act: send the same request with an unsupported CPU identity.
        const auto succeeded = handle_amd_smn(&packet, sizeof(packet), &response, sizeof(response), false, bytes, error);

        // Assert: unsupported CPUs never reach PCI configuration space.
        if (!expect(!succeeded && error == ENOTSUP && s_offsets.empty(),
                    "An ineligible CPU reached the Family 15h temperature selector."))
        {
            return false;
        }
    }

    // Arrange: select a valid CPU with a non-AMD root-complex vendor.
    s_cpu = { CpuVendor::Amd, 0x15, 0x61 };
    s_rootVendor = 0x8086;

    s_offsets.clear();

    // Act: request a temperature read on the mismatched root complex.
    const auto succeeded = handle_amd_smn(&packet, sizeof(packet), &response, sizeof(response), false, bytes, error);

    // Assert: only the vendor register was read.
    return expect(!succeeded && error == ENODEV && s_offsets == std::vector<std::uint64_t> { 0 },
                  "The Family 15h request selected a register on a non-AMD root complex.");
}

/// <summary>
/// Verifies that invalid read buffers and legacy CPUs never reach the Zen PCI selector.
/// </summary>
/// <returns>True if unsupported reads are rejected and the valid request uses the generic PCI register pair.</returns>
static bool test_zen_temperature()
{
    // Arrange: request the Zen temperature register on an earlier AMD CPU.
    CpuAmdSmnPacket packet { sizeof(packet), 1, 0, 0x00059800, 0, 0 };
    CpuAmdSmnPacket response {};

    std::uint32_t bytes = 0;
    int error = 0;

    s_cpu = { CpuVendor::Amd, 0x10, 0x04 };
    s_offsets.clear();

    // Act: send the Zen request for the Family 10h CPU.
    const auto legacySucceeded = handle_amd_smn(&packet, sizeof(packet), &response, sizeof(response), false, bytes, error);

    // Assert: no PCI operation occurs.
    if (!expect(!legacySucceeded && error == ENOTSUP && s_offsets.empty(),
                "A Family 10h CPU reached the Zen temperature selector."))
    {
        return false;
    }

    // Arrange: switch to a supported Zen family but supply an undersized output buffer.
    s_cpu = { CpuVendor::Amd, 0x19, 0x61 };

    // Act: send the read with an undersized output buffer.
    const auto shortSucceeded = handle_amd_smn(&packet, sizeof(packet), &response, sizeof(response) - 1, false, bytes, error);

    // Assert: short buffers cause no selector traffic.
    if (!expect(!shortSucceeded && error == ENOBUFS && s_offsets.empty(),
                "An undersized output buffer still selected an SMN register."))
    {
        return false;
    }

    // Act: repeat the read with the correctly sized output buffer.
    const auto succeeded = handle_amd_smn(&packet, sizeof(packet), &response, sizeof(response), false, bytes, error);

    // Assert: the supported CPU uses the generic Zen PCI pair.
    return expect(succeeded && response.Value == 0x12340000 && s_selector == packet.Register
              && s_offsets == std::vector<std::uint64_t> { 0x60, 0x64 },
                  "A Zen temperature read did not use the generic SMN registers.");
}

/// <summary>
/// Runs both temperature transport scenarios with simulated CPU and PCI responses.
/// </summary>
/// <returns>Zero when both transport scenarios pass, or one on failure.</returns>
int main()
{
    return test_family15_temperature() && test_zen_temperature() ? 0 : 1;
}
