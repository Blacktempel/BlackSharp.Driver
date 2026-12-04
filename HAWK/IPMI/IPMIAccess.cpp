// SPDX-License-Identifier: MPL-2.0

#include "IPMIAccess.h"
#include <IPMI/IPMIFirmware.h>
#include <IPMI/IPMIKcsProtocol.h>

#include <aux_klib.h>
#include <Core.h>
#include <Core/SmbiosTable.h>
#include <Device.h>
#include <HardwareAccessPorts.h>
#include <Driver/HardwareAccessSynchronization.h>

namespace
{
    /// <summary>
    /// Tags the loaded-module query allocation.
    /// </summary>
    constexpr ULONG PoolTag = 0x494D5049;

    /// <summary>
    /// Defines the four-MiB maximum for the loaded-module query buffer.
    /// </summary>
    constexpr ULONG MaximumModuleTableLength = 4 * 1024 * 1024;

    /// <summary>
    /// Defines the five-second KCS transaction timeout in nanoseconds.
    /// </summary>
    constexpr uint64 TransactionTimeoutNanoseconds = 5'000'000'000ull;

    /// <summary>
    /// Defines the 200-millisecond abort-handshake timeout in nanoseconds.
    /// </summary>
    constexpr uint64 RecoveryTimeoutNanoseconds = 200'000'000ull;

    /// <summary>
    /// Carries the validated KCS register location for each serialized exchange.
    /// </summary>
    struct KcsTarget
    {
        /// <summary>
        /// Identifies the KCS registers and their spacing.
        /// </summary>
        const IPMIFirmware::Interface& Descriptor;

        /// <summary>
        /// Holds the mapped register window for a memory-mapped interface.
        /// </summary>
        volatile uint8* Mapping;
    };

    /// <summary>
    /// Allocates the requested number of bytes from non-executable nonpaged pool.
    /// </summary>
    void* Allocate(ULONG length)
    {
#pragma warning(push)
#pragma warning(disable: 4996)
        return ExAllocatePoolWithTag(NonPagedPoolNx, length, PoolTag);
#pragma warning(pop)
    }

    /// <summary>
    /// Checks whether Microsoft's IPMI driver owns the KCS interface.
    /// </summary>
    NTSTATUS CheckOperatingSystemOwner()
    {
        static_assert(AUX_KLIB_MODULE_PATH_LEN <= MAXUSHORT, "The module path must fit in an ANSI_STRING.");

        ULONG length = 0;
        auto status = AuxKlibQueryModuleInformation(&length, sizeof(AUX_MODULE_EXTENDED_INFO), nullptr);

        if (!NT_SUCCESS(status) || length == 0 || length > MaximumModuleTableLength)
        {
            return STATUS_DEVICE_BUSY;
        }

        auto modules = static_cast<AUX_MODULE_EXTENDED_INFO*>(Allocate(length));

        if (modules == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        status = AuxKlibQueryModuleInformation(&length, sizeof(*modules), modules);

        if (NT_SUCCESS(status))
        {
            ANSI_STRING owner = RTL_CONSTANT_STRING("IPMIDRV.SYS");

            // Detect IPMIDRV as the operating-system KCS owner through the loaded-module list.
            for (ULONG index = 0; index < length / sizeof(*modules); ++index)
            {
                const auto& module = modules[index];

                if (module.FileNameOffset >= sizeof(module.FullPathName))
                {
                    status = STATUS_DEVICE_BUSY;
                    break;
                }

                const auto capacity = sizeof(module.FullPathName) - module.FileNameOffset;
                const auto* name = module.FullPathName + module.FileNameOffset;

                size_t count = 0;

                // Measure the file name within the returned module-path buffer.
                while (count < capacity && name[count] != 0)
                {
                    ++count;
                }

                const auto nameLength = static_cast<USHORT>(count);
                ANSI_STRING candidate = { nameLength, nameLength, reinterpret_cast<PCHAR>(const_cast<PUCHAR>(name)) };

                if (RtlEqualString(&candidate, &owner, TRUE))
                {
                    status = STATUS_SHARING_VIOLATION;
                    break;
                }
            }
        }

        ExFreePoolWithTag(modules, PoolTag);

        return status;
    }

    /// <summary>
    /// Validates a memory-mapped KCS register range against physical system RAM.
    /// </summary>
    bool IsDeviceMemory(uint64 address, uint32 length)
    {
        auto ranges = MmGetPhysicalMemoryRanges();

        if (ranges == nullptr || address > static_cast<uint64>(MAXLONGLONG) - length)
        {
            if (ranges != nullptr)
            {
                ExFreePool(ranges);
            }

            return false;
        }

        bool allowed = true;

        // Check every physical RAM extent against the firmware-described MMIO range.
        for (auto range = ranges; range->NumberOfBytes.QuadPart != 0; ++range)
        {
            const auto start = static_cast<uint64>(range->BaseAddress.QuadPart);
            const auto count = static_cast<uint64>(range->NumberOfBytes.QuadPart);

            if (address < start + count && start < address + length)
            {
                allowed = false;
                break;
            }
        }

        ExFreePool(ranges);

        return allowed;
    }

    /// <summary>
    /// Provides ordered register access and a single monotonic deadline for one transaction.
    /// </summary>
    class Registers
    {
    public:
        /// <summary>
        /// Initializes a firmware-described, already validated register window.
        /// </summary>
        Registers(const IPMIFirmware::Interface& descriptor, volatile uint8* mapping)
            : _Descriptor(descriptor), _Mapping(mapping)
        {
            _StartTimestamp     = getHighResolutionTimestamp();
            _TimeoutNanoseconds = TransactionTimeoutNanoseconds;
        }

        /// <summary>
        /// Retrieves the first failure reported by the shared I/O-port helpers.
        /// </summary>
        /// <returns>The register-access status, independently of KCS framing and BMC completion errors.</returns>
        NTSTATUS AccessStatus() const
        {
            return _AccessStatus;
        }

        /// <summary>
        /// Reads the command/status register.
        /// </summary>
        uint8 Status()
        {
            return ReadRegister(_Descriptor.Spacing);
        }

        /// <summary>
        /// Reads the output-data register.
        /// </summary>
        uint8 Data()
        {
            return ReadRegister(0);
        }

        /// <summary>
        /// Writes one input-data byte.
        /// </summary>
        void Data(uint8 value)
        {
            WriteRegister(0, value);
        }

        /// <summary>
        /// Writes one KCS framing command.
        /// </summary>
        void Command(uint8 value)
        {
            WriteRegister(_Descriptor.Spacing, value);
        }

        /// <summary>
        /// Yields the processor while respecting the current transaction or recovery timeout.
        /// </summary>
        bool Wait()
        {
            if (!NT_SUCCESS(_AccessStatus) || getElapsedNanoseconds(_StartTimestamp) >= _TimeoutNanoseconds)
            {
                return false;
            }

            // Reuse the Core delay while retaining one shared timeout across all KCS polling steps.
            sleepMs(1);

            return getElapsedNanoseconds(_StartTimestamp) < _TimeoutNanoseconds;
        }

        /// <summary>
        /// Allows at most another 200 milliseconds for the abort handshake.
        /// </summary>
        void BeginRecovery()
        {
            _StartTimestamp     = getHighResolutionTimestamp();
            _TimeoutNanoseconds = RecoveryTimeoutNanoseconds;
        }

    private:
        /// <summary>
        /// Stores the firmware-selected register locations.
        /// </summary>
        const IPMIFirmware::Interface& _Descriptor;

        /// <summary>
        /// Stores the optional uncached memory mapping.
        /// </summary>
        volatile uint8* _Mapping;

        /// <summary>
        /// Stores the monotonic start timestamp for the current transaction or recovery window.
        /// </summary>
        uint64 _StartTimestamp;

        /// <summary>
        /// Stores the maximum elapsed time for the current transaction or recovery window.
        /// </summary>
        uint64 _TimeoutNanoseconds;

        /// <summary>
        /// Preserves the first I/O-port failure and prevents further register operations after it.
        /// </summary>
        NTSTATUS _AccessStatus = STATUS_SUCCESS;

        /// <summary>
        /// Reads one byte through the shared port helper or the ordered MMIO primitive.
        /// </summary>
        uint8 ReadRegister(uint32 offset)
        {
            if (!NT_SUCCESS(_AccessStatus))
            {
                return 0;
            }

            if (_Descriptor.IoSpace)
            {
                uint8 value = 0;
                _AccessStatus = Device::ReadIoPortUInt8(static_cast<uint16>(_Descriptor.Address + offset), value);

                return value;
            }

            return READ_REGISTER_UCHAR(_Mapping + offset);
        }

        /// <summary>
        /// Writes one byte through the shared port helper or the ordered MMIO primitive.
        /// </summary>
        void WriteRegister(uint32 offset, uint8 value)
        {
            // Stop even recovery writes after a helper failure, preserving the original native error for the caller.
            if (!NT_SUCCESS(_AccessStatus))
            {
                return;
            }

            if (_Descriptor.IoSpace)
            {
                _AccessStatus = Device::WriteIoPortUInt8(static_cast<uint16>(_Descriptor.Address + offset), value);
            }
            else
            {
                WRITE_REGISTER_UCHAR(_Mapping + offset, value);
            }
        }
    };

    /// <summary>
    /// Exchanges one packet through the validated KCS register window.
    /// </summary>
    /// <param name="context">The KCS target for this exchange.</param>
    /// <param name="packet">The request and response packet.</param>
    /// <returns>The native transport status.</returns>
    NTSTATUS ExchangePacket(_In_ const void* context, IPMI::Packet& packet)
    {
        const auto& target = *static_cast<const KcsTarget*>(context);

        // Clear response storage so the packet contains only data from the current exchange.
        packet.ResponseLength = 0;
        packet.CompletionCode = 0xFF;
        RtlZeroMemory(packet.Response, sizeof(packet.Response));

        Registers registers(target.Descriptor, target.Mapping);
        const auto result = IPMIKcsProtocol::Exchange(registers, packet);

        // Return a register-access failure before interpreting any resulting protocol failure.
        if (!NT_SUCCESS(registers.AccessStatus()))
        {
            return registers.AccessStatus();
        }

        switch (result)
        {
            case IPMIKcsProtocol::Result::Success: return STATUS_SUCCESS;
            case IPMIKcsProtocol::Result::Busy:    return STATUS_DEVICE_BUSY;
            case IPMIKcsProtocol::Result::Timeout: return STATUS_IO_TIMEOUT;
            default:                               return STATUS_DEVICE_PROTOCOL_ERROR;
        }
    }

}

namespace IPMIAccess
{
    /// <inheritdoc/>
    _Use_decl_annotations_
    NTSTATUS GetReadPacket(void* buffer, uint32 inputLength, uint32 outputLength, IPMI::Packet** packet)
    {
        *packet = nullptr;

        if (KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            return STATUS_INVALID_DEVICE_STATE;
        }

        if (buffer == nullptr || inputLength < sizeof(IPMI::Packet) || outputLength < sizeof(IPMI::Packet))
        {
            return STATUS_BUFFER_TOO_SMALL;
        }

        *packet = static_cast<IPMI::Packet*>(buffer);
        return STATUS_SUCCESS;
    }

    /// <inheritdoc/>
    NTSTATUS ReadUsingKcs(const SmbiosTable& table, IPMI::Packet& packet, uint64& information, KcsRead read)
    {
        information = 0;

        if (!NT_SUCCESS(table.Status()))
        {
            return table.Status();
        }

        // Serialize the complete KCS transaction, including recovery, under one mutex.
        HardwareAccessSynchronization::Guard guard(HardwareAccessSynchronization::Resource::IPMI);

        if (!guard.IsAcquired())
        {
            return guard.Status();
        }

        IPMIFirmware::Interface descriptor = {};
        if (!IPMIFirmware::FindKcs(table.Data(), table.Length(), packet.Index, descriptor))
        {
            return STATUS_NOT_FOUND;
        }

        // Check the operating-system KCS owner before accessing firmware-described registers.
        auto status = CheckOperatingSystemOwner();

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto span = descriptor.Spacing + 1;
        volatile uint8* mapping = nullptr;

        if (descriptor.IoSpace)
        {
            if (!HardwareAccessPorts::IsSafeIoPortRange(static_cast<uint32>(descriptor.Address), span))
            {
                return STATUS_ACCESS_DENIED;
            }
        }
        else
        {
            // Validate the firmware-described register span against RAM before mapping it.
            if (!IsDeviceMemory(descriptor.Address, span))
            {
                return STATUS_ACCESS_DENIED;
            }

            PHYSICAL_ADDRESS address;
            address.QuadPart = static_cast<LONGLONG>(descriptor.Address);
            mapping = static_cast<volatile uint8*>(MmMapIoSpace(address, span, MmNonCached));

            if (mapping == nullptr)
            {
                return STATUS_INSUFFICIENT_RESOURCES;
            }
        }

        const KcsTarget target = { descriptor, mapping };

        status = read(packet, ExchangePacket, &target);

        if (mapping != nullptr)
        {
            MmUnmapIoSpace(const_cast<uint8*>(mapping), span);
        }

        // BMC completion codes remain in the packet. Only a native failure suppresses the output.
        if (NT_SUCCESS(status))
        {
            information = sizeof(packet);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        information = 0;

        IPMI::Packet* packet = nullptr;
        const auto status = GetReadPacket(buffer, inputLength, outputLength, &packet);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (!IPMI::IsMonitoringRequest(*packet))
        {
            return STATUS_INVALID_PARAMETER;
        }

        const SmbiosTable table;

        return ReadUsingKcs(table, *packet, information,
            [](IPMI::Packet& request, PacketExchange exchange, const void* context)
            {
                return exchange(context, request);
            });
    }
}
