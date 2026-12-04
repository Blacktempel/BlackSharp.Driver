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

#include "Shared/CPU/AmdLegacyHardware.h"
#include "Shared/CPU/AmdCommonHardware.h"
#include "Shared/PciVendorIdentifiers.h"
#include "BlackSharp.Native.Linux/src/AmdLegacyBusCalibration.h"

/// <summary>
/// Supplies the CPU identities consumed by the isolated production handlers.
/// </summary>
enum class CpuVendor
{
    /// <summary>
    /// Represents an unrecognized processor vendor.
    /// </summary>
    Unknown,

    /// <summary>
    /// Represents an Intel processor that must be rejected by the AMD handlers.
    /// </summary>
    Intel,

    /// <summary>
    /// Represents an AMD processor.
    /// </summary>
    Amd,
};

/// <summary>
/// Supplies simulated CPUID results for CPU tests.
/// </summary>
struct CpuInfo
{
    /// <summary>
    /// Identifies the simulated processor vendor.
    /// </summary>
    CpuVendor Vendor = CpuVendor::Amd;

    /// <summary>
    /// Identifies the simulated processor family.
    /// </summary>
    std::uint32_t Family = 0x0F;

    /// <summary>
    /// Identifies the simulated processor model.
    /// </summary>
    std::uint32_t Model = 40;
};

/// <summary>
/// Serializes simulated selector and data transactions in the production handlers.
/// </summary>
std::mutex g_accessMutex;

/// <summary>
/// Contains the simulated processor identity.
/// </summary>
static CpuInfo s_cpu;

/// <summary>
/// Contains the simulated PCI vendor/device dword.
/// </summary>
static std::uint32_t s_identity = 0x11031022;

/// <summary>
/// Contains the simulated southbridge revision.
/// </summary>
static std::uint8_t s_revision = 0x40;

/// <summary>
/// Records the selected PCI thermtrip core.
/// </summary>
static std::uint32_t s_selector;

/// <summary>
/// Records the northbridge device selected by the handler.
/// </summary>
static std::uint8_t s_pciDevice;

/// <summary>
/// Records each PM index write in order.
/// </summary>
static std::vector<std::uint8_t> s_indices;

/// <summary>
/// Counts reads of the thermtrip register.
/// </summary>
static unsigned int s_thermtripReads;

/// <summary>
/// Counts reads of the southbridge PM data port.
/// </summary>
static unsigned int s_portReads;

/// <summary>
/// Injects an I/O failure before a PCI selector write.
/// </summary>
static bool s_failPciWrite;

/// <summary>
/// Injects an I/O failure before a PM data read.
/// </summary>
static bool s_failPortRead;

/// <summary>
/// Validates both buffer capacities and copies a complete request when the buffers differ.
/// </summary>
/// <param name="input">The request buffer.</param>
/// <param name="inputSize">The request capacity in bytes.</param>
/// <param name="output">The response buffer.</param>
/// <param name="outputSize">The response capacity in bytes.</param>
/// <param name="requiredSize">The required packet length in bytes.</param>
/// <param name="error">Receives EINVAL when a buffer is missing or too small.</param>
/// <returns>Whether both buffers hold the complete packet.</returns>
static bool copy_input_to_output(const void* input, std::uint32_t inputSize, void* output,
    std::uint32_t outputSize, std::size_t requiredSize, int& error)
{
    if (!input || !output || inputSize < requiredSize || outputSize < requiredSize)
    {
        error = EINVAL;

        return false;
    }

    if (input != output)
    {
        std::memcpy(output, input, requiredSize);
    }

    return true;
}

/// <summary>
/// Returns the simulated processor identity.
/// </summary>
/// <param name="info">Receives the simulated CPUID fields.</param>
/// <returns>True after copying the identity.</returns>
static bool query_current_cpu_info(CpuInfo& info, int&)
{
    info = s_cpu;

    return true;
}

/// <summary>
/// Supplies the simulated PCI value for an expected identity or thermtrip register.
/// </summary>
/// <param name="segment">The PCI segment, which must be zero.</param>
/// <param name="bus">The PCI bus, which must be zero.</param>
/// <param name="device">The PCI device recorded for the test assertions.</param>
/// <param name="function">The PCI function, which must be zero or three.</param>
/// <param name="offset">The simulated identity or thermtrip register offset.</param>
/// <param name="value">Receives the simulated register value.</param>
/// <returns>True for an expected register access.</returns>
static bool read_pci_u32(std::uint16_t segment, std::uint8_t bus, std::uint8_t device,
    std::uint8_t function, std::uint16_t offset, std::uint32_t& value, int&)
{
    if (segment != 0 || bus != 0 || (function != 0 && function != 3))
    {
        std::abort();
    }

    s_pciDevice = device;

    if (offset == 0)
    {
        value = s_identity;
    }
    else if (offset == 0xE4)
    {
        ++s_thermtripReads;

        value = 0x12345678;
    }
    else
    {
        std::abort();
    }

    return true;
}

/// <summary>
/// Records the simulated core selector or returns an injected write failure.
/// </summary>
/// <param name="segment">The PCI segment, which must be zero.</param>
/// <param name="bus">The PCI bus, which must be zero.</param>
/// <param name="function">The PCI function, which must be three.</param>
/// <param name="offset">The thermtrip register offset.</param>
/// <param name="value">The core-selector value to record.</param>
/// <param name="error">Receives EIO when selector writes are configured to fail.</param>
/// <returns>Whether the simulated selector write completed.</returns>
static bool write_pci_u32(std::uint16_t segment, std::uint8_t bus, std::uint8_t,
    std::uint8_t function, std::uint16_t offset, std::uint32_t value, int& error)
{
    if (segment != 0 || bus != 0 || function != 3 || offset != 0xE4)
    {
        std::abort();
    }

    if (s_failPciWrite)
    {
        error = EIO;

        return false;
    }

    s_selector = value;

    return true;
}

/// <summary>
/// Returns the path identifying the simulated PCI revision file.
/// </summary>
/// <returns>The fixed simulated PCI configuration path.</returns>
static std::string pci_config_path(std::uint16_t, std::uint8_t, std::uint8_t, std::uint8_t)
{
    return "fake-pci-config";
}

/// <summary>
/// Supplies the revision or residency byte from the matching simulated register.
/// </summary>
/// <param name="path">The simulated PCI configuration path or PM port path.</param>
/// <param name="offset">The byte offset identifying the simulated register.</param>
/// <param name="value">Receives the revision or residency byte.</param>
/// <param name="size">The requested byte count, which must be one.</param>
/// <param name="error">Receives EIO when PM port reads are configured to fail.</param>
/// <returns>Whether the simulated byte read completed.</returns>
static bool read_binary_at(const std::string& path, std::uint64_t offset, void* value, std::size_t size, int& error)
{
    if (size != 1)
    {
        std::abort();
    }

    if (path == "fake-pci-config" && offset == 8)
    {
        *static_cast<std::uint8_t*>(value) = s_revision;
    }
    else if (path == "/dev/port" && offset == 0xCD7)
    {
        if (s_failPortRead)
        {
            error = EIO;

            return false;
        }

        *static_cast<std::uint8_t*>(value) = ++s_portReads == 1 ? 0x12 : 0x34;
    }
    else
    {
        std::abort();
    }

    return true;
}

/// <summary>
/// Records a one-byte write to the simulated PM index port.
/// </summary>
/// <param name="path">The PM port path.</param>
/// <param name="offset">The PM index port offset.</param>
/// <param name="value">The byte to record in the index history.</param>
/// <param name="size">The transfer length, which must be one byte.</param>
/// <returns>True after recording an expected index write.</returns>
static bool write_binary_at(const std::string& path, std::uint64_t offset, const void* value, std::size_t size, int&)
{
    if (path != "/dev/port" || offset != 0xCD6 || size != 1)
    {
        std::abort();
    }

    s_indices.push_back(*static_cast<const std::uint8_t*>(value));

    return true;
}

// Compile the original handlers against the simulated transport and identity queries.
#include "BlackSharp.Native.Linux/src/CpuAmdLegacyPlatformOperations.inc"

namespace
{
    /// <summary>
    /// Reports failed assertions in release builds.
    /// </summary>
    /// <param name="condition">The tested result.</param>
    /// <param name="message">The diagnostic printed when the result is false.</param>
    /// <returns>Whether the assertion passed.</returns>
    bool expect(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "%s\n", message);
        }

        return condition;
    }

    /// <summary>
    /// Verifies the PMU coverage, calibration duration and legacy COFVID acceptance rules.
    /// </summary>
    /// <returns>Whether only the stable sample was accepted.</returns>
    bool test_calibration_sample()
    {
        // Arrange: prepare a stable 100 microsecond sample with a changed voltage ID.
        CpuClockMeasurementPacket packet {};
        packet.ReferenceStart = 0x123;
        packet.ReferenceEnd   = 0x323;

        const AmdLegacyBusCalibration::PerfRead reading { 150000, 100000, 99000 };

        // Act: evaluate the stable sample and variants with different frequency or perf timing.
        const auto stable       = AmdLegacyBusCalibration::IsValidSample(packet, reading, 100000, 100000);
        const auto multiplexed  = AmdLegacyBusCalibration::IsValidSample(packet, { 150000, 100000, 98999 }, 100000, 100000);
        const auto descheduled  = AmdLegacyBusCalibration::IsValidSample(packet, { 150000, 94999, 94999 }, 100000, 100000);
        const auto overrun      = AmdLegacyBusCalibration::IsValidSample(packet, reading, 100000, 200001);
        const auto noCycles     = AmdLegacyBusCalibration::IsValidSample(packet, { 0, 100000, 99000 }, 100000, 100000);

        packet.ReferenceEnd = 0x324;
        const auto changedClock = AmdLegacyBusCalibration::IsValidSample(packet, reading, 100000, 100000);

        // Assert: only the stable sample meets the timing and frequency requirements.
        return expect(stable && !multiplexed && !descheduled && !overrun && !noCycles && !changedClock,
                      "The AMD legacy bus calibration accepted an unstable sample or rejected a stable one.");
    }

    /// <summary>
    /// Verifies the APERF sample's timing, counter progress and stable COFVID fields.
    /// </summary>
    /// <returns>Whether only the active sample with stable frequency was accepted.</returns>
    bool test_aperf_calibration_sample()
    {
        // Arrange: prepare a running APERF counter and a stable frequency setting.
        CpuClockMeasurementPacket packet {};
        packet.CounterStart   = 0x10000;
        packet.CounterEnd     = 0x40000;
        packet.ReferenceStart = 0x101;
        packet.ReferenceEnd   = 0x301;

        // Act: validate the active window and variants with inadequate CPU time or a time overrun.
        const auto stable      = AmdLegacyBusCalibration::IsValidAperfSample(packet, 1000000, 1000000, 950000);
        const auto descheduled = AmdLegacyBusCalibration::IsValidAperfSample(packet, 1000000, 1000000, 949999);
        const auto overrun     = AmdLegacyBusCalibration::IsValidAperfSample(packet, 1000000, 2000001, 2000001);

        packet.ReferenceEnd = packet.ReferenceStart + 1;
        const auto changedClock = AmdLegacyBusCalibration::IsValidAperfSample(packet, 1000000, 1000000, 1000000);

        packet.ReferenceEnd = packet.ReferenceStart;
        packet.CounterEnd   = packet.CounterStart - 1;
        const auto counterReset = AmdLegacyBusCalibration::IsValidAperfSample(packet, 1000000, 1000000, 1000000);

        // Assert: only the active interval with forward counter progress and stable frequency is usable.
        return expect(stable && !descheduled && !overrun && !changedClock && !counterReset,
                      "The AMD legacy APERF calibration did not enforce valid sample boundaries.");
    }

    /// <summary>
    /// Verifies selector polarity, CPU/package validation, and failed-write short circuiting.
    /// </summary>
    /// <returns>Whether selector encoding, response data and rejection checks passed.</returns>
    bool test_thermtrip()
    {
        // Arrange: prepare the second CPU package's thermtrip request.
        CpuAmdLegacyThermtripPacket packet { sizeof(packet), 1, 1, 0, 0 };
        std::uint32_t bytes = 0;
        int error = 0;

        // Check selector polarity on the two models surrounding its encoding change.
        for (const auto model : { 39u, 40u })
        {
            s_cpu.Model = model;

            // Read each core selector for this processor model.
            for (std::uint32_t core = 0; core < 2; ++core)
            {
                packet.CoreIndex = core;

                const auto expected = (core == 0) == (model >= 40) ? 4u : 0u;

                // Act and assert: verify the thermtrip response for this core.
                if (!expect(handle_amd_legacy_thermtrip(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error)
                        && bytes == sizeof(packet) && packet.Value == 0x12345678 && s_pciDevice == 0x19
                        && s_selector == expected, "Thermtrip selector, package, or returned value is incorrect."))
                {
                    return false;
                }
            }
        }

        // Arrange: request a package outside the supported pair.
        const auto reads = s_thermtripReads;
        packet.CpuIndex = 2;

        // Act and assert: package rejection must leave the register-read count unchanged.
        if (!expect(!handle_amd_legacy_thermtrip(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error)
                && error == EINVAL && s_thermtripReads == reads, "An invalid package was accessed."))
        {
            return false;
        }

        // Arrange: use a supported package index with an Intel identity.
        packet.CpuIndex = 0;
        s_cpu.Vendor = CpuVendor::Intel;

        // Act and assert: the AMD handler rejects a non-AMD processor before reading thermtrip.
        if (!expect(!handle_amd_legacy_thermtrip(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error)
                && error == ENOTSUP && s_thermtripReads == reads, "A non-AMD CPU was accessed."))
        {
            return false;
        }

        // Arrange: use an AMD processor with an unsupported northbridge identity.
        s_cpu.Vendor = CpuVendor::Amd;
        s_identity = 0xFFFFFFFF;

        // Act and assert: an unsupported northbridge causes no thermtrip read.
        if (!expect(!handle_amd_legacy_thermtrip(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error)
                && error == ENOTSUP && s_thermtripReads == reads, "An unsupported northbridge was accessed."))
        {
            return false;
        }

        // Arrange: select a supported northbridge with a failing selector write.
        s_identity = 0x11031022;
        s_failPciWrite = true;

        // Act
        const auto result = handle_amd_legacy_thermtrip(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error);
        s_failPciWrite = false;

        // Assert
        return expect(!result && error == EIO && s_thermtripReads == reads, "A failed selector write still read thermtrip data.");
    }

    /// <summary>
    /// Verifies supported southbridges, revision-specific indices, packed bytes, and failure boundaries.
    /// </summary>
    /// <returns>Whether residency reads, port selection and failure rejection checks passed.</returns>
    bool test_cstate()
    {
        // Arrange: prepare a supported CPU family's residency request.
        CpuAmdLegacyCstateResidencyPacket packet { sizeof(packet), 1, 0 };

        std::uint32_t bytes = 0;
        int error = 0;

        s_cpu.Family = 0x16;

        // Exercise each supported southbridge identity against both revision cases.
        for (const auto identity : { 0x780B1022u, 0x790B1022u, 0x43851002u })
        {
            s_identity = identity;

            // Check the residency register pair on either side of the revision-specific index change.
            for (const auto revision : { 0x3Fu, 0x40u })
            {
                s_revision = static_cast<std::uint8_t>(revision);

                s_indices.clear();
                s_portReads = 0;

                const auto index = identity == 0x43851002 && revision < 0x40 ? 0xB3u : 0x9Cu;

                // Act and assert: verify the selected PM indices together with the packed residency bytes.
                if (!expect(handle_amd_legacy_cstate(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error)
                        && bytes == sizeof(packet) && packet.Value == 0x3412 && s_pciDevice == 0x14
                        && s_indices.size() == 2 && s_indices[0] == index && s_indices[1] == index + 1,
                        "Legacy C-state indices or packed values are incorrect."))
                {
                    return false;
                }
            }
        }

        // Arrange: select a Zen CPU for the legacy residency request.
        s_indices.clear();
        s_cpu.Family = 0x17;

        // Act and assert: the rejected CPU causes no PM index write.
        if (!expect(!handle_amd_legacy_cstate(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error)
                && error == ENOTSUP && s_indices.empty(), "A Zen CPU reached legacy PM ports."))
        {
            return false;
        }

        // Arrange: select a legacy CPU with an unsupported southbridge identity.
        s_cpu.Family = 0x10;
        s_identity = 0xFFFFFFFF;

        // Act and assert: the unsupported southbridge causes no PM index write.
        if (!expect(!handle_amd_legacy_cstate(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error)
                && error == ENOTSUP && s_indices.empty(), "An unsupported southbridge reached PM ports."))
        {
            return false;
        }

        // Arrange: select a supported southbridge with a failing PM data port.
        s_identity = 0x790B1022;
        s_failPortRead = true;

        // Act
        const auto result = handle_amd_legacy_cstate(&packet, sizeof(packet), &packet, sizeof(packet), bytes, error);
        s_failPortRead = false;

        // Assert
        return expect(!result && error == EIO && s_indices.size() == 1, "A failed C2 read still issued a C3 transaction.");
    }
}

/// <summary>
/// Runs the legacy transport and calibration sample tests with deterministic input.
/// </summary>
/// <returns>Zero when the legacy hardware transaction and sample checks pass.</returns>
int main()
{
    return test_thermtrip() && test_cstate() && test_calibration_sample() && test_aperf_calibration_sample() ? 0 : 1;
}
