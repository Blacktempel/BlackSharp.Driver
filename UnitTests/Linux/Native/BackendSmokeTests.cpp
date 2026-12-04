// SPDX-License-Identifier: MPL-2.0

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>

#include "blacksharp_hw_uapi.h"
#include "Shared/CPU/CpuIoctlPackets.h"
#include "Shared/Driver/DriverVersion.h"
#include "BlackSharp.Native.Linux/src/BlackSharpNativeHardware.h"

namespace
{
    /// <summary>
    /// Device type encoded in HAWK-compatible control requests.
    /// </summary>
    constexpr std::uint32_t HawkDeviceType    = 0x8000;

    /// <summary>
    /// First core-operation function number.
    /// </summary>
    constexpr std::uint32_t HawkCoreBase      = 0x800;

    /// <summary>
    /// First CPU-operation function number.
    /// </summary>
    constexpr std::uint32_t HawkCpuBase       = 0x840;

    /// <summary>
    /// First embedded-controller function number.
    /// </summary>
    constexpr std::uint32_t HawkEcBase        = 0x860;

    /// <summary>
    /// First mainboard-operation function number.
    /// </summary>
    constexpr std::uint32_t HawkMainboardBase = 0x880;

    /// <summary>
    /// First GPU-operation function number.
    /// </summary>
    constexpr std::uint32_t HawkGpuBase       = 0x8C0;

    /// <summary>
    /// Transfer-method bits for buffered control requests.
    /// </summary>
    constexpr std::uint32_t MethodBuffered    = 0;

    /// <summary>
    /// Access flag for read operations.
    /// </summary>
    constexpr std::uint32_t FileReadAccess    = 0x0001;

    /// <summary>
    /// Access flag for write operations.
    /// </summary>
    constexpr std::uint32_t FileWriteAccess   = 0x0002;

    /// <summary>
    /// Encodes device type, access rights, function number and transfer method in a control code.
    /// </summary>
    /// <param name="deviceType">The device-type field.</param>
    /// <param name="function">The operation's function number.</param>
    /// <param name="method">The transfer-method bits.</param>
    /// <param name="access">The required access flags.</param>
    /// <returns>The encoded control code.</returns>
    constexpr std::uint32_t ctl_code(
        std::uint32_t deviceType,
        std::uint32_t function,
        std::uint32_t method,
        std::uint32_t access)
    {
        return (deviceType << 16)
             | (access << 14)
             | (function << 2)
             | method;
    }

    /// <summary>
    /// Requests the native backend's version.
    /// </summary>
    constexpr std::uint32_t IoctlGetVersion = ctl_code(HawkDeviceType, HawkCoreBase + 0x01, MethodBuffered, FileReadAccess);

    /// <summary>
    /// Uses the same generic hardware-access function number as the managed and Windows APIs.
    /// </summary>
    constexpr std::uint32_t IoctlHardwareAccess = ctl_code(HawkDeviceType, HawkCoreBase + 0x03, MethodBuffered, FileReadAccess | FileWriteAccess);

    /// <summary>
    /// Associates a control code with its diagnostic test label.
    /// </summary>
    struct ControlCodeCase
    {
        /// <summary>
        /// Control code submitted to the native dispatcher.
        /// </summary>
        std::uint32_t Code;

        /// <summary>
        /// Label printed when this control's packet-validation check fails.
        /// </summary>
        const char*   Name;
    };

    /// <summary>
    /// CPU operations checked for rejection of invalid packets.
    /// </summary>
    constexpr std::array<ControlCodeCase, 24> CpuPlatformControls
    {{
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x03, MethodBuffered, FileReadAccess                  ), "AMD PMT configuration"      },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x04, MethodBuffered, FileReadAccess | FileWriteAccess), "AMD PMT read"               },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x07, MethodBuffered, FileReadAccess | FileWriteAccess), "AMD SMU command"            },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x08, MethodBuffered, FileReadAccess                  ), "CPUID"                      },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x09, MethodBuffered, FileReadAccess                  ), "Intel BIOS mailbox read"    },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x0A, MethodBuffered, FileWriteAccess                 ), "Intel BIOS mailbox write"   },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x0B, MethodBuffered, FileReadAccess                  ), "Intel DMR mailbox read"     },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x0C, MethodBuffered, FileWriteAccess                 ), "Intel DMR mailbox write"    },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x0D, MethodBuffered, FileReadAccess                  ), "Intel MCHBAR mailbox read"  },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x0E, MethodBuffered, FileWriteAccess                 ), "Intel MCHBAR mailbox write" },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x10, MethodBuffered, FileReadAccess | FileWriteAccess), "Intel OC mailbox read"      },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x11, MethodBuffered, FileReadAccess | FileWriteAccess), "Intel OC mailbox write"     },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x12, MethodBuffered, FileReadAccess                  ), "Intel PCI mailbox read"     },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x13, MethodBuffered, FileWriteAccess                 ), "Intel PCI mailbox write"    },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x14, MethodBuffered, FileReadAccess                  ), "Intel sideband read"        },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x16, MethodBuffered, FileReadAccess                  ), "PCCT read"                  },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x17, MethodBuffered, FileReadAccess | FileWriteAccess), "AMD legacy thermtrip"       },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x19, MethodBuffered, FileWriteAccess                 ), "TPMI PLR clear"             },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x1A, MethodBuffered, FileReadAccess                  ), "TPMI PLR read"              },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x1C, MethodBuffered, FileReadAccess | FileWriteAccess), "AMD legacy C-state read"    },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x1E, MethodBuffered, FileReadAccess                  ), "MSR batch read"             },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x05, MethodBuffered, FileReadAccess                  ), "AMD SMN read"               },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x06, MethodBuffered, FileWriteAccess                 ), "AMD SMN write"              },
        { ctl_code(HawkDeviceType, HawkCpuBase + 0x0F, MethodBuffered, FileReadAccess                  ), "Intel MCHBAR read"          },
    }};

    /// <summary>
    /// GPU operations checked for rejection of invalid packets.
    /// </summary>
    constexpr std::array<ControlCodeCase, 4> GpuPlatformControls
    {{
        { ctl_code(HawkDeviceType, HawkGpuBase + 0x00, MethodBuffered, FileReadAccess), "NVIDIA thermal registers"   },
        { ctl_code(HawkDeviceType, HawkGpuBase + 0x01, MethodBuffered, FileReadAccess), "NVIDIA I2C read"            },
        { ctl_code(HawkDeviceType, HawkGpuBase + 0x02, MethodBuffered, FileReadAccess), "NVIDIA memory temperatures" },
        { ctl_code(HawkDeviceType, HawkGpuBase + 0x03, MethodBuffered, FileReadAccess), "AMD memory temperatures"    },
    }};

    /// <summary>
    /// Mainboard and embedded-controller operations checked for packet validation.
    /// </summary>
    constexpr std::array<ControlCodeCase, 8> KernelPacketControls
    {{
        { ctl_code(HawkDeviceType, HawkMainboardBase + 0x00, MethodBuffered, FileReadAccess                  ), "mainboard detection"    },
        { ctl_code(HawkDeviceType, HawkMainboardBase + 0x02, MethodBuffered, FileReadAccess | FileWriteAccess), "mainboard register"     },
        { ctl_code(HawkDeviceType, HawkMainboardBase + 0x03, MethodBuffered, FileReadAccess                  ), "configuration read"     },
        { ctl_code(HawkDeviceType, HawkMainboardBase + 0x04, MethodBuffered, FileWriteAccess                 ), "configuration control"  },
        { ctl_code(HawkDeviceType, HawkMainboardBase + 0x05, MethodBuffered, FileReadAccess                  ), "transport registration" },

        { ctl_code(HawkDeviceType, HawkEcBase        + 0x00, MethodBuffered, FileReadAccess                  ), "EC MMIO read"           },
        { ctl_code(HawkDeviceType, HawkEcBase        + 0x01, MethodBuffered, FileReadAccess | FileWriteAccess), "EC command"             },
        { ctl_code(HawkDeviceType, HawkEcBase        + 0x05, MethodBuffered, FileReadAccess | FileWriteAccess), "Legion EC control"      },
    }};

    static_assert(sizeof(DriverVersion) == 12);
    static_assert(sizeof(CpuCpuidPacket) == 36);

    static_assert(sizeof(blacksharp_mainboard_chip_info) == 44);
    static_assert(offsetof(blacksharp_mainboard_chip_info, vendor) == 8);
    static_assert(offsetof(blacksharp_mainboard_chip_info, runtime_index_port) == 28);
    static_assert(sizeof(blacksharp_mainboard_register_access) == 24);
    static_assert(offsetof(blacksharp_mainboard_register_access, operation) == 13);
    static_assert(offsetof(blacksharp_mainboard_register_access, value) == 20);

    static_assert(sizeof(blacksharp_ec_mmio_read) == 48);
    static_assert(offsetof(blacksharp_ec_mmio_read, register_offset) == 20);
    static_assert(offsetof(blacksharp_ec_mmio_read, value) == 24);
    static_assert(sizeof(blacksharp_ec_command) == 20);
    static_assert(offsetof(blacksharp_ec_command, operation) == 12);

    /// <summary>
    /// Verifies context allocation, argument validation and independent context lifetimes.
    /// </summary>
    /// <returns>Whether all context ABI assertions passed.</returns>
    bool TestBackendContextAbi()
    {
        // Arrange: initialize output markers for rejected context requests.
        void* context = nullptr;
        int error = EIO;

        // Act: invoke allocation with each missing output argument.
        const auto missingContext = blacksharp_backend_create(nullptr, &error);
        const auto missingContextError = error;
        const auto missingError = blacksharp_backend_create(&context, nullptr);

        blacksharp_backend_destroy(nullptr);

        // Assert: invalid requests return failure, null destruction is a no-op.
        if (missingContext != 0 || missingContextError != EINVAL || missingError != 0 || context != nullptr)
        {
            std::fprintf(stderr, "Context allocation accepted missing output arguments.\n");

            return false;
        }

        // Act: allocate two contexts with overlapping lifetimes.
        const auto firstCreated = blacksharp_backend_create(&context, &error);
        std::unique_ptr<void, decltype(&blacksharp_backend_destroy)> first(context, blacksharp_backend_destroy);

        const auto firstError = error;
        context = nullptr;

        const auto secondCreated = blacksharp_backend_create(&context, &error);
        std::unique_ptr<void, decltype(&blacksharp_backend_destroy)> second(context, blacksharp_backend_destroy);

        // Assert: separate allocations return distinct live contexts.
        if (firstCreated == 0 || firstError != 0 || secondCreated == 0 || error != 0
         || first == nullptr || second == nullptr || first.get() == second.get())
        {
            std::fprintf(stderr, "Native backend contexts were not independently allocated.\n");

            return false;
        }

        DriverVersion version {};
        std::uint32_t bytes = 123;

        // Act: dispatch with a missing context, then with missing result pointers.
        const auto nullContext = blacksharp_backend_control(nullptr, IoctlGetVersion, nullptr, 0,
            &version, sizeof(version), &bytes, &error);

        const auto nullContextError = error;
        const auto nullContextBytes = bytes;

        const auto nullBytes = blacksharp_backend_control(first.get(), IoctlGetVersion, nullptr, 0,
            &version, sizeof(version), nullptr, &error);

        const auto nullError = blacksharp_backend_control(first.get(), IoctlGetVersion, nullptr, 0,
            &version, sizeof(version), &bytes, nullptr);

        // Assert: missing arguments fail before dispatch.
        if (nullContext != 0 || nullContextError != EINVAL || nullContextBytes != 0
         || nullBytes != 0 || nullError != 0)
        {
            std::fprintf(stderr, "Native control accepted missing context/result arguments.\n");

            return false;
        }

        // Act: request the version with an undersized buffer.
        bytes = 123;

        const auto undersized = blacksharp_backend_control(first.get(), IoctlGetVersion, nullptr, 0,
            &version, sizeof(version) - 1, &bytes, &error);

        // Assert: a rejected buffer returns zero bytes plus ENOBUFS.
        if (undersized != 0 || bytes != 0 || error != ENOBUFS)
        {
            std::fprintf(stderr, "Version dispatch accepted an undersized output buffer.\n");

            return false;
        }

        // Act: destroy one context, use the surviving context for a version query.
        first.reset();

        const auto surviving = blacksharp_backend_control(second.get(), IoctlGetVersion, nullptr, 0,
            &version, sizeof(version), &bytes, &error);

        // Assert: destroying one allocation leaves the other allocation usable.
        if (surviving == 0 || bytes != sizeof(version) || error != 0)
        {
            std::fprintf(stderr, "Destroying one context invalidated another context.\n");

            return false;
        }

        return true;
    }
}

/// <summary>
/// Checks context lifecycle, the library version and rejection of invalid requests.
/// </summary>
/// <returns>Zero when every check succeeds, or one on failure.</returns>
int main()
{
    if (!TestBackendContextAbi())
    {
        return 1;
    }

    DriverVersion version { 0 };
    std::uint32_t bytesReturned = 0;
    int error = 0;

    void* createdContext = nullptr;

    if (blacksharp_backend_create(&createdContext, &error) == 0)
    {
        std::fprintf(stderr, "Native context allocation failed: error=%d\n", error);

        return 1;
    }

    std::unique_ptr<void, decltype(&blacksharp_backend_destroy)> context(createdContext, blacksharp_backend_destroy);

    if (blacksharp_backend_control(context.get(), IoctlGetVersion, nullptr, 0, &version, sizeof(version), &bytesReturned, &error) == 0
     || bytesReturned != sizeof(version)
     || version.Major != 1)
    {
        std::fprintf(stderr, "Version control failed: error=%d bytes=%u\n", error, bytesReturned);

        return 1;
    }

    // These requests must reach the correct handler even when their payload is intentionally invalid.
    bytesReturned = 123;
    error = 0;

    if (blacksharp_backend_control(context.get(), IoctlHardwareAccess, nullptr, 0, nullptr, 0, &bytesReturned, &error) != 0
     || bytesReturned != 0 || error != EINVAL)
    {
        std::fprintf(stderr, "Hardware-access dispatch failed: error=%d bytes=%u\n", error, bytesReturned);

        return 1;
    }

    bytesReturned = 123;
    error = 0;

    if (blacksharp_backend_control(context.get(), 0xFFFFFFFFu, nullptr, 0, nullptr, 0, &bytesReturned, &error) != 0
     || bytesReturned != 0 || error != ENOTSUP)
    {
        std::fprintf(stderr, "Unknown control did not report unsupported: error=%d bytes=%u\n", error, bytesReturned);

        return 1;
    }

    // Check that each CPU handler rejects an empty request at packet validation.
    for (const auto& control : CpuPlatformControls)
    {
        bytesReturned = 123;
        error         = 0;

        if (blacksharp_backend_control(context.get(), control.Code, nullptr, 0, nullptr, 0, &bytesReturned, &error) != 0
         || bytesReturned != 0
         || error != EINVAL)
        {
            std::fprintf(stderr, "%s invalid-packet check failed: error=%d bytes=%u\n", control.Name, error, bytesReturned);

            return 1;
        }
    }

    // Verify that every GPU platform control rejects an intentionally undersized packet.
    for (const auto& control : GpuPlatformControls)
    {
        bytesReturned = 123;
        error         = 0;

        if (blacksharp_backend_control(context.get(), control.Code, nullptr, 0, nullptr, 0, &bytesReturned, &error) != 0
         || bytesReturned != 0
         || error != EINVAL)
        {
            std::fprintf(stderr, "%s invalid-packet check failed: error=%d bytes=%u\n", control.Name, error, bytesReturned);

            return 1;
        }
    }

    // Verify that every kernel-forwarded control validates its packet contract before dispatch.
    for (const auto& control : KernelPacketControls)
    {
        bytesReturned = 123;
        error         = 0;

        if (blacksharp_backend_control(context.get(), control.Code, nullptr, 0, nullptr, 0, &bytesReturned, &error) != 0
         || bytesReturned != 0
         || error != EINVAL)
        {
            std::fprintf(stderr, "%s invalid-packet check failed: error=%d bytes=%u\n", control.Name, error, bytesReturned);

            return 1;
        }
    }

    return 0;
}
