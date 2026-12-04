// SPDX-License-Identifier: MPL-2.0

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "blacksharp_hw_uapi.h"

/// <summary>
/// Supplies the kernel's eight-bit unsigned integer alias.
/// </summary>
using u8 = std::uint8_t;

/// <summary>
/// Supplies the kernel's sixteen-bit unsigned integer alias.
/// </summary>
using u16 = std::uint16_t;

/// <summary>
/// Supplies the kernel's sixty-four-bit unsigned integer alias.
/// </summary>
using u64 = std::uint64_t;

/// <summary>
/// The write bit used by the simulated device file.
/// </summary>
constexpr unsigned FMODE_WRITE = 2;

/// <summary>
/// Carries the access mode of each simulated device file.
/// </summary>
struct file
{
    /// <summary>
    /// Holds the file's access mode.
    /// </summary>
    unsigned f_mode;
};

/// <summary>
/// Tracks the lock held by the controller code.
/// </summary>
static bool s_superIoMutex;

/// <summary>
/// Models the module's current write policy.
/// </summary>
static bool s_allowWrites = true;

/// <summary>
/// Holds the simulated hardware register, including a non-Boolean original value.
/// </summary>
static u8 s_register = 0x42;

/// <summary>
/// Reports the failure of a write that already reached the controller.
/// </summary>
static bool s_failWriteVerification;

/// <summary>
/// Counts simulated reads of the controller.
/// </summary>
static unsigned s_reads;

/// <summary>
/// Counts simulated writes to the controller.
/// </summary>
static unsigned s_writes;

/// <summary>
/// Counts close-time restoration warnings.
/// </summary>
static unsigned s_warnings;

/// <summary>
/// Stops the test and reports the first unexpected result.
/// </summary>
/// <param name="condition">The test condition.</param>
/// <param name="message">The diagnostic printed when the condition is false.</param>
static void Check(bool condition, const char* message)
{
    if (!condition)
    {
        std::fprintf(stderr, "%s\n", message);
        std::abort();
    }
}

/// <summary>
/// Acquires the simulated Super I/O lock.
/// </summary>
/// <param name="held">The simulated lock state, which must be unlocked on entry.</param>
static void mutex_lock(bool* held)
{
    Check(!*held, "Nested Super I/O lock");
    *held = true;
}

/// <summary>
/// Releases the simulated Super I/O lock.
/// </summary>
/// <param name="held">The simulated lock state, which must be locked on entry.</param>
static void mutex_unlock(bool* held)
{
    Check(*held, "Release of an unowned Super I/O lock");
    *held = false;
}

/// <summary>
/// Provides the configured write policy to the session implementation.
/// </summary>
/// <returns>Whether the simulated module currently allows writes.</returns>
static bool AreHardwareWritesAllowed()
{
    return s_allowWrites;
}

/// <summary>
/// Records an unsuccessful restore on file close.
/// </summary>
static void pr_warn(const char*, int)
{
    ++s_warnings;
}

/// <summary>
/// Rejects an unexpected failure in the final teardown test.
/// </summary>
static void pr_err(const char*, int)
{
    Check(false, "Module teardown could not restore the controller");
}

/// <summary>
/// Models access to the same controller for every operation in a session.
/// </summary>
/// <param name="base">Receives the controller base on read. Supplies the saved base on write.</param>
/// <param name="chipID">Receives the chip ID on read. Supplies the saved ID on write.</param>
/// <param name="value">Receives the register byte on read. Supplies the byte on write.</param>
/// <param name="write">Whether to write the supplied byte.</param>
/// <returns>Zero on success or <c>-EIO</c> when simulated write verification fails.</returns>
static int AccessGigabyteIteControllerByte(u64* base, u16* chipID, u8* value, bool write)
{
    Check(s_superIoMutex, "Controller access outside Super I/O lock");

    if (write)
    {
        Check(*base == 0xFF402000 && *chipID == 0x8733, "Write to a controller different from the saved controller");

        ++s_writes;

        s_register = *value;

        return s_failWriteVerification ? -EIO : 0;
    }

    Check(*base == 0 && *chipID == 0, "Acquire reused a previous controller address");

    ++s_reads;

    *base = 0xFF402000;
    *chipID = 0x8733;
    *value = s_register;

    return 0;
}

#include "BlackSharp.Kernel.Linux/src/blacksharp_gigabyte_ite.inc"

/// <summary>
/// Creates and dispatches a complete versioned session request.
/// </summary>
/// <param name="owner">The simulated file issuing the request.</param>
/// <param name="packet">The packet initialized for the request. It receives the response on success.</param>
/// <param name="operation">The session operation to dispatch.</param>
/// <param name="enabled">The requested enable state for a write.</param>
/// <returns>Zero on success or the negative errno returned by the handler.</returns>
static int Control(file& owner, blacksharp_gigabyte_ite_packet& packet, u8 operation, u8 enabled = 0)
{
    packet = {};
    packet.size = sizeof(packet);
    packet.version = BLACKSHARP_HW_ABI_VERSION;
    packet.operation = operation;
    packet.enabled = enabled;

    return ControlGigabyteIte(&owner, &packet);
}

/// <summary>
/// Verifies exclusive ownership and the write policy.
/// Exercises exact restoration during release, file close and teardown.
/// </summary>
/// <returns>Zero if all checks pass.</returns>
int main()
{
    // Arrange
    file owner { FMODE_WRITE };
    file other { FMODE_WRITE };
    file readOnly { 0 };

    blacksharp_gigabyte_ite_packet packet{};

    // Act and assert
    // Denied requests leave the simulated controller untouched.
    Check(Control(readOnly, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == -EACCES, "Accepted a read-only file");
    s_allowWrites = false;

    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == -EACCES, "Accepted a new session with writes disabled");
    s_allowWrites = true;

    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 2) == -EINVAL, "Accepted a non-Boolean command");
    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 1) == -EACCES, "Accepted a write before acquisition");
    Check(s_reads == 0 && s_writes == 0, "Denied request accessed hardware");

    // An active session keeps its original snapshot and excludes other files.
    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == 0, "Acquire failed");
    Check(packet.session_active == 1 && packet.enabled == 1 && packet.original_enabled == 1, "Incorrect acquire response");
    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == 0 && s_reads == 1, "Acquire lost the existing snapshot");
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == -EBUSY, "Accepted a second owner");
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 0) == -EBUSY, "Accepted a non-owner write");
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_RELEASE) == -EBUSY, "Accepted a non-owner release");

    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 0) == 0 && s_register == 0, "Set failed");
    s_allowWrites = false;

    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 1) == -EACCES, "Accepted a write after policy changed");
    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_RELEASE) == 0 && s_register == 0x42, "Release lost the exact original byte");
    Check(packet.session_active == 0 && packet.enabled == 1 && packet.original_enabled == 1, "Incorrect release response");

    s_allowWrites = true;
    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == 0, "Acquire after release failed");
    ReleaseGigabyteIteFile(&owner);

    Check(s_writes == 2, "Closing an unmodified session wrote to hardware");
    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == 0, "Acquire after close failed");

    // Simulate a register write that reaches hardware but fails verification.
    s_failWriteVerification = true;

    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 0) == -EIO && s_register == 0, "Simulated write failure was lost");
    Check(Control(owner, packet, BLACKSHARP_GIGABYTE_ITE_RELEASE) == -EIO, "Release accepted a failed restore");
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == -EBUSY, "Failed release lost ownership");
    ReleaseGigabyteIteFile(&owner);

    Check(s_warnings == 1, "Failed close did not report its pending restore");
    s_failWriteVerification = false;

    // A later acquire restores the pending snapshot before reading a new baseline.
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == 0 && s_register == 0x42, "New owner did not recover the saved state");
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 0) == 0, "Set after recovery failed");
    ReleaseGigabyteIteFile(&other);

    Check(s_register == 0x42, "Closing the owning file did not restore the byte");
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_ACQUIRE) == 0, "Final acquire failed");
    Check(Control(other, packet, BLACKSHARP_GIGABYTE_ITE_SET_ENABLED, 0) == 0, "Final set failed");
    ShutdownGigabyteIte();

    Check(s_register == 0x42 && !s_superIoMutex, "Teardown did not restore the byte and unlock");

    return 0;
}
