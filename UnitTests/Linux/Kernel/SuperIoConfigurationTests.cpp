// SPDX-License-Identifier: MPL-2.0

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "blacksharp_hw_uapi.h"

// For these tests, substitute kernel primitives around the original Super I/O configuration code.
/// <summary>
/// Supplies the kernel's eight-bit unsigned integer alias.
/// </summary>
using u8 = std::uint8_t;

/// <summary>
/// Supplies the kernel's sixteen-bit unsigned integer alias.
/// </summary>
using u16 = std::uint16_t;

/// <summary>
/// Supplies the kernel's thirty-two-bit unsigned integer alias.
/// </summary>
using u32 = std::uint32_t;

// Supply the bit-mask and array-size helpers referenced by the kernel implementation.
#define BIT(index) (1U << (index))
#define ARRAY_SIZE(value) (sizeof(value) / sizeof((value)[0]))
// Represent the kernel mutex with the checked integer state used by the test callbacks.
#define DEFINE_MUTEX(name) int name = 0
// Omit module-parameter declarations from the user-space test harness.
#define module_param_named(...)
#define MODULE_PARM_DESC(...)

#include "BlackSharp.Kernel.Linux/src/blacksharp_superio_definitions.inc"

/// <summary>
/// Represents the claimed I/O resource in the isolated kernel-policy harness.
/// </summary>
struct resource
{
};

/// <summary>
/// Contains fake configuration registers, including the firmware-selected LDN.
/// </summary>
static u8 s_registers[256];

/// <summary>
/// Reports the fake controller's live device identifier.
/// </summary>
static u16 s_liveChipID = 0xD352;

/// <summary>
/// Reports the fake controller's live runtime base.
/// </summary>
static u16 s_liveBase = 0x290;

/// <summary>
/// Controls whether a test can claim the configuration resource.
/// </summary>
static bool s_resourceAvailable = true;

/// <summary>
/// Tracks balanced claim/release operations.
/// </summary>
static bool s_resourceClaimed;

/// <summary>
/// Tracks balanced configuration entry/exit operations.
/// </summary>
static int s_configurationDepth;

/// <summary>
/// Counts simulated configuration mode entry and exit calls.
/// </summary>
static int s_modeChanges;

/// <summary>
/// Counts configuration writes so denied requests can assert that hardware was untouched.
/// </summary>
static int s_writeCount;

/// <summary>
/// Controls whether live identity revalidation succeeds.
/// </summary>
static bool s_identityMatches = true;

/// <summary>
/// Records whether the simulated configuration probe saw read-only mode.
/// </summary>
static bool s_probeWasReadOnly;

/// <summary>
/// Stores the fake resource returned by the claim operation.
/// </summary>
static resource s_resource;

/// <summary>
/// Fails immediately if the production path violates the kernel mutex contract.
/// </summary>
/// <param name="mutex">The fake mutex state, which must be unlocked on entry.</param>
static void mutex_lock(int* mutex)
{
    if (*mutex != 0)
    {
        std::abort();
    }

    *mutex = 1;
}

/// <summary>
/// Checks that the production path releases an acquired kernel mutex.
/// </summary>
/// <param name="mutex">The fake mutex state, which must be locked on entry.</param>
static void mutex_unlock(int* mutex)
{
    if (*mutex != 1)
    {
        std::abort();
    }

    *mutex = 0;
}

/// <summary>
/// Claims a fake resource only when no preceding transaction retained it.
/// </summary>
/// <returns>The fake resource when claiming is enabled, or null when it is disabled.</returns>
static resource* request_muxed_region(u16, unsigned int, const char*)
{
    if (s_resourceClaimed)
    {
        std::abort();
    }

    s_resourceClaimed = s_resourceAvailable;

    return s_resourceAvailable ? &s_resource : nullptr;
}

/// <summary>
/// Checks that each acquired configuration resource is released exactly once.
/// </summary>
static void release_region(u16, unsigned int)
{
    if (!s_resourceClaimed)
    {
        std::abort();
    }

    s_resourceClaimed = false;
}

/// <summary>
/// Models configuration-key entry through a port write.
/// </summary>
static void outb(u8, u16)
{
    ++s_configurationDepth;
    ++s_modeChanges;
}

/// <summary>
/// Models standard configuration-mode entry.
/// </summary>
static void EnterStandardConfiguration(u16, u8)
{
    ++s_configurationDepth;
    ++s_modeChanges;
}

/// <summary>
/// Models standard configuration-mode exit.
/// </summary>
static void ExitStandardConfiguration(u16)
{
    --s_configurationDepth;
    ++s_modeChanges;
}

/// <summary>
/// Models ITE configuration-mode entry.
/// </summary>
static void EnterIteConfiguration(u16, u16, bool)
{
    ++s_configurationDepth;
    ++s_modeChanges;
}

/// <summary>
/// Models ITE configuration-mode exit.
/// </summary>
static void ExitIteConfiguration(u16)
{
    --s_configurationDepth;
    ++s_modeChanges;
}

/// <summary>
/// Reads the selected fake configuration byte.
/// </summary>
/// <param name="index">The register index in the simulated configuration bank.</param>
/// <returns>The stored register byte.</returns>
static u8 ReadConfiguration(u16, u8 index)
{
    return s_registers[index];
}

/// <summary>
/// Writes the selected fake configuration byte and records the mutation.
/// </summary>
/// <param name="index">The register index in the simulated configuration bank.</param>
/// <param name="value">The register byte to store.</param>
static void WriteConfiguration(u16, u8 index, u8 value)
{
    s_registers[index] = value;
    ++s_writeCount;
}

/// <summary>
/// Returns the fake live chip identity.
/// </summary>
/// <returns>The configured chip identifier.</returns>
static u16 ReadConfigurationWord(u16, u8)
{
    return s_liveChipID;
}

/// <summary>
/// Models a Nuvoton identity resolved by the production detector.
/// </summary>
/// <returns>The Nuvoton/Winbond vendor identifier.</returns>
static u16 GetNuvotonVendor(u16, u8)
{
    return BLACKSHARP_VENDOR_NUVOTON_WINBOND;
}

/// <summary>
/// Checks the production kernel's exact Nuvoton lock allowlist.
/// </summary>
/// <param name="values">The allowlist entries.</param>
/// <param name="count">The number of allowlist entries.</param>
/// <param name="value">The identifier to find.</param>
/// <returns>Whether the identifier appears in the allowlist.</returns>
static bool ContainsUInt16(const u16* values, size_t count, u16 value)
{
    // Compare each allowlist entry with the requested controller identifier.
    for (size_t index = 0; index < count; ++index)
    {
        if (values[index] == value)
        {
            return true;
        }
    }

    return false;
}

/// <summary>
/// Captures whether the configuration probe ran in read-only mode.
/// </summary>
static void ProbeConfigurationPort(u16)
{
    s_probeWasReadOnly = s_readOnlyProbe;
}

/// <summary>
/// Records a simulated configuration entry when the fake identity matches.
/// </summary>
/// <param name="entered">Receives whether the simulated mode was opened.</param>
/// <returns>Whether the configured identity matches.</returns>
static bool EnterChipConfiguration(const blacksharp_mainboard_chip_info*, bool* entered)
{
    *entered = s_identityMatches;

    if (*entered)
    {
        ++s_configurationDepth;
        ++s_modeChanges;
    }

    return s_identityMatches;
}

/// <summary>
/// Records a simulated configuration exit for an opened mode.
/// </summary>
/// <param name="entered">Whether the simulated mode was opened.</param>
static void ExitChipConfiguration(const blacksharp_mainboard_chip_info*, bool entered)
{
    if (entered)
    {
        --s_configurationDepth;
        ++s_modeChanges;
    }
}

/// <summary>
/// Reports an open secondary ITE in the 0x8733 fixture.
/// </summary>
/// <param name="port">The requested configuration index port.</param>
/// <returns>The simulated secondary chip ID, or zero for another port, mode or ID.</returns>
static u16 ReadOpenSecondaryIteID(u16 port)
{
    return port == 0x4E && s_configurationDepth == 1 && s_liveChipID == 0x8733 ? s_liveChipID : 0;
}

/// <summary>
/// Returns the live LDN runtime base used to detect stale transport metadata.
/// </summary>
/// <returns>The configured runtime base address.</returns>
static u16 ReadLogicalDeviceBase(u16, u8, u8, u8*)
{
    return s_liveBase;
}

/// <summary>
/// Models the detector's invalid runtime base check.
/// </summary>
/// <param name="base">The decoded base of the simulated logical device.</param>
/// <returns>Whether the address is a sentinel or below the runtime port range.</returns>
static bool IsBaseInvalid(u16 base)
{
    return base < 0x100 || base == 0xFFFF;
}

#include "BlackSharp.Kernel.Linux/src/blacksharp_superio_configuration.inc"

namespace
{
    /// <summary>
    /// Reports failed release-build policy assertions.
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
    /// Verifies configuration read framing, optional LDN restoration, and failure cleanup.
    /// </summary>
    /// <returns>True if valid reads restore the prior selection and unsafe requests are rejected.</returns>
    bool test_configuration_reads()
    {
        // Arrange: request register 0x60 on logical device 11 with device 3 initially selected.
        blacksharp_sio_configuration_read packet {};
        packet.size = sizeof(packet);
        packet.version = 1;
        packet.config_index_port = 0x2E;
        packet.flags = 1;
        packet.logical_device_number = 11;
        packet.register_index = 0x60;

        s_registers[SIO_LDN_SELECT] = 3;
        s_registers[0x60] = 0x29;

        // Check the configuration read in each supported entry mode.
        for (u16 mode = 0; mode <= 2; ++mode)
        {
            packet.mode = mode;

            // Act and assert: verify the register byte plus restored configuration state.
            if (!expect(ReadSuperIoConfiguration(&packet) == 0 && packet.value == 0x29
                    && s_registers[SIO_LDN_SELECT] == 3 && s_configurationDepth == 0
                    && !s_resourceClaimed && s_superIoMutex == 0, "Configuration read retained LDN, mode, or lock state."))
            {
                return false;
            }
        }

        // Arrange: replace the configuration port with an unsupported address.
        const auto writes = s_writeCount;
        packet.config_index_port = 0x80;

        // Act and assert: port validation must reject the request before any configuration write.
        if (!expect(ReadSuperIoConfiguration(&packet) == -EINVAL && s_writeCount == writes,
                "An arbitrary configuration port was accepted."))
        {
            return false;
        }

        // Arrange: retry the allowed port with its resource marked busy.
        packet.config_index_port = 0x2E;
        s_resourceAvailable = false;

        // Act
        const auto result = ReadSuperIoConfiguration(&packet);
        s_resourceAvailable = true;

        // Assert
        return expect(result == -EBUSY && s_superIoMutex == 0 && s_writeCount == writes,
            "A busy port caused hardware access or retained the mutex.");
    }

    /// <summary>
    /// Verifies that incompatible reads are rejected. An ITE read preserves the active mode.
    /// </summary>
    /// <returns>Whether the read results, mode, LDN selection and resource checks pass.</returns>
    bool test_open_secondary_ite()
    {
        // Arrange: model a secondary ITE with configuration mode already active.
        blacksharp_sio_configuration_read packet {};
        packet.size = sizeof(packet);
        packet.version = 1;
        packet.config_index_port = 0x4E;
        packet.flags = 1;
        packet.logical_device_number = 4;
        packet.register_index = 0x60;

        s_liveChipID = 0x8733;
        s_configurationDepth = 1;
        s_registers[SIO_LDN_SELECT] = 3;
        s_registers[0x60] = 0x29;

        const int modeChanges = s_modeChanges;
        const int writes = s_writeCount;

        // Act: try incompatible protocols before reading the configured ITE.
        const int standardResult = ReadSuperIoConfiguration(&packet);
        packet.mode = 2;

        const int smscResult = ReadSuperIoConfiguration(&packet);
        const int writesAfterRejectedReads = s_writeCount;
        packet.mode = 1;

        const int iteResult = ReadSuperIoConfiguration(&packet);

        // Assert: rejected reads do not write registers. The ITE read restores the LDN and leaves the mode open.
        const bool passed = expect(standardResult == -ENODEV && smscResult == -ENODEV
            && writesAfterRejectedReads == writes && iteResult == 0 && packet.value == 0x29
            && s_configurationDepth == 1 && s_modeChanges == modeChanges
            && s_registers[SIO_LDN_SELECT] == 3 && !s_resourceClaimed && s_superIoMutex == 0,
            "Explicit configuration requests disturbed an already-open secondary ITE.");

        s_configurationDepth = 0;
        s_liveChipID = 0xD352;

        return passed;
    }

    /// <summary>
    /// Verifies exact-chip control, the write policy, and preservation of unrelated bits.
    /// </summary>
    /// <returns>True if the allowed update changes only its target bit and rejected requests leave registers intact.</returns>
    bool test_configuration_control()
    {
        // Arrange: prepare the exact live chip identity with a writable Nuvoton control register.
        blacksharp_sio_configuration_control packet {};
        packet.size = sizeof(packet);
        packet.version = 1;
        packet.config_index_port = 0x4E;
        packet.operation = 1;
        packet.expected_chip_id = s_liveChipID;

        s_registers[SIO_LDN_SELECT] = 5;
        s_registers[0x28] = 0xD7;

        // Act and assert: check the single-bit update and release of the configuration resources.
        if (!expect(ControlSuperIoConfiguration(&packet) == 0 && s_registers[0x28] == 0xC7
                && s_registers[SIO_LDN_SELECT] == 5 && s_configurationDepth == 0 && !s_resourceClaimed,
                "Nuvoton control changed unrelated bits or retained configuration state."))
        {
            return false;
        }

        // Arrange: make the request's expected chip identifier differ from the live value.
        const auto writes = s_writeCount;
        packet.expected_chip_id ^= 1;

        // Act and assert: identity mismatch must prevent another register write.
        if (!expect(ControlSuperIoConfiguration(&packet) == -EACCES && s_writeCount == writes,
                "A mismatched chip was modified."))
        {
            return false;
        }

        // Arrange: use the matching chip ID with module writes disabled.
        packet.expected_chip_id = s_liveChipID;
        s_allowWrites = false;

        // Act
        const auto result = ControlSuperIoConfiguration(&packet);
        s_allowWrites = true;

        // Assert
        return expect(result == -EACCES && s_writeCount == writes && s_superIoMutex == 0,
            "The module write policy was bypassed.");
    }

    /// <summary>
    /// Verifies canonical transport registration and rejection of stale or forged metadata.
    /// </summary>
    /// <returns>True if the canonical transport registers and forged or stale requests fail.</returns>
    bool test_registration()
    {
        // Arrange: publish one canonical detected controller with its live runtime ports.
        s_chipCount = 1;

        auto& chip = s_chips[0];
        chip = {};
        chip.size = sizeof(chip);
        chip.version = 1;
        chip.vendor = BLACKSHARP_VENDOR_NUVOTON_WINBOND;
        chip.access_kind = BLACKSHARP_ACCESS_SUPERIO_INDEXED;
        chip.raw_chip_id = 0xD3520000;
        chip.flags = BLACKSHARP_CHIP_HAS_CONFIG_PORT | BLACKSHARP_CHIP_HAS_RUNTIME_IO;
        chip.config_index_port = 0x2E;
        chip.config_data_port = 0x2F;
        chip.base_address = s_liveBase;
        chip.logical_device_number = 11;
        chip.runtime_address_register = 0x60;
        chip.runtime_index_port = s_liveBase + 5;
        chip.runtime_data_port = s_liveBase + 6;

        blacksharp_sio_transport_registration packet {};
        packet.size = sizeof(packet);
        packet.version = 1;
        packet.chip = chip;

        // Act and assert: check that registration returns the original index after a read-only probe.
        if (!expect(RegisterSuperIoTransport(&packet) == 0 && packet.chip_index == 0 && s_probeWasReadOnly
                && !s_readOnlyProbe && s_configurationDepth == 0 && s_superIoMutex == 0,
                "Canonical registration failed or enabled runtime decoding."))
        {
            return false;
        }

        // Arrange: replace the canonical data port with forged metadata.
        packet.chip.runtime_data_port = 0x80;

        // Act and assert: reject the forged runtime port.
        if (!expect(RegisterSuperIoTransport(&packet) == -EACCES, "Forged runtime metadata was accepted."))
        {
            return false;
        }

        // Arrange: make the canonical request stale by changing the live base address.
        packet.chip = chip;
        s_liveBase += 8;

        // Act and assert: the stale runtime base is rejected with no retained configuration resource.
        if (!expect(RegisterSuperIoTransport(&packet) == -ENODEV && !s_resourceClaimed && s_configurationDepth == 0,
                "A stale runtime base was accepted or retained resources."))
        {
            return false;
        }

        // Arrange: restore the base address but make the chip identity fail revalidation.
        s_liveBase -= 8;
        s_identityMatches = false;

        // Act and assert: verify that stale chip identity leaves no configuration resource claimed.
        return expect(RegisterSuperIoTransport(&packet) == -ENODEV && !s_resourceClaimed && s_superIoMutex == 0,
            "A stale identity was accepted or retained the mutex.");
    }
}

/// <summary>
/// Runs the kernel configuration-policy tests with a simulated port transport.
/// </summary>
/// <returns>Zero when all policy, restoration, and ABI checks passed.</returns>
int main()
{
    static_assert(sizeof(blacksharp_sio_configuration_read) == 20);
    static_assert(offsetof(blacksharp_sio_configuration_read, value) == 16);

    static_assert(sizeof(blacksharp_sio_configuration_control) == 20);

    static_assert(sizeof(blacksharp_sio_transport_registration) == 60);

    return test_configuration_reads() && test_open_secondary_ite() && test_configuration_control()
        && test_registration() ? 0 : 1;
}
