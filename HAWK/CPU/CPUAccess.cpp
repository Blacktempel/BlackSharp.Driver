// SPDX-License-Identifier: MPL-2.0

#include <CPU/CPUAccess.h>

#include <CPU/AmdCommonHardware.h>
#include <CPU/AmdSmuCommandPolicy.h>
#include <CPU/AmdLegacyHardware.h>
#include <CPU/AmdThermalHardware.h>
#include <CPU/CPUAccessConstants.h>
#include <CPU/CPUAccessPolicy.h>
#include <Core/KernelUniquePtr.h>
#include <PciVendorIdentifiers.h>
#include <Device.h>

#include <intrin.h>
#include <aux_klib.h>
#include <ntintsafe.h>

using namespace CpuAccessConstants;
using namespace PciConfiguration;
using namespace AmdLegacyHardware;
using namespace AmdCommonHardware;
using namespace AmdThermalHardware;

using PciVendorIdentifiers::AmdVendorID;
using PciVendorIdentifiers::IntelVendorID;

#if defined(_M_AMD64) || defined(_M_IX86)

#if defined(_M_IX86)
    /// <summary>
    /// Reads Family 10h APERF and MPERF using consecutive assembly reads.
    /// </summary>
    /// <param name="sample">Receives APERF and MPERF in two consecutive 64-bit fields.</param>
    /// <param name="scratch">Provides two writable argument slots for the first register value.</param>
    extern "C" void __cdecl ReadAmdFamily10AperfMperf(uint64* sample, uint64 scratch);
#else
    /// <summary>
    /// Reads Family 10h APERF and MPERF using consecutive assembly reads.
    /// </summary>
    /// <param name="sample">Receives APERF and MPERF in two consecutive 64-bit fields.</param>
    extern "C" void ReadAmdFamily10AperfMperf(uint64* sample);
#endif

#endif

namespace
{
    /// <summary>
    /// Defines the first CPUID leaf reserved for a hypervisor interface.
    /// </summary>
    constexpr uint32 CpuidHypervisorLeaf        = 0x40000000u;

    /// <summary>
    /// Defines the CPUID feature mask that reports a present hypervisor.
    /// </summary>
    constexpr uint32 CpuidHypervisorPresentMask = 1u << 31;

    /// <summary>
    /// Defines the fixed Intel mailbox busy mask value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMailboxBusyMask             = 0x80000000u;

    /// <summary>
    /// Defines the fixed Intel oc mailbox busy mask value used by the native driver.
    /// </summary>
    constexpr uint64 IntelOcMailboxBusyMask           = 0x8000000000000000ull;

    /// <summary>
    /// Defines the fixed default timeout microseconds value used by the native driver.
    /// </summary>
    constexpr uint32 DefaultTimeoutMicroseconds       = 100000;

    /// <summary>
    /// Defines the fixed minimum clock duration microseconds value used by the native driver.
    /// </summary>
    constexpr uint32 MinimumClockDurationMicroseconds = 1000;

    /// <summary>
    /// Defines the fixed maximum clock duration microseconds value used by the native driver.
    /// </summary>
    constexpr uint32 MaximumClockDurationMicroseconds = 100000;

    /// <summary>
    /// Counts non-halted cycles (event 76h) in user and kernel mode.
    /// </summary>
    constexpr uint64 AmdNonHaltedCyclesEventSelect = 0x00430076ull;

    /// <summary>
    /// Counts the legacy counter indices that support event 76h on all supported processors.
    /// </summary>
    constexpr uint32 AmdLegacyCalibrationCounterCount = 3;

    /// <summary>
    /// Masks the implemented bits of a Family 10h performance counter.
    /// </summary>
    constexpr uint64 AmdFamily10PerformanceCounterMask = (1ull << 48) - 1;

    /// <summary>
    /// Converts a Windows interrupt-time unit to nanoseconds.
    /// </summary>
    constexpr uint64 NanosecondsPerInterruptTimeUnit = 100;

    /// <summary>
    /// Selects both read permissions for an adjacent APERF and MPERF batch pair.
    /// </summary>
    constexpr uint32 AdjacentMsrReadPairMask = 3u;

    /// <summary>
    /// Identifies Windows 10 version 1903, the first version with per-counter HAL reservations.
    /// </summary>
    constexpr uint32 Windows10CounterReservationBuild = 18362;

    /// <summary>
    /// Identifies the Windows major version that introduced per-counter HAL reservations.
    /// </summary>
    constexpr uint32 Windows10MajorVersion = 10;

    /// <summary>
    /// Converts seconds to microseconds when calculating the QPC interval.
    /// </summary>
    constexpr uint64 MicrosecondsPerSecond = 1000000ull;

    /// <summary>
    /// Converts seconds to nanoseconds when reporting elapsed QPC time.
    /// </summary>
    constexpr uint64 NanosecondsPerSecond  = 1000000000ull;

    /// <summary>
    /// Stores the retry interval for an unsuccessful Intel PCH search in 100 ns units.
    /// </summary>
    constexpr uint64 IntelPchTemperatureDiscoveryRetryInterval = 5 * NanosecondsPerSecond / NanosecondsPerInterruptTimeUnit;

    /// <summary>
    /// Programs architectural Intel LLC misses (event 2Eh, unit mask 41h) in user and kernel mode.
    /// </summary>
    constexpr uint64 IntelLastLevelCacheMissEventSelect = 0x0043412Eull;

    /// <summary>
    /// Defines the first general-purpose enable bit in IA32_PERF_GLOBAL_CTRL.
    /// </summary>
    constexpr uint64 IntelPerformanceCounterEnableBase = 1ull;

    /// <summary>
    /// Selects the general-purpose PMU counter-count field of architectural CPUID leaf 0Ah.
    /// </summary>
    constexpr uint32 IntelPerformanceCounterCountShift = 8;

    /// <summary>
    /// Masks the eight-bit general-purpose PMU counter-count field.
    /// </summary>
    constexpr uint32 IntelPerformanceCounterCountMask = 0xFFu;

    /// <summary>
    /// Limits the search to the general-purpose enable bits in IA32_PERF_GLOBAL_CTRL.
    /// </summary>
    constexpr uint32 MaximumIntelGeneralPerformanceCounters = 32;

    /// <summary>
    /// Identifies the first PMU version that reports counters claimed by independent agents.
    /// </summary>
    constexpr uint32 IntelPerformanceGlobalInUseMinimumVersion = 4;

    /// <summary>
    /// Defines the fixed PCI class code offset value used by the native driver.
    /// </summary>
    constexpr uint32 PciClassCodeOffset               = 0x08;

    /// <summary>
    /// Defines the fixed PCI host bridge base class value used by the native driver.
    /// </summary>
    constexpr uint8  PciHostBridgeBaseClass           = 0x06;

    /// <summary>
    /// Defines the fixed PCI host bridge sub class value used by the native driver.
    /// </summary>
    constexpr uint8  PciHostBridgeSubClass            = 0x00;

    /// <summary>
    /// Defines the fixed PCI system peripheral base class value used by the native driver.
    /// </summary>
    constexpr uint8  PciSystemPeripheralBaseClass     = 0x08;

    /// <summary>
    /// Defines the fixed PCI system peripheral other sub class value used by the native driver.
    /// </summary>
    constexpr uint8  PciSystemPeripheralOtherSubClass = 0x80;

    /// <summary>
    /// Defines the PCI memory-controller base class required for Intel P2SB.
    /// </summary>
    constexpr uint8  PciMemoryControllerBaseClass     = 0x05;

    /// <summary>
    /// Defines the PCI other-memory-controller subclass required for Intel P2SB.
    /// </summary>
    constexpr uint8  PciMemoryControllerOtherSubClass = 0x80;

    /// <summary>
    /// Defines the fixed AMD memory reference clock offset value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryReferenceClockOffset          = 0x68;

    /// <summary>
    /// Defines the fixed AMD PMT mailbox address offset value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtMailboxAddressOffset             = 0xB8;

    /// <summary>
    /// Defines the fixed AMD PMT mailbox data offset value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtMailboxDataOffset                = 0xBC;

    /// <summary>
    /// Defines the fixed Intel sideband command offset value used by the native driver.
    /// </summary>
    constexpr uint32 IntelSidebandCommandOffset       = 0xD0;

    /// <summary>
    /// Defines the fixed Intel sideband data offset value used by the native driver.
    /// </summary>
    constexpr uint32 IntelSidebandDataOffset          = 0xD4;

    /// <summary>
    /// Defines the fixed Intel vendor ID value used by the native driver.
    /// </summary>

    /// <summary>
    /// Defines the fixed Intel ice lake pcu cr1 device ID value used by the native driver.
    /// </summary>
    constexpr uint16 IntelIceLakePcuCr1DeviceID       = 0x3459;

    /// <summary>
    /// Defines the fixed Intel xeon pcu cr1 device ID value used by the native driver.
    /// </summary>
    constexpr uint16 IntelXeonPcuCr1DeviceID          = 0x3259;

    /// <summary>
    /// Defines the fixed AMD PMT fallback length value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtFallbackLength             = 0x1000;

    /// <summary>
    /// Defines the fixed AMD PMT maximum length value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtMaximumLength              = 0x1D00;

    /// <summary>
    /// Defines the fixed AMD PMT maximum attempts value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtMaximumAttempts            = 4;

    /// <summary>
    /// Defines the fixed AMD PMT mailbox poll count value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtMailboxPollCount           = 4;

    /// <summary>
    /// Defines the fixed AMD PMT mailbox delay microseconds value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtMailboxDelayMicroseconds   = 10000;

    /// <summary>
    /// Defines the fixed AMD PMT enable delay microseconds value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtEnableDelayMicroseconds    = 20000;

    /// <summary>
    /// Defines the fixed AMD PMT success response value used by the native driver.
    /// </summary>
    constexpr uint32 AmdPmtSuccessResponse            = 1;

    /// <summary>
    /// Represents AMD PMT version length state used by the kernel driver.
    /// </summary>
    struct AmdPmtVersionLength
    {
        /// <summary>
        /// Stores the version state associated with this instance.
        /// </summary>
        uint32 Version;

        /// <summary>
        /// Stores the length state associated with this instance.
        /// </summary>
        uint32 Length;
    };

    /// <summary>
    /// Defines the fixed AMD PMT version lengths value used by the native driver.
    /// </summary>
    constexpr AmdPmtVersionLength AmdPmtVersionLengths[] =
    {
        { 0x00621202, 0x0994 },
        { 0x00621102, 0x0724 },
        { 0x00620205, 0x0994 },
        { 0x00620105, 0x077C },
        { 0x005D0008, 0x0D40 },
        { 0x005C0303, 0x0E00 },
        { 0x005C0402, 0x0974 },
        { 0x00540004, 0x08BC },
        { 0x00540005, 0x08E0 },
        { 0x00540104, 0x06BC },
        { 0x00540105, 0x06BC },
        { 0x004C0006, 0x0B00 },
        { 0x004C0007, 0x0B00 },
        { 0x004C0009, 0x0B00 },
        { 0x00470004, 0x1D00 },
        { 0x00450005, 0x0700 },
        { 0x00400005, 0x06C0 },
        { 0x00380005, 0x1AB0 },
        { 0x00380505, 0x1000 },
        { 0x00380804, 0x08A4 },
        { 0x00380805, 0x08F0 },
        { 0x00380904, 0x05A4 },
        { 0x00380905, 0x05D0 },
        { 0x00370005, 0x08C8 },
        { 0x00370004, 0x08AC },
        { 0x00370002, 0x088C },
        { 0x00370001, 0x0884 },
        { 0x00370000, 0x0794 },
        { 0x002D0008, 0x1AB0 },
        { 0x002D0208, 0x1000 },
        { 0x00240002, 0x1A00 },
        { 0x00240003, 0x1A00 },
        { 0x00240502, 0x1000 },
        { 0x00240503, 0x1000 },
        { 0x00240802, 0x07E0 },
        { 0x00240803, 0x07E4 },
        { 0x00240902, 0x0514 },
        { 0x00240903, 0x0518 },
        { 0x001E0004, 0x0608 },
        { 0x002B0000, 0x0400 },
        { 0x00190001, 0x0400 },
    };

    /// <summary>
    /// Represents AMD PMT mailbox configuration state used by the kernel driver.
    /// </summary>
    struct AmdPmtMailboxConfiguration
    {
        /// <summary>
        /// Stores the device ID state associated with this instance.
        /// </summary>
        uint16 DeviceID;

        /// <summary>
        /// Stores the shared SMU mailbox layout index associated with the device.
        /// </summary>
        uint32 MailboxLayoutIndex;
    };

    /// <summary>
    /// Defines the fixed AMD PMT mailbox configurations value used by the native driver.
    /// </summary>
    constexpr AmdPmtMailboxConfiguration AmdPmtMailboxConfigurations[] =
    {
        { 0x1450, AmdSmuMailboxConfiguration0Index },
        { AmdSmuCommandPolicy::MatisseVermeerHostBridgeDeviceID, AmdSmuMailboxConfiguration1Index },
        { 0x14A4, AmdSmuMailboxConfiguration1Index },
        { 0x14D8, AmdSmuMailboxConfiguration1Index },
        { 0x14B5, AmdSmuMailboxConfiguration2Index },
        { 0x14E8, AmdSmuMailboxConfiguration2Index },
        { 0x1507, AmdSmuMailboxConfiguration2Index },
        { 0x15D0, AmdSmuMailboxConfiguration2Index },
        { 0x15F8, AmdSmuMailboxConfiguration2Index },
        { 0x1630, AmdSmuMailboxConfiguration2Index },
        { 0x1645, AmdSmuMailboxConfiguration2Index },
    };

    /// <summary>
    /// Synchronizes access to hardware or state shared by concurrent requests.
    /// </summary>
    KMUTEX g_CpuAccessMutex;

    /// <summary>
    /// Identifies the register layout for a supported Intel PCH thermal function.
    /// </summary>
    enum class IntelPchTemperatureRoute : uint8
    {
        /// <summary>
        /// No supported thermal function is known.
        /// </summary>
        None = 0,

        /// <summary>
        /// Temperature is exposed through the thermal function's memory BAR.
        /// </summary>
        ThermalBar = 1,

        /// <summary>
        /// Temperature is exposed through the fixed PWRM register window.
        /// </summary>
        FixedPwrm = 2,
    };

    /// <summary>
    /// Stores the PCI location of an allowlisted Intel PCH thermal function.
    /// </summary>
    struct IntelPchTemperatureLocation
    {
        /// <summary>
        /// Contains the packed PCI address of the thermal function.
        /// </summary>
        uint32 PciAddress;

        /// <summary>
        /// Contains the PCI vendor and device identifiers in one dword.
        /// </summary>
        uint32 Identity;

        /// <summary>
        /// Selects the temperature register layout.
        /// </summary>
        IntelPchTemperatureRoute Route;
    };

    /// <summary>
    /// Stores Intel PCH discovery state.
    /// </summary>
    struct IntelPchTemperatureDiscoveryState
    {
        /// <summary>
        /// Stores the last supported thermal function, if one was found.
        /// </summary>
        IntelPchTemperatureLocation Location;

        /// <summary>
        /// Stores the previous interrupt time sample, including time spent asleep.
        /// </summary>
        uint64 InterruptTime;

        /// <summary>
        /// Stores the previous interrupt time sample, excluding time spent asleep.
        /// </summary>
        uint64 UnbiasedInterruptTime;

        /// <summary>
        /// Stores the earliest unbiased interrupt time for a retry, or zero.
        /// </summary>
        uint64 RetryTime;
    };

    /// <summary>
    /// Stores the cached Intel PCH location and discovery timestamps.
    /// </summary>
    IntelPchTemperatureDiscoveryState g_IntelPchTemperatureDiscovery = {};

    /// <summary>
    /// Scopes acquisition and release of CPU access state.
    /// </summary>
    class CpuAccessGuard
    {
    public:
        /// <summary>
        /// Initializes a new <c>CpuAccessGuard</c> instance.
        /// </summary>
        CpuAccessGuard()
            // Serialize selector/data register pairs and mailbox transactions across all CPU access IOCTLs.
            : _Status(KeWaitForSingleObject(&g_CpuAccessMutex, Executive, KernelMode, FALSE, nullptr))
        {
        }

        /// <summary>
        /// Releases resources held by the <c>CpuAccessGuard</c> instance.
        /// </summary>
        ~CpuAccessGuard()
        {
            if (NT_SUCCESS(_Status))
            {
                // Release the global hardware transaction lock after the complete operation has finished.
                KeReleaseMutex(&g_CpuAccessMutex, FALSE);
            }
        }

        /// <summary>
        /// Performs the status operation for the native driver.
        /// </summary>
        /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
        NTSTATUS Status() const
        {
            return _Status;
        }

    private:
        /// <summary>
        /// Stores the status state associated with this instance.
        /// </summary>
        NTSTATUS _Status;
    };

    /// <summary>
    /// Scopes acquisition and release of processor affinity state.
    /// </summary>
    class ProcessorAffinityGuard
    {
    public:
        /// <summary>
        /// Initializes a new <c>ProcessorAffinityGuard</c> instance.
        /// </summary>
        /// <param name="target">The logical processor or hardware target for the operation.</param>
        explicit ProcessorAffinityGuard(const CpuLogicalProcessorTarget& target)
            : _Active(false)
        {
            RtlZeroMemory(&_PreviousAffinity, sizeof(_PreviousAffinity));

            GROUP_AFFINITY affinity = { 0 };
            affinity.Group          = target.Group;
            affinity.Mask           = 1ull << target.Number;

            // Move the system thread to the selected processor group so the following register instruction targets the
            // requested CPU.
            KeSetSystemGroupAffinityThread(&affinity, &_PreviousAffinity);
            _Active = true;
        }

        /// <summary>
        /// Releases resources held by the <c>ProcessorAffinityGuard</c> instance.
        /// </summary>
        ~ProcessorAffinityGuard()
        {
            if (_Active)
            {
                // Restore the thread's original processor group and affinity after the targeted instruction.
                KeRevertToUserGroupAffinityThread(&_PreviousAffinity);
            }
        }

    private:
        /// <summary>
        /// Stores the previous affinity state associated with this instance.
        /// </summary>
        GROUP_AFFINITY _PreviousAffinity;

        /// <summary>
        /// Stores the active state associated with this instance.
        /// </summary>
        bool           _Active;
    };

    /// <summary>
    /// Determines whether the packet header satisfies the required constraints.
    /// </summary>
    /// <param name="size">The SMBus transfer size or protocol selector.</param>
    /// <param name="version">The version used by the operation.</param>
    /// <param name="requiredSize">The required size used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsPacketHeaderValid(uint32 size, uint32 version, uint32 requiredSize)
    {
        return size >= requiredSize && version == CPU_ACCESS_VERSION;
    }

    /// <summary>
    /// Validates buffer.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="requiredInput">The required input used by the operation.</param>
    /// <param name="requiredOutput">The required output used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateBuffer(void* buffer, uint32 inputLength, uint32 outputLength, uint32 requiredInput, uint32 requiredOutput)
    {
        if (buffer == nullptr)
        {
            return STATUS_INVALID_PARAMETER;
        }

        if (inputLength < requiredInput || outputLength < requiredOutput)
        {
            return STATUS_BUFFER_TOO_SMALL;
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Validates target.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateTarget(const CpuLogicalProcessorTarget& target)
    {
        // Query the kernel's active group topology before accepting a caller-selected processor group.
        const auto groupCount = KeQueryActiveGroupCount();

        if (target.Group >= groupCount)
        {
            return STATUS_INVALID_PARAMETER;
        }

        // Query the live processor count for the selected group so an offline or nonexistent CPU cannot be targeted.
        const auto processorCount = KeQueryActiveProcessorCountEx(target.Group);

        if (target.Number >= processorCount || target.Number >= MaximumProcessorNumberPerGroup)
        {
            return STATUS_INVALID_PARAMETER;
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Executes one CPUID leaf on the logical processor selected by the active affinity guard.
    /// </summary>
    /// <param name="leaf">The leaf used by the operation.</param>
    /// <param name="subleaf">The subleaf used by the operation.</param>
    /// <param name="registers">The registers used by the operation.</param>
    void ExecuteCpuid(uint32 leaf, uint32 subleaf, int registers[CpuidRegisterCount])
    {
        // Execute CPUID on the processor selected by the caller's active affinity guard.
        __cpuidex(registers, static_cast<int>(leaf), static_cast<int>(subleaf));
    }

    /// <summary>
    /// Determines whether the vendor condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="ebx">The EBX used by the operation.</param>
    /// <param name="edx">The EDX used by the operation.</param>
    /// <param name="ecx">The ECX used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsVendor(const CpuLogicalProcessorTarget& target, uint32 ebx, uint32 edx, uint32 ecx)
    {
        // CPUID executes on the current processor, so vendor detection must use the same target as the later operation.
        ProcessorAffinityGuard guard(target);
        int registers[CpuidRegisterCount] = { 0 };

        // Read the architectural vendor leaf directly from the selected logical processor.
        ExecuteCpuid(CpuidVendorLeaf, 0, registers);

        return static_cast<uint32>(registers[CpuidEbxIndex]) == ebx
            && static_cast<uint32>(registers[CpuidEdxIndex]) == edx
            && static_cast<uint32>(registers[CpuidEcxIndex]) == ecx;
    }

    /// <summary>
    /// Determines whether the Intel condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntel(const CpuLogicalProcessorTarget& target)
    {
        return IsVendor(target, IntelVendorEbx, IntelVendorEdx, IntelVendorEcx);
    }

    /// <summary>
    /// Determines whether the AMD condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmd(const CpuLogicalProcessorTarget& target)
    {
        return IsVendor(target, AmdVendorEbx, AmdVendorEdx, AmdVendorEcx);
    }

    /// <summary>
    /// Attempts to get AMD family model.
    /// </summary>
    /// <param name="family">The family used by the operation.</param>
    /// <param name="model">The model used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryGetAmdFamilyModel(uint32& family, uint32& model)
    {
        // Legacy AMD register layouts in this driver are package-wide, so processor zero is the canonical probe target.
        const CpuLogicalProcessorTarget target = { 0 };

        if (!IsAmd(target))
        {
            return false;
        }

        ProcessorAffinityGuard guard(target);
        int registers[CpuidRegisterCount] = { 0 };

        // Read the processor signature that encodes the AMD family and model.
        ExecuteCpuid(CpuidFeatureLeaf, 0, registers);

        const auto signature      = static_cast<uint32>(registers[CpuidEaxIndex]);
        const auto baseFamily     = (signature >> CpuidSignatureBaseFamilyShift    ) & CpuidSignatureBaseFamilyMask;
        const auto extendedFamily = (signature >> CpuidSignatureExtendedFamilyShift) & CpuidSignatureExtendedFamilyMask;
        const auto baseModel      = (signature >> CpuidSignatureBaseModelShift     ) & CpuidSignatureBaseModelMask;
        const auto extendedModel  = (signature >> CpuidSignatureExtendedModelShift ) & CpuidSignatureExtendedModelMask;

        // Extended fields participate only when the architectural base-family escape value is present.
        family = baseFamily == CpuidExtendedFamilyEncoding
               ? baseFamily + extendedFamily
               : baseFamily;
        model  = baseFamily == CpuidExtendedFamilyEncoding
               ? baseModel | (extendedModel << CpuidSignatureBaseModelShift)
               : baseModel;

        return true;
    }

    /// <summary>
    /// Determines whether the CPUID leaf allowed condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="leaf">The leaf used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsCpuidLeafAllowed(const CpuLogicalProcessorTarget& target, uint32 leaf)
    {
        // CPUID publishes separate maxima for architectural, hypervisor, and extended leaf namespaces.
        ProcessorAffinityGuard guard(target);
        int registers[CpuidRegisterCount] = { 0 };

        if (leaf < CpuidHypervisorLeaf)
        {
            // Read the maximum supported architectural leaf from CPUID leaf zero.
            ExecuteCpuid(CpuidVendorLeaf, 0, registers);

            return leaf <= static_cast<uint32>(registers[CpuidEaxIndex]);
        }

        if (leaf >= CpuidMaximumExtendedLeaf)
        {
            // Read the separately reported upper bound for extended CPUID leaves.
            ExecuteCpuid(CpuidMaximumExtendedLeaf, 0, registers);

            return leaf <= static_cast<uint32>(registers[CpuidEaxIndex]);
        }

        // Read the feature flags because hypervisor leaves are valid only when a hypervisor is reported.
        ExecuteCpuid(CpuidFeatureLeaf, 0, registers);

        if ((static_cast<uint32>(registers[CpuidEcxIndex]) & CpuidHypervisorPresentMask) == 0)
        {
            return false;
        }

        // Ask the hypervisor interface for the maximum leaf that it implements.
        ExecuteCpuid(CpuidHypervisorLeaf, 0, registers);
        const auto maximumHypervisorLeaf = static_cast<uint32>(registers[CpuidEaxIndex]);

        return maximumHypervisorLeaf >= CpuidHypervisorLeaf && leaf <= maximumHypervisorLeaf;
    }

    /// <summary>
    /// Executes RDMSR on the current logical processor and translates processor faults into an NTSTATUS value.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadMsrUnsafe(uint32 msr, uint64& value)
    {
        // Unsupported MSRs raise a processor exception in kernel mode; SEH converts it into a caller-visible status.
        __try
        {
            // Issue the privileged RDMSR instruction for the already validated register number.
            value = __readmsr(msr);

            return STATUS_SUCCESS;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            value = 0;

            return GetExceptionCode();
        }
    }

    /// <summary>
    /// Reads the actual and maximum performance counters on the active logical processor.
    /// </summary>
    /// <param name="useAmdFamily10CounterPair">Whether the CPU requires the adjacent Family 10h reads.</param>
    /// <param name="aperf">Receives the actual-performance counter.</param>
    /// <param name="mperf">Receives the maximum-performance counter.</param>
    /// <returns>The status of the counter reads.</returns>
    NTSTATUS ReadAperfMperfSnapshot(bool useAmdFamily10CounterPair, uint64& aperf, uint64& mperf)
    {
#if defined(_M_AMD64) || defined(_M_IX86)
        if (useAmdFamily10CounterPair)
        {
            uint64 sample[2] = {};
            const auto flags = __readeflags();

            __try
            {
                __try
                {
                    _disable();
#if defined(_M_IX86)
                    ReadAmdFamily10AperfMperf(sample, 0);
#else
                    ReadAmdFamily10AperfMperf(sample);
#endif
                }
                __finally
                {
                    // Restore the saved interrupt state on both the normal and exception paths.
                    __writeeflags(flags);
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                // Restore the saved flags in the active exception handler as well as the unwind cleanup.
                __writeeflags(flags);
                aperf = 0;
                mperf = 0;

                return GetExceptionCode();
            }

            aperf = sample[0];
            mperf = sample[1];

            return STATUS_SUCCESS;
        }
#else
        UNREFERENCED_PARAMETER(useAmdFamily10CounterPair);
#endif

        const auto status = ReadMsrUnsafe(MsrIa32Aperf, aperf);

        return NT_SUCCESS(status)
             ? ReadMsrUnsafe(MsrIa32Mperf, mperf)
             : status;
    }

    /// <summary>
    /// Executes WRMSR on the current logical processor and translates processor faults into an NTSTATUS value.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WriteMsrUnsafe(uint32 msr, uint64 value)
    {
        // A policy-approved register can still fault on a different stepping, so the privileged instruction stays
        // guarded.
        __try
        {
            // Issue the privileged WRMSR instruction for the policy-approved register and value.
            __writemsr(msr, value);

            return STATUS_SUCCESS;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }
    }

    /// <summary>
    /// Releases a hardware performance counter reservation when it leaves scope.
    /// </summary>
    class HardwareCounterReservation
    {
    public:
        /// <summary>
        /// Releases the current reservation.
        /// </summary>
        ~HardwareCounterReservation()
        {
            Release();
        }

        /// <summary>
        /// Reserves one hardware counter on the specified logical processor.
        /// </summary>
        /// <param name="target">The processor whose counter is requested.</param>
        /// <param name="index">The physical counter index to reserve.</param>
        /// <returns>The status returned by the HAL.</returns>
        NTSTATUS Reserve(const CpuLogicalProcessorTarget& target, uint32 index)
        {
            GROUP_AFFINITY affinity = { 0 };
            affinity.Group          = target.Group;
            affinity.Mask           = 1ull << target.Number;

            PHYSICAL_COUNTER_RESOURCE_LIST resources = { 0 };
            resources.Count                        = 1;
            resources.Descriptors[0].Type          = ResourceTypeSingle;
            resources.Descriptors[0].u.CounterIndex = index;

            return HalAllocateHardwareCounters(&affinity, 1, &resources, &_Handle);
        }

        /// <summary>
        /// Reserves the entire PMU on Windows versions that do not support per-counter reservations.
        /// </summary>
        /// <returns>The status returned by the HAL.</returns>
        NTSTATUS ReserveAll()
        {
            return HalAllocateHardwareCounters(nullptr, 0, nullptr, &_Handle);
        }

        /// <summary>
        /// Releases the HAL handle and clears it.
        /// </summary>
        void Release()
        {
            if (_Handle != nullptr)
            {
                HalFreeHardwareCounters(_Handle);
                _Handle = nullptr;
            }
        }

    private:
        /// <summary>
        /// Stores the current HAL counter reservation.
        /// </summary>
        HANDLE _Handle = nullptr;
    };

    /// <summary>
    /// Holds one Family 10h core's PMU reservation and sample baseline.
    /// </summary>
    struct AmdEffectiveClockCounter
    {
        /// <summary>
        /// Links the next reservation in the CPU access list.
        /// </summary>
        AmdEffectiveClockCounter* Next = nullptr;

        /// <summary>
        /// Identifies the file object that owns the reservation.
        /// </summary>
        PFILE_OBJECT Owner = nullptr;

        /// <summary>
        /// Identifies the processor whose registers are reserved.
        /// </summary>
        CpuLogicalProcessorTarget Target = {};

        /// <summary>
        /// Holds the allocator's exclusive reservation for this counter index.
        /// </summary>
        HardwareCounterReservation Reservation;

        /// <summary>
        /// Identifies the selected performance event and counter register pair.
        /// </summary>
        uint32 Index = 0;

        /// <summary>
        /// Stores the original counter value for restoration.
        /// </summary>
        uint64 SavedCounter = 0;

        /// <summary>
        /// Stores the most recent 48-bit counter reading.
        /// </summary>
        uint64 Cycles = 0;

        /// <summary>
        /// Stores the latest precise interrupt time in 100-nanosecond units, including sleep.
        /// </summary>
        uint64 Time = 0;

        /// <summary>
        /// Stores the latest unbiased interrupt time in 100-nanosecond units, excluding sleep.
        /// </summary>
        uint64 UnbiasedTime = 0;
    };

    /// <summary>
    /// Heads the list of Family 10h counter reservations protected by the CPU access mutex.
    /// </summary>
    AmdEffectiveClockCounter* g_AmdEffectiveClockCounters = nullptr;

    /// <summary>
    /// Marks file objects closed to new CPU counter reservations.
    /// </summary>
    char g_ClosedCpuSession;

    /// <summary>
    /// Finds the list link for a processor's reservation or the empty link at the end of the list.
    /// </summary>
    /// <param name="target">The processor to locate.</param>
    /// <returns>The matching or empty link.</returns>
    AmdEffectiveClockCounter*& FindAmdEffectiveClockCounter(const CpuLogicalProcessorTarget& target)
    {
        auto link = &g_AmdEffectiveClockCounters;

        // Locate the reservation by the processor group and number used for affinity.
        while (*link != nullptr)
        {
            const auto& current = (*link)->Target;

            if (current.Group == target.Group && current.Number == target.Number)
            {
                break;
            }

            link = &(*link)->Next;
        }

        return *link;
    }

    /// <summary>
    /// Checks whether a Family 10h clock measurement holds the target's MSR.
    /// </summary>
    /// <param name="target">The processor whose register would be written.</param>
    /// <param name="msr">The model-specific register address.</param>
    /// <returns>Whether the MSR is the reserved event selector or counter.</returns>
    bool IsAmdEffectiveClockRegisterReserved(const CpuLogicalProcessorTarget& target, uint32 msr)
    {
        const auto counter = FindAmdEffectiveClockCounter(target);

        return counter != nullptr
            && (msr == MsrAmdPerformanceControl0 + counter->Index
             || msr == MsrAmdPerformanceCounter0 + counter->Index);
    }

    /// <summary>
    /// Unlinks a counter, restores its registers if still owned and releases its HAL reservation.
    /// </summary>
    /// <param name="link">The list link that holds the reservation.</param>
    void ReleaseAmdEffectiveClockCounter(AmdEffectiveClockCounter*& link)
    {
        KernelUniquePtr<AmdEffectiveClockCounter> counter(link);
        link = counter->Next;

        if (!NT_SUCCESS(ValidateTarget(counter->Target)))
        {
            return;
        }

        ProcessorAffinityGuard affinity(counter->Target);

        PROCESSOR_NUMBER current = {};
        KeGetCurrentProcessorNumberEx(&current);

        if (current.Group != counter->Target.Group || current.Number != counter->Target.Number)
        {
            return;
        }

        const auto selector = MsrAmdPerformanceControl0 + counter->Index;
        uint64 event = 0;

        // A selector that no longer matches may belong to another PMU client or have been reset by sleep.
        if (NT_SUCCESS(ReadMsrUnsafe(selector, event)) && event == AmdNonHaltedCyclesEventSelect
         && NT_SUCCESS(WriteMsrUnsafe(selector, 0)))
        {
            WriteMsrUnsafe(MsrAmdPerformanceCounter0 + counter->Index, counter->SavedCounter);
        }
    }

    /// <summary>
    /// Reserves a single idle PMU counter and enables non-halted cycle counting on the current processor.
    /// </summary>
    /// <param name="target">The processor selected by the active affinity guard.</param>
    /// <param name="owner">The file object owning the sample stream.</param>
    /// <param name="link">Receives the enabled reservation.</param>
    /// <returns>The result of allocating and programming the counter.</returns>
    NTSTATUS ReserveAmdEffectiveClockCounter(const CpuLogicalProcessorTarget& target, PFILE_OBJECT owner, AmdEffectiveClockCounter*& link)
    {
        RTL_OSVERSIONINFOW version = {};
        version.dwOSVersionInfoSize = sizeof(version);

        auto status = RtlGetVersion(&version);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (version.dwMajorVersion < Windows10MajorVersion
         || (version.dwMajorVersion == Windows10MajorVersion && version.dwBuildNumber < Windows10CounterReservationBuild))
        {
            return STATUS_NOT_SUPPORTED;
        }

        auto counter = MakeKernelUnique<AmdEffectiveClockCounter>();

        if (!counter)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        // Try the compatible indices and keep a reservation only when its hardware selector is unused.
        for (uint32 index = 0; index < AmdLegacyCalibrationCounterCount; ++index)
        {
            if (!NT_SUCCESS(counter->Reservation.Reserve(target, index)))
            {
                continue;
            }

            const auto selector = MsrAmdPerformanceControl0 + index;
            uint64 event = 0;
            status       = ReadMsrUnsafe(selector, event);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (event != 0)
            {
                counter->Reservation.Release();
                continue;
            }

            status = ReadMsrUnsafe(MsrAmdPerformanceCounter0 + index, counter->SavedCounter);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            counter->SavedCounter &= AmdFamily10PerformanceCounterMask;
            status = WriteMsrUnsafe(selector, AmdNonHaltedCyclesEventSelect);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            counter->Owner  = owner;
            counter->Target = target;
            counter->Index  = index;
            link            = counter.Release();

            return STATUS_SUCCESS;
        }

        return STATUS_DEVICE_BUSY;
    }

    /// <summary>
    /// Reads non-halted cycles and the elapsed time since the previous sample.
    /// </summary>
    /// <param name="packet">Specifies the processor and receives the cycle endpoints and elapsed nanoseconds.</param>
    /// <param name="owner">The file object that owns the reservation.</param>
    /// <returns>The status of the reservation and sample. A new baseline has zero elapsed time.</returns>
    NTSTATUS SampleAmdEffectiveClock(CpuClockMeasurementPacket& packet, PFILE_OBJECT owner)
    {
        if (owner == nullptr || owner->FsContext2 == &g_ClosedCpuSession)
        {
            return STATUS_FILE_CLOSED;
        }

        PROCESSOR_NUMBER current = {};
        KeGetCurrentProcessorNumberEx(&current);

        if (current.Group != packet.Target.Group || current.Number != packet.Target.Number)
        {
            return STATUS_INVALID_PARAMETER;
        }

        auto& counter = FindAmdEffectiveClockCounter(packet.Target);

        if (counter != nullptr && counter->Owner != owner)
        {
            return STATUS_DEVICE_BUSY;
        }

        if (counter == nullptr)
        {
            const auto status = ReserveAmdEffectiveClockCounter(packet.Target, owner, counter);

            if (!NT_SUCCESS(status))
            {
                return status;
            }
        }

        uint64 event = 0;
        auto status = ReadMsrUnsafe(MsrAmdPerformanceControl0 + counter->Index, event);

        if (!NT_SUCCESS(status) || event != AmdNonHaltedCyclesEventSelect)
        {
            ReleaseAmdEffectiveClockCounter(counter);
            return NT_SUCCESS(status) ? STATUS_DEVICE_BUSY : status;
        }

        uint64 cycles = 0;
        status        = ReadMsrUnsafe(MsrAmdPerformanceCounter0 + counter->Index, cycles);

        if (!NT_SUCCESS(status))
        {
            ReleaseAmdEffectiveClockCounter(counter);
            return status;
        }

        cycles &= AmdFamily10PerformanceCounterMask;

        uint64 qpc = 0;

        const auto time         = KeQueryInterruptTimePrecise(&qpc);
        const auto unbiasedTime = KeQueryUnbiasedInterruptTime();

        packet.TimestampStart     = 0;
        packet.TimestampEnd       = 0;
        packet.ReferenceStart     = 0;
        packet.ReferenceEnd       = 0;
        packet.CounterStart       = counter->Cycles;
        packet.CounterEnd         = cycles;
        packet.ElapsedNanoseconds = 0;

        if (counter->Time != 0 && time > counter->Time && unbiasedTime >= counter->UnbiasedTime)
        {
            const auto elapsed         = time - counter->Time;
            const auto unbiasedElapsed = unbiasedTime - counter->UnbiasedTime;

            // Ignore a sleep gap larger than the rounding error of the coarse unbiased timer.
            if (elapsed <= unbiasedElapsed || elapsed - unbiasedElapsed <= KeQueryTimeIncrement())
            {
                packet.ElapsedNanoseconds = elapsed * NanosecondsPerInterruptTimeUnit;
            }
        }

        counter->Cycles       = cycles;
        counter->Time         = time;
        counter->UnbiasedTime = unbiasedTime;

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Samples a counter and COFVID on the current processor over an active QPC interval.
    /// </summary>
    /// <param name="packet">Supplies the requested duration and receives the sampled endpoints.</param>
    /// <param name="counterMsr">The register whose delta records active core cycles.</param>
    /// <returns>The sample status, or STATUS_RETRY if the frequency or timing is unstable.</returns>
    NTSTATUS SampleAmdLegacyBus(CpuClockMeasurementPacket& packet, uint32 counterMsr)
    {
        LARGE_INTEGER qpcFrequency = { 0 };
        KeQueryPerformanceCounter(&qpcFrequency);

        if (qpcFrequency.QuadPart <= 0)
        {
            return STATUS_NOT_SUPPORTED;
        }

        auto duration = packet.DurationMicroseconds;

        if (duration < MinimumAmdBusCalibrationMicroseconds)
        {
            duration = MinimumAmdBusCalibrationMicroseconds;
        }
        else if (duration > MaximumAmdBusCalibrationMicroseconds)
        {
            duration = MaximumAmdBusCalibrationMicroseconds;
        }

        const auto frequency = static_cast<uint64>(qpcFrequency.QuadPart);
        const auto interval  = (frequency * duration + MicrosecondsPerSecond - 1) / MicrosecondsPerSecond;

        packet.ElapsedNanoseconds = 0;
        auto status = ReadMsrUnsafe(MsrAmdCofVidStatus, packet.ReferenceStart);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Bracket each counter read with QPC to align the wall time with the sampled cycle delta.
        packet.TimestampStart = __rdtsc();

        const auto startBefore = static_cast<uint64>(KeQueryPerformanceCounter(nullptr).QuadPart);
        status = ReadMsrUnsafe(counterMsr, packet.CounterStart);
        const auto startAfter = static_cast<uint64>(KeQueryPerformanceCounter(nullptr).QuadPart);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Keep the target processor active while QPC advances.
        while (static_cast<uint64>(KeQueryPerformanceCounter(nullptr).QuadPart) - startAfter < interval)
        {
            YieldProcessor();
        }

        const auto endBefore = static_cast<uint64>(KeQueryPerformanceCounter(nullptr).QuadPart);
        status = ReadMsrUnsafe(counterMsr, packet.CounterEnd);
        const auto endAfter = static_cast<uint64>(KeQueryPerformanceCounter(nullptr).QuadPart);

        packet.TimestampEnd = __rdtsc();

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = ReadMsrUnsafe(MsrAmdCofVidStatus, packet.ReferenceEnd);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto startWidth = startAfter - startBefore;
        const auto endWidth   = endAfter - endBefore;
        const auto elapsed    = (endBefore + endWidth / 2) - (startBefore + startWidth / 2);

        // Reject delayed endpoints and samples whose COFVID frequency fields changed.
        if (startWidth > interval / 100 || endWidth > interval / 100
         || elapsed < interval || elapsed > interval + interval / 20
         || ((packet.ReferenceStart ^ packet.ReferenceEnd) & AmdLegacyCofVidFrequencyMask) != 0
         || packet.CounterEnd == packet.CounterStart
         || ((counterMsr == MsrIa32Aperf || counterMsr == MsrAmdAperfReadOnly) && packet.CounterEnd < packet.CounterStart))
        {
            return STATUS_RETRY;
        }

        packet.ElapsedNanoseconds = (elapsed * NanosecondsPerSecond) / frequency;

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Samples legacy AMD cycles using APERF or a reserved hardware counter.
    /// </summary>
    /// <param name="packet">Identifies the sampling processor and receives the measurement.</param>
    /// <returns>The status of the sample or of restoring the hardware counter.</returns>
    NTSTATUS MeasureAmdLegacyBus(CpuClockMeasurementPacket& packet)
    {
        int cpuid[CpuidRegisterCount] = {};
        ExecuteCpuid(CpuidFeatureLeaf, 0, cpuid);

        const auto signature = static_cast<uint32>(cpuid[CpuidEaxIndex]);

        const auto family = CpuidExtendedFamilyEncoding
                          + ((signature >> CpuidSignatureExtendedFamilyShift) & CpuidSignatureExtendedFamilyMask);

        bool useAperf = packet.DurationMicroseconds >= MinimumAmdAperfCalibrationMicroseconds;

        // Family 10h calibration uses APERF only with the core TSC reference selected.
        if (useAperf && family == 0x10)
        {
            uint64 hardwareConfiguration = 0;

            useAperf = NT_SUCCESS(ReadMsrUnsafe(MsrAmdHardwareConfiguration, hardwareConfiguration))
                    && (hardwareConfiguration & AmdLegacyTscFrequencySelectMask) != 0;
        }

        ExecuteCpuid(CpuidMaximumExtendedLeaf, 0, cpuid);

        // Check for the extended CPUID leaf that advertises AMD's read-only APERF alias.
        if (useAperf && static_cast<uint32>(cpuid[CpuidEaxIndex]) >= AmdLegacyAdvancedPowerManagementLeaf)
        {
            ExecuteCpuid(AmdLegacyAdvancedPowerManagementLeaf, 0, cpuid);

            if ((static_cast<uint32>(cpuid[CpuidEdxIndex]) & AmdLegacyAperfReadOnlyCpuidMask) != 0)
            {
                const auto aperfStatus = SampleAmdLegacyBus(packet, MsrAmdAperfReadOnly);

                if (NT_SUCCESS(aperfStatus))
                {
                    return aperfStatus;
                }
            }
        }

        // Try the standard APERF register if the target CPU's read policy permits it.
        if (useAperf && CpuAccessPolicy::IsMsrReadAllowed(packet.Target, MsrIa32Aperf))
        {
            const auto aperfStatus = SampleAmdLegacyBus(packet, MsrIa32Aperf);

            if (NT_SUCCESS(aperfStatus))
            {
                return aperfStatus;
            }
        }

        uint32 eventMsr     = 0;
        uint32 counterMsr   = 0;
        uint64 savedCounter = 0;

        RTL_OSVERSIONINFOW version = { 0 };
        version.dwOSVersionInfoSize = sizeof(version);
        auto status = RtlGetVersion(&version);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const bool supportsSingleCounter = version.dwMajorVersion > Windows10MajorVersion
                                        || (version.dwMajorVersion == Windows10MajorVersion
                                         && version.dwBuildNumber >= Windows10CounterReservationBuild);

        HardwareCounterReservation reservation;

        // Older Windows builds reserve the entire PMU for this sample.
        if (!supportsSingleCounter)
        {
            status = reservation.ReserveAll();

            if (!NT_SUCCESS(status))
            {
                return status;
            }
        }

        // Select an unconfigured counter that the HAL can reserve for the sampling processor.
        for (uint32 index = 0; index < AmdLegacyCalibrationCounterCount; ++index)
        {
            if (supportsSingleCounter && !NT_SUCCESS(reservation.Reserve(packet.Target, index)))
            {
                continue;
            }

            uint64 eventSelect = 0;
            status = ReadMsrUnsafe(MsrAmdPerformanceControl0 + index, eventSelect);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (eventSelect == 0)
            {
                eventMsr   = MsrAmdPerformanceControl0 + index;
                counterMsr = MsrAmdPerformanceCounter0 + index;
                break;
            }

            if (supportsSingleCounter)
            {
                reservation.Release();
            }
        }

        if (eventMsr == 0)
        {
            return STATUS_DEVICE_BUSY;
        }

        // Save the counter value used to restore this slot after calibration.
        status = ReadMsrUnsafe(counterMsr, savedCounter);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Recheck the event selector to confirm that the selected slot is still idle.
        uint64 currentEvent = 0;
        status = ReadMsrUnsafe(eventMsr, currentEvent);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (currentEvent != 0)
        {
            return STATUS_DEVICE_BUSY;
        }

        // Reset the hardware count for the calibration event.
        status = WriteMsrUnsafe(counterMsr, 0);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Count non-halted core cycles on the cleared counter.
        status = WriteMsrUnsafe(eventMsr, AmdNonHaltedCyclesEventSelect);
        const bool eventEnabled = NT_SUCCESS(status);

        if (eventEnabled)
        {
            status = SampleAmdLegacyBus(packet, counterMsr);
        }

        // Verify that the selector still holds the expected event state for this reservation.
        const auto eventStatus = ReadMsrUnsafe(eventMsr, currentEvent);

        if (!NT_SUCCESS(eventStatus))
        {
            return eventStatus;
        }

        if (currentEvent != (eventEnabled ? AmdNonHaltedCyclesEventSelect : 0))
        {
            return STATUS_DEVICE_BUSY;
        }

        if (eventEnabled)
        {
            // Stop the calibration event so the saved counter can be restored while it is disabled.
            const auto disableStatus = WriteMsrUnsafe(eventMsr, 0);

            if (!NT_SUCCESS(disableStatus))
            {
                return disableStatus;
            }
        }

        const auto counterStatus = WriteMsrUnsafe(counterMsr, savedCounter);

        return NT_SUCCESS(counterStatus) ? status : counterStatus;
    }

    /// <summary>
    /// Pins execution to a validated logical processor and reads one model-specific register.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadMsrOnTarget(const CpuLogicalProcessorTarget& target, uint32 msr, uint64& value)
    {
        // Check the processor group and index used to set affinity.
        auto status = ValidateTarget(target);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Select the requested logical processor for this read. The guard restores the prior affinity.
        ProcessorAffinityGuard guard(target);

        // Read the register with fault handling on the selected processor.
        return ReadMsrUnsafe(msr, value);
    }

    /// <summary>
    /// Pins execution to a validated logical processor and writes one policy-approved model-specific register.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WriteMsrOnTarget(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value)
    {
        // Check the processor group and index used to set affinity.
        auto status = ValidateTarget(target);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Select the requested logical processor for this write. The guard restores the prior affinity.
        ProcessorAffinityGuard guard(target);

        // Write the register with fault handling on the selected processor.
        return WriteMsrUnsafe(msr, value);
    }

    /// <summary>
    /// Performs the clamp timeout operation for the native driver.
    /// </summary>
    /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
    /// <returns>The value produced by clamp timeout.</returns>
    uint32 ClampTimeout(uint32 timeoutMicroseconds)
    {
        // Zero means "use the safe default" rather than "do not wait"; cap user-supplied values for IRP responsiveness.
        if (timeoutMicroseconds == 0)
        {
            return DefaultTimeoutMicroseconds;
        }

        return timeoutMicroseconds > MaximumTimeoutMicroseconds ? MaximumTimeoutMicroseconds : timeoutMicroseconds;
    }

    /// <summary>
    /// Polls an MSR on one logical processor until its busy bit reaches the requested state.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="busyMask">The busy mask used by the operation.</param>
    /// <param name="busy">The busy used by the operation.</param>
    /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WaitForMsrBusyBit(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 busyMask, bool busy, uint32 timeoutMicroseconds, uint64& value)
    {
        const auto timeout = ClampTimeout(timeoutMicroseconds);

        // Return the last complete register snapshot so callers can decode completion fields without an extra MSR read.
        for (uint32 elapsed = 0; elapsed < timeout; elapsed += 10)
        {
            // Read the mailbox MSR on the target CPU and inspect its hardware-owned busy bit.
            auto status = ReadMsrOnTarget(target, msr, value);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (((value & busyMask) != 0) == busy)
            {
                return STATUS_SUCCESS;
            }

            // Keep the short polling interval below scheduler granularity without yielding to another transaction.
            KeStallExecutionProcessor(10);
        }

        return STATUS_IO_TIMEOUT;
    }

    /// <summary>
    /// Scans PCI configuration space for the indexed host bridge belonging to the requested vendor.
    /// </summary>
    /// <param name="vendorID">The vendor ID used by the operation.</param>
    /// <param name="index">The zero-based index of the target entry.</param>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS FindHostBridge(uint16 vendorID, uint32 index, uint32& pciAddress)
    {
        uint32 currentIndex = 0;

        // Index matching supports multi-socket systems where each package exposes a separate host bridge.
        for (uint32 bus = 0; bus <= 255; ++bus)
        {
            // Scan every PCI device and function for the requested AMD host-bridge occurrence.
            for (uint32 device = 0; device < DeviceCount; ++device)
            {
                // Inspect each function belonging to the current PCI device number.
                for (uint32 function = 0; function < FunctionCount; ++function)
                {
                    const auto address       = PciBusDevFunc(bus, device, function);
                    uint16     currentVendor = 0xFFFF;

                    // Probe the standard PCI vendor register; nonexistent functions return an invalid vendor value.
                    if (!NT_SUCCESS(Device::ReadPciConfigUInt16(address, VendorIDOffset, currentVendor)) || currentVendor != vendorID)
                    {
                        continue;
                    }

                    uint32 classRegister = 0;

                    // Read the PCI class tuple to distinguish host bridges from other functions of the same vendor.
                    if (!NT_SUCCESS(Device::ReadPciConfigUInt32(address, PciClassCodeOffset, classRegister)))
                    {
                        continue;
                    }

                    const auto baseClass = static_cast<uint8>((classRegister >> 24) & 0xFF);
                    const auto subClass  = static_cast<uint8>((classRegister >> 16) & 0xFF);

                    if (baseClass != PciHostBridgeBaseClass || subClass != PciHostBridgeSubClass)
                    {
                        continue;
                    }

                    if (currentIndex++ == index)
                    {
                        pciAddress = address;

                        return STATUS_SUCCESS;
                    }
                }
            }
        }

        return STATUS_NOT_FOUND;
    }

    /// <summary>
    /// Reads or writes one AMD SMN register through a locked PCI index/data transaction.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="smnRegister">The SMN register used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AccessAmdSmnRawLocked(uint32 pciAddress, uint32 smnRegister, bool write, uint32& value)
    {
        // Program the SMN index register; the outer CPU mutex prevents another request from replacing the selection.
        auto status = Device::WritePciConfigUInt32(pciAddress, AmdSmnAddressOffset, smnRegister);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Transfer the value through the paired SMN data register after the requested address has been latched.
        return write
             ? Device::WritePciConfigUInt32(pciAddress, AmdSmnDataOffset, value)
             : Device::ReadPciConfigUInt32 (pciAddress, AmdSmnDataOffset, value);
    }

    /// <summary>
    /// Reads or writes one SMU mailbox register through the locked AMD PMT PCI aperture.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="mailboxRegister">The mailbox register used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AccessAmdPmtMailboxRegisterLocked(uint32 pciAddress, uint32 mailboxRegister, bool write, uint32& value)
    {
        // Select the SMU mailbox register through the PMT indirect-address PCI register.
        auto status = Device::WritePciConfigUInt32(pciAddress, AmdPmtMailboxAddressOffset, mailboxRegister);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Give the chipset time to latch the indirect register address before accessing the data window.
        KeStallExecutionProcessor(10);

        // Read or write the selected mailbox register through the PMT data window.
        status = write
               ? Device::WritePciConfigUInt32(pciAddress, AmdPmtMailboxDataOffset, value)
               : Device::ReadPciConfigUInt32 (pciAddress, AmdPmtMailboxDataOffset, value);

        if (write && NT_SUCCESS(status))
        {
            // Give the mailbox time to latch written data before a caller starts the next transaction.
            KeStallExecutionProcessor(10);
        }

        return status;
    }

    /// <summary>
    /// Suspends the current kernel thread for a mailbox-scale delay expressed in microseconds.
    /// </summary>
    /// <param name="microseconds">The microseconds used by the operation.</param>
    void DelayExecutionMicroseconds(uint32 microseconds)
    {
        // A negative 100-nanosecond interval is relative time in the NT scheduler API.
        LARGE_INTEGER interval = { 0 };
        interval.QuadPart      = -10ll * microseconds;

        // Yield the system thread while firmware processes a millisecond-scale mailbox operation.
        KeDelayExecutionThread(KernelMode, FALSE, &interval);
    }

    /// <summary>
    /// Executes a complete AMD SMU firmware command through the locked PMT mailbox register sequence.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="messageRegister">The message register used by the operation.</param>
    /// <param name="responseRegister">The response register used by the operation.</param>
    /// <param name="argumentRegisters">The argument registers used by the operation.</param>
    /// <param name="message">The message used by the operation.</param>
    /// <param name="arguments">The arguments used by the operation.</param>
    /// <param name="response">The response used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ExecuteAmdSmuMailboxCommandLocked(
        uint32 pciAddress,
        uint32 messageRegister,
        uint32 responseRegister,
        const uint32 argumentRegisters[AmdSmuMailboxArgumentRegisterCount],
        uint32 message,
        uint32 arguments[AmdSmuMailboxArgumentRegisterCount],
        uint32& response)
    {
        response = 0;

        // Do not overwrite an active command: a nonzero response marks the previous transaction as complete.
        for (uint32 poll = 0; poll < AmdPmtMailboxPollCount; ++poll)
        {
            // Select and read the response register through the PMT PCI index/data window.
            auto status = AccessAmdPmtMailboxRegisterLocked(pciAddress, responseRegister, false, response);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (response != 0)
            {
                break;
            }

            DelayExecutionMicroseconds(AmdPmtMailboxDelayMicroseconds);
        }

        // Clearing response arms the mailbox; arguments must be published before the message register triggers
        // execution.
        uint32 zero   = 0;

        // Select the response register and write zero through the PMT data window to arm the mailbox.
        auto   status = AccessAmdPmtMailboxRegisterLocked(pciAddress, responseRegister, true, zero);

        for (uint32 index = 0; NT_SUCCESS(status) && index < AmdSmuMailboxArgumentRegisterCount; ++index)
        {
            uint32 value = arguments[index];

            // Select and publish this argument dword through the PMT PCI index/data window.
            status = AccessAmdPmtMailboxRegisterLocked(pciAddress, argumentRegisters[index], true, value);
        }

        if (NT_SUCCESS(status))
        {
            uint32 value = message;

            // Write the message register last; this triggers firmware processing of the prepared PMT command.
            status = AccessAmdPmtMailboxRegisterLocked(pciAddress, messageRegister, true, value);
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // A new nonzero response is the firmware completion handshake for the command just submitted.
        status = STATUS_IO_TIMEOUT;

        // Poll the PMT response register until firmware acknowledges the submitted command.
        for (uint32 poll = 0; poll < AmdPmtMailboxPollCount; ++poll)
        {
            response        = 0;

            // Re-read the PMT response register until firmware publishes a nonzero completion value.
            auto readStatus = AccessAmdPmtMailboxRegisterLocked(pciAddress, responseRegister, false, response);

            if (!NT_SUCCESS(readStatus))
            {
                return readStatus;
            }

            if (response != 0)
            {
                status = STATUS_SUCCESS;
                break;
            }

            DelayExecutionMicroseconds(AmdPmtMailboxDelayMicroseconds);
        }

        // Firmware may replace argument registers with result values, so read the complete shared argument window only
        // after completion.
        for (uint32 index = 0; NT_SUCCESS(status) && index < AmdSmuMailboxArgumentRegisterCount; ++index)
        {
            // Select and read this returned argument dword through the PMT PCI index/data window.
            status = AccessAmdPmtMailboxRegisterLocked(pciAddress, argumentRegisters[index], false, arguments[index]);
        }

        return status;
    }

    /// <summary>
    /// Reads the reported temperature register through the legacy AMD Family 15h PCI index/data interface.
    /// </summary>
    /// <param name="valueRegister">The value register used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadAmdFamily15TemperatureRegister(uint32 valueRegister, uint32& value)
    {
        // This legacy indirect register exists only on the documented Family 15h model ranges.
        uint32 family = 0;
        uint32 model  = 0;

        if (!TryGetAmdFamilyModel(family, model)
         || !IsAmdFamily15IndirectTemperatureModel(family, model))
        {
            return STATUS_NOT_SUPPORTED;
        }

        const auto pciAddress = PciBusDevFunc(0, 0, 0);
        uint16 vendor         = 0;

        // Verify that the legacy indirect register pair belongs to AMD before writing its selector.
        auto status = Device::ReadPciConfigUInt16(pciAddress, VendorIDOffset, vendor);

        if (!NT_SUCCESS(status) || vendor != AmdVendorID)
        {
            return NT_SUCCESS(status) ? STATUS_NOT_SUPPORTED : status;
        }

        CpuAccessGuard guard;

        if (!NT_SUCCESS(guard.Status()))
        {
            return guard.Status();
        }

        // Program the legacy indirect selector with the validated Family 15h temperature register.
        status = Device::WritePciConfigUInt32(pciAddress, AmdFamily15TemperatureAddressOffset, valueRegister);

        // Read the selected temperature register through the paired legacy data aperture.
        return NT_SUCCESS(status)
             ? Device::ReadPciConfigUInt32(pciAddress, AmdFamily15TemperatureDataOffset, value)
             : status;
    }

    /// <summary>
    /// Discovers an AMD host bridge and performs an allowlisted SMN read or read-modify-write transaction.
    /// </summary>
    /// <param name="hostBridgeIndex">The host bridge index used by the operation.</param>
    /// <param name="smnRegister">The SMN register used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AccessAmdSmn(uint32 hostBridgeIndex, uint32 smnRegister, bool write, uint32& value)
    {
        // Family 15h temperature is exposed through a predecessor interface rather than the normal SMN pair.
        if (smnRegister == AmdFamily15ReportedTemperatureRegister)
        {
            if (write || hostBridgeIndex != 0 || !CpuAccessPolicy::IsAmdSmnReadAllowed(smnRegister))
            {
                return STATUS_ACCESS_DENIED;
            }

            // Route the legacy temperature register through its dedicated indirect PCI interface.
            return ReadAmdFamily15TemperatureRegister(smnRegister, value);
        }

        // Legacy AMD host bridges do not expose the Zen SMN index and data registers.
        uint32 family = 0;
        uint32 model  = 0;

        if (!TryGetAmdFamilyModel(family, model) || !IsAmdZenSmnFamily(family))
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Validate the write request.
        if (write && !CpuAccessPolicy::IsAmdSmnWriteRequestAllowed(smnRegister, value))
        {
            return STATUS_ACCESS_DENIED;
        }

        uint32 pciAddress = 0;
        // Discover the requested AMD host bridge before using its SMN index/data register pair.
        auto   status     = FindHostBridge(AmdVendorID, hostBridgeIndex, pciAddress);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        CpuAccessGuard guard;

        if (!NT_SUCCESS(guard.Status()))
        {
            return guard.Status();
        }

        if (!write)
        {
            // Read the allowlisted SMN register through the serialized indirect PCI pair.
            return CpuAccessPolicy::IsAmdSmnReadAllowed(smnRegister)
                 ? AccessAmdSmnRawLocked(pciAddress, smnRegister, false, value)
                 : STATUS_ACCESS_DENIED;
        }

        uint32 currentValue = 0;

        // Read the permitted initialization register.
        status = AccessAmdSmnRawLocked(pciAddress, smnRegister, false, currentValue);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (!CpuAccessPolicy::IsAmdSmnWriteChangeAllowed(currentValue, value))
        {
            return STATUS_ACCESS_DENIED;
        }

        // Commit the policy-approved value through the same locked SMN transaction.
        return AccessAmdSmnRawLocked(pciAddress, smnRegister, true, value);
    }

    /// <summary>
    /// Defines the fixed ACPI provider signature value used by the native driver.
    /// </summary>
    constexpr uint32 AcpiProviderSignature           = 0x49504341; // ACPI

    /// <summary>
    /// Defines the fixed pcct table signature value used by the native driver.
    /// </summary>
    constexpr uint32 PcctTableSignature              = 0x54434350; // PCCT

    /// <summary>
    /// Defines the fixed dmar table signature value used by the native driver.
    /// </summary>
    constexpr uint32 DmarTableSignature              = 0x52414D44; // DMAR

    /// <summary>
    /// Defines the fixed ACPI table header length value used by the native driver.
    /// </summary>
    constexpr uint32 AcpiTableHeaderLength           = 36;

    /// <summary>
    /// Defines the fixed ACPI table signature offset value used by the native driver.
    /// </summary>
    constexpr uint32 AcpiTableSignatureOffset        = 0;

    /// <summary>
    /// Defines the fixed ACPI table length offset value used by the native driver.
    /// </summary>
    constexpr uint32 AcpiTableLengthOffset           = 4;

    /// <summary>
    /// Defines the fixed pcct subspace offset value used by the native driver.
    /// </summary>
    constexpr uint32 PcctSubspaceOffset              = 48;

    /// <summary>
    /// Defines the fixed dmar structure offset value used by the native driver.
    /// </summary>
    constexpr uint32 DmarStructureOffset             = 48;

    /// <summary>
    /// Defines the fixed maximum block read length value used by the native driver.
    /// </summary>
    constexpr uint32 MaximumBlockReadLength          = 0x4000;

    /// <summary>
    /// Defines the fixed tpmi extended capability start value used by the native driver.
    /// </summary>
    constexpr uint32 TpmiExtendedCapabilityStart     = 0x100;

    /// <summary>
    /// Defines the fixed tpmi extended capability end value used by the native driver.
    /// </summary>
    constexpr uint32 TpmiExtendedCapabilityEnd       = 0x1000;

    /// <summary>
    /// Defines the fixed tpmi extended capability ID value used by the native driver.
    /// </summary>
    constexpr uint16 TpmiExtendedCapabilityID        = 0x000B;

    /// <summary>
    /// Defines the fixed tpmi dvsec ID value used by the native driver.
    /// </summary>
    constexpr uint16 TpmiDvsecID                     = 0x0042;

    /// <summary>
    /// Defines the fixed tpmi plr entry type value used by the native driver.
    /// </summary>
    constexpr uint8  TpmiPlrEntryType                = 0x0C;

    /// <summary>
    /// Defines the fixed tpmi entry header length value used by the native driver.
    /// </summary>
    constexpr uint32 TpmiEntryHeaderLength           = 6;

    /// <summary>
    /// Defines the fixed tpmi entry block offset value used by the native driver.
    /// </summary>
    constexpr uint32 TpmiEntryBlockOffset            = 4;

    /// <summary>
    /// Defines the fixed tpmi control offset value used by the native driver.
    /// </summary>
    constexpr uint32 TpmiControlOffset               = 0x08;

    /// <summary>
    /// Defines the fixed tpmi value0 offset value used by the native driver.
    /// </summary>
    constexpr uint32 TpmiValue0Offset                = 0x10;

    /// <summary>
    /// Defines the fixed tpmi value1 offset value used by the native driver.
    /// </summary>
    constexpr uint32 TpmiValue1Offset                = 0x18;

    /// <summary>
    /// Defines the fixed tpmi busy mask value used by the native driver.
    /// </summary>
    constexpr uint64 TpmiBusyMask                    = 0x8000000000000000ull;

    /// <summary>
    /// Defines the fixed PCI command register offset value used by the native driver.
    /// </summary>
    constexpr uint8  PciCommandRegisterOffset        = 0x04;

    /// <summary>
    /// Defines the fixed PCI command memory space enable value used by the native driver.
    /// </summary>
    constexpr uint16 PciCommandMemorySpaceEnable     = 0x0002;

    /// <summary>
    /// Defines the fixed Intel MCHBAR mailbox data offset value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarMailboxDataOffset    = 0x5DA0;

    /// <summary>
    /// Defines the fixed Intel MCHBAR mailbox command offset value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarMailboxCommandOffset = 0x5DA4;

    /// <summary>
    /// Defines the fixed Intel dmr mailbox data offset value used by the native driver.
    /// </summary>
    constexpr uint32 IntelDmrMailboxDataOffset       = 0x1A8;

    /// <summary>
    /// Defines the fixed Intel dmr mailbox command offset value used by the native driver.
    /// </summary>
    constexpr uint32 IntelDmrMailboxCommandOffset    = 0x1AC;

    /// <summary>
    /// Defines the fixed CPU pool tag value used by the native driver.
    /// </summary>
    constexpr uint32 CpuPoolTag                      = 0x41555043; // CPUA

    /// <summary>
    /// Stores the shared aux klib available state used by the native driver.
    /// </summary>
    bool g_AuxKlibAvailable = false;

    /// <summary>
    /// Adds overflows.
    /// </summary>
    /// <param name="left">The left used by the operation.</param>
    /// <param name="right">The right used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool AddOverflows(uint64 left, uint64 right)
    {
        return left + right < left;
    }

    /// <summary>
    /// Determines whether a proposed physical device mapping overlaps kernel-reported system RAM.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool OverlapsSystemMemory(uint64 address, uint32 length)
    {
        // Hardware MMIO helpers must never map ordinary RAM, which could bypass memory ownership and page protections.
        const uint64 end = address + length;

        if (length == 0 || end < address)
        {
            return true;
        }

        // Ask the memory manager for every physical RAM range before allowing an MMIO mapping.
        auto ranges = MmGetPhysicalMemoryRanges();

        if (ranges == nullptr)
        {
            return true;
        }

        bool overlaps = false;

        // Compare the requested mapping with every physical RAM range reported by the kernel.
        for (PPHYSICAL_MEMORY_RANGE range = ranges; range->NumberOfBytes.QuadPart != 0; ++range)
        {
            const auto   rangeStart  = static_cast<uint64>(range->BaseAddress.QuadPart);
            const auto   rangeLength = static_cast<uint64>(range->NumberOfBytes.QuadPart);
            const uint64 rangeEnd    = rangeStart + rangeLength;

            if (rangeEnd < rangeStart || (address < rangeEnd && end > rangeStart))
            {
                overlaps = true;
                break;
            }
        }

        // Release the physical-memory range list allocated by the memory manager.
        ExFreePool(ranges);

        return overlaps;
    }

    /// <summary>
    /// Rejects system-RAM overlaps and address overflow, then maps and copies the requested device bytes uncached.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="output">The output used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadPhysicalBlock(uint64 address, uint32 length, void* output)
    {
        // Reject RAM and wrapped ranges before asking the memory manager to create a device mapping.
        if (output == nullptr || length == 0 || AddOverflows(address, length) || OverlapsSystemMemory(address, length))
        {
            return STATUS_ACCESS_DENIED;
        }

        PHYSICAL_ADDRESS physicalAddress = { 0 };
        physicalAddress.QuadPart         = static_cast<LONGLONG>(address);

        // Map the validated device range uncached so reads observe current firmware or MMIO state.
        auto mapping                     = MmMapIoSpace(physicalAddress, length, MmNonCached);

        if (mapping == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        // Copy the bytes exposed by the device mapping into the buffered IOCTL output.
        RtlCopyMemory(output, mapping, length);

        // Release the temporary device mapping after copying the requested bytes.
        MmUnmapIoSpace(mapping, length);

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Retrieves the AMD SMU mailbox layout associated with a supported PMT PCI device.
    /// </summary>
    /// <param name="deviceID">The device ID used by the operation.</param>
    /// <returns>The known mailbox layout, or <see langword="nullptr"/> when the device is unsupported.</returns>
    const AmdSmuMailboxLayout* FindAmdPmtMailboxLayout(uint16 deviceID)
    {
        for (uint32 index = 0; index < constArraySize(AmdPmtMailboxConfigurations); ++index)
        {
            const auto& configuration = AmdPmtMailboxConfigurations[index];

            if (configuration.DeviceID == deviceID
             && configuration.MailboxLayoutIndex < constArraySize(AmdSmuMailboxLayouts))
            {
                return &AmdSmuMailboxLayouts[configuration.MailboxLayoutIndex];
            }
        }

        return nullptr;
    }

    /// <summary>
    /// Performs the resolve AMD PMT table length operation for the native driver.
    /// </summary>
    /// <param name="tableVersion">The table version used by the operation.</param>
    /// <returns>The value produced by resolve AMD PMT table length.</returns>
    uint32 ResolveAmdPmtTableLength(uint32 tableVersion)
    {
        for (uint32 index = 0; index < constArraySize(AmdPmtVersionLengths); ++index)
        {
            if (AmdPmtVersionLengths[index].Version == tableVersion)
            {
                return AmdPmtVersionLengths[index].Length;
            }
        }

        return AmdPmtFallbackLength;
    }

    /// <summary>
    /// Maps and copies an AMD PMT table while handling firmware addresses that begin partway through a page.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="length">The number of bytes to process.</param>
    /// <param name="output">The output used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadAmdPmtPhysicalBlock(uint64 address, uint32 length, void* output)
    {
        // PMT may return an address in the middle of a page; map complete pages but copy only the requested table
        // bytes.
        constexpr uint64 PageMask = 0xFFFull;

        if (output == nullptr || address == 0 || length == 0 || length > AmdPmtMaximumLength || AddOverflows(address, length))
        {
            return STATUS_INVALID_PARAMETER;
        }

        // Reject a firmware-supplied telemetry range that overlaps physical system RAM.
        if (OverlapsSystemMemory(address, length))
        {
            return STATUS_ACCESS_DENIED;
        }

        const uint64 pageOffset = address & PageMask;
        const uint64 pageBase   = address - pageOffset;

        if (AddOverflows(pageOffset, length))
        {
            return STATUS_INTEGER_OVERFLOW;
        }

        const uint64 requiredLength = pageOffset + length;

        if (AddOverflows(requiredLength, PageMask))
        {
            return STATUS_INTEGER_OVERFLOW;
        }

        // Round the end upward with checked arithmetic before converting to the platform SIZE_T.
        const uint64 mappingLength64 = (requiredLength + PageMask) & ~PageMask;
        SIZE_T       mappingLength   = 0;

        if (pageBase > static_cast<uint64>(MAXLONGLONG)
         || mappingLength64 < requiredLength
         || !NT_SUCCESS(RtlULongLongToSIZET(mappingLength64, &mappingLength)))
        {
            return STATUS_INTEGER_OVERFLOW;
        }

        PHYSICAL_ADDRESS physicalAddress = { 0 };
        physicalAddress.QuadPart         = static_cast<LONGLONG>(pageBase);

        // Map the complete firmware-reported page range as uncached device memory with explicit protection.
        auto mapping = MmMapIoSpaceEx(physicalAddress, mappingLength, PAGE_READWRITE | PAGE_NOCACHE);

        if (mapping == nullptr)
        {
            // Fall back to the older WDK mapping API while preserving uncached MMIO semantics.
            mapping = MmMapIoSpace(physicalAddress, mappingLength, MmNonCached);
        }

        if (mapping == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        // Copy only the requested PMT table bytes, excluding any page-alignment prefix and suffix.
        RtlCopyMemory(output, static_cast<uint8*>(mapping) + static_cast<SIZE_T>(pageOffset), length);

        // Release every page covered by the temporary PMT mapping.
        MmUnmapIoSpace(mapping, mappingLength);

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Maps and reads one 32-bit non-RAM MMIO register.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadPhysicalUInt32(uint64 address, uint32& value)
    {
        if (AddOverflows(address, sizeof(uint32)) || OverlapsSystemMemory(address, sizeof(uint32)))
        {
            return STATUS_ACCESS_DENIED;
        }

        HAWKHardwareAccessPacket packet = {};
        packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
        packet.Operation = HAWKHardwareAccessOperation::Read;
        packet.Length    = sizeof(uint32);
        packet.Address   = address;

        const auto status = Device::AccessPhysicalMemory(packet);

        if (NT_SUCCESS(status))
        {
            value = static_cast<uint32>(packet.Value);
        }

        return status;
    }

    /// <summary>
    /// Maps and writes one 32-bit non-RAM MMIO register.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WritePhysicalUInt32(uint64 address, uint32 value)
    {
        if (AddOverflows(address, sizeof(uint32)) || OverlapsSystemMemory(address, sizeof(uint32)))
        {
            return STATUS_ACCESS_DENIED;
        }

        HAWKHardwareAccessPacket packet = {};
        packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
        packet.Operation = HAWKHardwareAccessOperation::Write;
        packet.Length    = sizeof(uint32);
        packet.Address   = address;
        packet.Value     = value;

        return Device::AccessPhysicalMemory(packet);
    }

    /// <summary>
    /// Maps and reads one 64-bit non-RAM MMIO register.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadPhysicalUInt64(uint64 address, uint64& value)
    {
        if (AddOverflows(address, sizeof(uint64)) || OverlapsSystemMemory(address, sizeof(uint64)))
        {
            return STATUS_ACCESS_DENIED;
        }

        HAWKHardwareAccessPacket packet = {};
        packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
        packet.Operation = HAWKHardwareAccessOperation::Read;
        packet.Length    = sizeof(uint64);
        packet.Address   = address;

        const auto status = Device::AccessPhysicalMemory(packet);

        if (NT_SUCCESS(status))
        {
            value = packet.Value;
        }

        return status;
    }

    /// <summary>
    /// Maps and writes one 64-bit non-RAM MMIO register.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WritePhysicalUInt64(uint64 address, uint64 value)
    {
        if (AddOverflows(address, sizeof(uint64)) || OverlapsSystemMemory(address, sizeof(uint64)))
        {
            return STATUS_ACCESS_DENIED;
        }

        HAWKHardwareAccessPacket packet = {};
        packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
        packet.Operation = HAWKHardwareAccessOperation::Write;
        packet.Length    = sizeof(uint64);
        packet.Address   = address;
        packet.Value     = value;

        return Device::AccessPhysicalMemory(packet);
    }

    /// <summary>
    /// Validates an enabled PCI memory BAR and resolves its 32-bit or 64-bit physical base address.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="barRegister">The BAR register used by the operation.</param>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadPciBarBase(uint32 pciAddress, uint8 barRegister, uint64& baseAddress)
    {
        // Accept only standard BAR slots and require memory decoding to be enabled before using the reported address.
        baseAddress = 0;

        if (barRegister < 0x10 || barRegister > 0x24 || (barRegister & 3) != 0)
        {
            return STATUS_INVALID_PARAMETER;
        }

        uint16 pciCommand = 0;

        // Read the PCI command register and require the device's MMIO decoder to be enabled.
        auto   status     = Device::ReadPciConfigUInt16(pciAddress, PciCommandRegisterOffset, pciCommand);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((pciCommand & PciCommandMemorySpaceEnable) == 0)
        {
            return STATUS_DEVICE_NOT_READY;
        }

        uint32 low = 0;

        // Read the low BAR dword, which contains the address and BAR type bits.
        status = Device::ReadPciConfigUInt32(pciAddress, barRegister, low);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (low == 0 || low == 0xFFFFFFFF || (low & 1) != 0)
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Decode 32-bit versus 64-bit memory BARs; I/O and reserved BAR encodings are intentionally rejected.
        const uint32 type    = (low >> 1) & 3;
        auto         address = static_cast<uint64>(low & 0xFFFFFFF0u);

        if (type == 2)
        {
            if (barRegister > 0x20)
            {
                return STATUS_INVALID_PARAMETER;
            }

            uint32 high = 0;

            // Read the adjacent high dword required by a 64-bit memory BAR.
            status = Device::ReadPciConfigUInt32(pciAddress, barRegister + 4, high);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            address |= static_cast<uint64>(high) << 32;
        }
        else if (type != 0)
        {
            return STATUS_NOT_SUPPORTED;
        }

        if (address == 0 || address == 0xFFFFFFFFFFFFFFF0ull)
        {
            return STATUS_NOT_SUPPORTED;
        }

        baseAddress = address;

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Checks whether a device identifier belongs to an Intel PCH thermal allowlist.
    /// </summary>
    /// <param name="deviceID">The Intel PCI device identifier.</param>
    /// <param name="allowedDeviceIDs">The allowed device identifiers.</param>
    /// <typeparam name="N">The number of allowed identifiers.</typeparam>
    /// <returns>Whether the identifier occurs in the allowlist.</returns>
    template <size_t N>
    bool IsIntelPchTemperatureDevice(uint16 deviceID, const uint16 (&allowedDeviceIDs)[N])
    {
        // Compare the PCI identifier with each allowed identifier for this register layout.
        for (const auto allowedDeviceID : allowedDeviceIDs)
        {
            if (deviceID == allowedDeviceID)
            {
                return true;
            }
        }

        return false;
    }

    /// <summary>
    /// Searches PCI bus zero for a supported Intel PCH temperature register layout.
    /// </summary>
    /// <returns>The first matching fixed PWRM function, the first matching thermal BAR function, or an empty location.</returns>
    IntelPchTemperatureLocation DiscoverIntelPchTemperatureLocation()
    {
        // The legacy IDs are thermal PCI functions also recognized by the Linux intel_pch_thermal driver.
        constexpr uint16 legacyIDs[] =
        {
            0x9C24, 0x8C24, 0x9CA4, 0x9D31, 0xA131, 0x9DF9,
            0xA379, 0x02F9, 0x06F9, 0xA1B1, 0x8D24,
        };

        // These LPC/eSPI generations expose a fixed PWRM temperature-status register.
        constexpr uint16 modernIDs[] =
        {
            0x4381, 0x4385, 0x4386, 0x4387, 0x4388, 0x4389, 0x438B, 0x438F,
            0x7A83, 0x7A84, 0x7A85, 0x7A86, 0x7A87, 0x7A88,
            0x7A04, 0x7A05, 0x7A06, 0x7A0C,
            0xAE0C, 0xAE0D, 0x7F0C, 0x7F0D, 0x7F12,
            0x5182, 0x519D, 0x7E02, 0xA807, 0x7702, 0x5481,
            0xE302, 0xE402,
        };

        IntelPchTemperatureLocation legacyLocation = {};

        // Visit every slot on bus zero until a fixed PWRM function is found.
        for (uint32 device = 0; device < DeviceCount; ++device)
        {
            // Inspect each function's PCI identity. Keep the first legacy match as a fallback.
            for (uint32 function = 0; function < FunctionCount; ++function)
            {
                const auto pciAddress = PciBusDevFunc(0, device, function);
                uint32     identity   = 0;

                if (!NT_SUCCESS(Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, identity))
                 || static_cast<uint16>(identity) != IntelVendorID)
                {
                    continue;
                }

                const auto deviceID = static_cast<uint16>(identity >> 16);

                if (IsIntelPchTemperatureDevice(deviceID, modernIDs))
                {
                    return { pciAddress, identity, IntelPchTemperatureRoute::FixedPwrm };
                }

                if (legacyLocation.Route == IntelPchTemperatureRoute::None && IsIntelPchTemperatureDevice(deviceID, legacyIDs))
                {
                    legacyLocation = { pciAddress, identity, IntelPchTemperatureRoute::ThermalBar };
                }
            }
        }

        return legacyLocation;
    }

    /// <summary>
    /// Checks the cached Intel PCH identity or performs discovery when a retry is due.
    /// </summary>
    /// <remarks>
    /// Requires the CPU access mutex. The cache is reset when the interrupt clocks indicate a resume.
    /// </remarks>
    /// <returns>The supported thermal function, or an empty location if none is available.</returns>
    IntelPchTemperatureLocation GetIntelPchTemperatureLocation()
    {
        uint64 qpc = 0;

        auto& cache = g_IntelPchTemperatureDiscovery;

        const auto interruptTime         = KeQueryInterruptTimePrecise(&qpc);
        const auto unbiasedInterruptTime = KeQueryUnbiasedInterruptTime();

        const auto elapsed               = interruptTime - cache.InterruptTime;
        const auto unbiasedElapsed       = unbiasedInterruptTime - cache.UnbiasedInterruptTime;

        // Allow for rounding in the coarse unbiased clock before treating the difference as sleep time.
        if (cache.InterruptTime != 0
         && (interruptTime < cache.InterruptTime
          || unbiasedInterruptTime < cache.UnbiasedInterruptTime
          || (elapsed > unbiasedElapsed && elapsed - unbiasedElapsed > 2ull * KeQueryTimeIncrement())))
        {
            cache.Location  = {};
            cache.RetryTime = 0;
        }

        cache.InterruptTime         = interruptTime;
        cache.UnbiasedInterruptTime = unbiasedInterruptTime;

        if (cache.Location.Route != IntelPchTemperatureRoute::None)
        {
            uint32 identity = 0;

            // Confirm the complete PCI identity before using a cached function for MMIO.
            if (NT_SUCCESS(Device::ReadPciConfigUInt32(cache.Location.PciAddress, VendorIDOffset, identity))
             && identity == cache.Location.Identity)
            {
                return cache.Location;
            }

            cache.Location = {};
        }

        if (unbiasedInterruptTime < cache.RetryTime)
        {
            return {};
        }

        cache.Location  = DiscoverIntelPchTemperatureLocation();

        cache.RetryTime = cache.Location.Route == IntelPchTemperatureRoute::None
                        ? KeQueryUnbiasedInterruptTime() + IntelPchTemperatureDiscoveryRetryInterval
                        : 0;

        return cache.Location;
    }

    /// <summary>
    /// Reads the temperature register of a recognized Intel PCH function.
    /// </summary>
    /// <param name="location">The PCI address and register layout of the thermal function.</param>
    /// <param name="raw">Receives the raw register value on success.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadIntelPchTemperature(const IntelPchTemperatureLocation& location, uint32& raw)
    {
        if (location.Route == IntelPchTemperatureRoute::FixedPwrm)
        {
            // Intel's fixed PWRM temperature-status register is read-only here.
            return ReadPhysicalUInt32(0xFE000000ull + 0x1560ull, raw);
        }

        // Resolve the thermal BAR on each sample so the address can change independently of PCI identity.
        uint64 base   = 0;
        auto   status = ReadPciBarBase(location.PciAddress, 0x10, base);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (AddOverflows(base, 0x08))
        {
            return STATUS_INTEGER_OVERFLOW;
        }

        uint8 enabled = 0;
        status = ReadPhysicalBlock(base + 0x08, sizeof(enabled), &enabled);

        if (!NT_SUCCESS(status) || (enabled & 1) == 0)
        {
            return NT_SUCCESS(status) ? STATUS_DEVICE_NOT_READY : status;
        }

        uint16 legacyRaw = 0;
        status = ReadPhysicalBlock(base, sizeof(legacyRaw), &legacyRaw);

        if (NT_SUCCESS(status))
        {
            raw = legacyRaw;
        }

        return status;
    }

    /// <summary>
    /// Verifies that a PCI function exists and belongs to AMD.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateAmdPciDevice(uint32 pciAddress)
    {
        uint16 vendor = 0;

        // Read the standard vendor field to prove that the selected PCI function belongs to AMD.
        auto   status = Device::ReadPciConfigUInt16(pciAddress, VendorIDOffset, vendor);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        return vendor == AmdVendorID ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Determines whether the AMD family15 power PCI config read allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdFamily15PowerPciConfigReadAllowed(const CpuAmdPciConfigPacket& packet)
    {
        if (packet.Width != sizeof(uint32)
         || packet.Device < 0x18
         || packet.Device > 0x1F)
        {
            return false;
        }

        if (packet.Function == 4)
        {
            return packet.Offset == 0x15C
                || packet.Offset == 0x1B8
                || packet.Offset == 0x1C0;
        }

        if (packet.Function == 5)
        {
            return packet.Offset == 0xE0
                || packet.Offset == 0xE8;
        }

        return false;
    }

    /// <summary>
    /// Determines whether the AMD memory reference clock PCI config read condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdMemoryReferenceClockPciConfigRead(const CpuAmdPciConfigPacket& packet)
    {
        return packet.Width == sizeof(uint32)
            && packet.Offset == AmdMemoryReferenceClockOffset;
    }

    /// <summary>
    /// Determines whether the AMD PCI config read allowed condition is satisfied.
    /// </summary>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdPciConfigReadAllowed(const CpuAmdPciConfigPacket& packet)
    {
        if (IsAmdMemoryReferenceClockPciConfigRead(packet))
        {
            return true;
        }

        if (packet.Width == sizeof(uint32)
         && packet.Device >= 0x18
         && packet.Device <= 0x1F
         && packet.Function == 3
         && (packet.Offset == 0xA4 || packet.Offset == 0xD4))
        {
            return true;
        }

        return IsAmdFamily15PowerPciConfigReadAllowed(packet);
    }

    /// <summary>
    /// Verifies that an allowlisted AMD PCI register belongs to the expected function and processor family.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateAmdPciConfigRead(uint32 pciAddress, const CpuAmdPciConfigPacket& packet)
    {
        // Validate the AMD target first; host-bridge and Family 15 power reads receive additional device checks below.
        auto status = ValidateAmdPciDevice(pciAddress);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (IsAmdMemoryReferenceClockPciConfigRead(packet))
        {
            uint32 classRegister = 0;

            // Confirm that the requested reference-clock register belongs to a host bridge.
            status = Device::ReadPciConfigUInt32(pciAddress, PciClassCodeOffset, classRegister);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            const auto baseClass = static_cast<uint8>((classRegister >> 24) & 0xFF);
            const auto subClass  = static_cast<uint8>((classRegister >> 16) & 0xFF);

            if (baseClass != PciHostBridgeBaseClass || subClass != PciHostBridgeSubClass)
            {
                return STATUS_NOT_SUPPORTED;
            }
        }

        if (IsAmdFamily15PowerPciConfigReadAllowed(packet))
        {
            uint32 vendorDevice = 0;

            // Read the device identity because Family 15h power registers exist only on two specific functions.
            status = Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, vendorDevice);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            const auto deviceID = static_cast<uint16>(vendorDevice >> 16);

            if ((packet.Function == 4 && deviceID != 0x1604)
             || (packet.Function == 5 && deviceID != 0x1605))
            {
                return STATUS_NOT_SUPPORTED;
            }
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Binds a PMT request to the live AMD host bridge and its immutable shared SMU mailbox layout.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="packet">The validated I/O control packet for the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateAmdPmtPacketConfiguration(uint32 pciAddress, const CpuAmdPmtReadPacket& packet)
    {
        // PMT mailbox registers are accepted only on an AMD host bridge with a known device-specific layout.
        auto status = ValidateAmdPciDevice(pciAddress);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint32 classRegister = 0;

        // Confirm that PMT is being accessed through an AMD host-bridge function.
        status = Device::ReadPciConfigUInt32(pciAddress, PciClassCodeOffset, classRegister);

        if (!NT_SUCCESS(status) || ((classRegister >> 24) & 0xFF) != 0x06 || ((classRegister >> 16) & 0xFF) != 0x00)
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint32 vendorDevice = 0;

        // Read the host-bridge device ID used to select the exact shared SMU mailbox layout.
        status = Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, vendorDevice);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto* mailboxLayout = FindAmdPmtMailboxLayout(static_cast<uint16>(vendorDevice >> 16));

        if (mailboxLayout == nullptr
         || mailboxLayout->MessageRegister  != packet.MessageRegister
         || mailboxLayout->ResponseRegister != packet.ResponseRegister)
        {
            return STATUS_ACCESS_DENIED;
        }

        for (uint32 index = 0; index < constArraySize(packet.ArgumentRegisters); ++index)
        {
            if (mailboxLayout->ArgumentRegisters[index] != packet.ArgumentRegisters[index])
            {
                return STATUS_ACCESS_DENIED;
            }
        }

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Verifies that a PCI function belongs to Intel and, when requested, is a host bridge.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="requireHostBridge">The require host bridge used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateIntelPciDevice(uint32 pciAddress, bool requireHostBridge)
    {
        uint16 vendor = 0;

        // Read the PCI vendor field before accepting the function as an Intel hardware target.
        auto   status = Device::ReadPciConfigUInt16(pciAddress, VendorIDOffset, vendor);

        if (!NT_SUCCESS(status) || vendor != IntelVendorID)
        {
            return STATUS_NOT_SUPPORTED;
        }

        if (!requireHostBridge)
        {
            return STATUS_SUCCESS;
        }

        uint32 classRegister = 0;

        // Read the PCI class tuple when the operation specifically requires an Intel host bridge.
        status = Device::ReadPciConfigUInt32(pciAddress, PciClassCodeOffset, classRegister);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        return ((classRegister >> 24) & 0xFF) == 0x06 && ((classRegister >> 16) & 0xFF) == 0x00
             ? STATUS_SUCCESS
             : STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Verifies that a PCI function is a supported Intel PCU mailbox device with the expected class tuple.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ValidateIntelPciMailboxDevice(uint32 pciAddress)
    {
        // Intel Speed Select mailboxes live only on the two allowlisted PCU configuration functions.
        uint32 vendorDevice = 0;

        // Read the combined vendor/device ID to identify a supported Intel PCU mailbox function.
        auto   status       = Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, vendorDevice);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto vendor = static_cast<uint16>(vendorDevice);
        const auto device = static_cast<uint16>(vendorDevice >> 16);

        // These are the Intel Speed Select PUNIT configuration-mailbox
        // functions. Device IDs are revision-independent by design.
        if (vendor != IntelVendorID
         || (device != IntelIceLakePcuCr1DeviceID
         && device != IntelXeonPcuCr1DeviceID))
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint32 classRegister = 0;

        // Verify that the identified PCU function is exposed as the expected system-peripheral class.
        status = Device::ReadPciConfigUInt32(pciAddress, PciClassCodeOffset, classRegister);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto baseClass = static_cast<uint8>(classRegister >> 24);
        const auto subClass  = static_cast<uint8>(classRegister >> 16);

        return baseClass == PciSystemPeripheralBaseClass
            && subClass  == PciSystemPeripheralOtherSubClass
             ? STATUS_SUCCESS
             : STATUS_NOT_SUPPORTED;
    }

    /// <summary>
    /// Reads and validates the enabled MCHBAR physical base from an Intel host bridge.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="barRegister">The BAR register used by the operation.</param>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ReadMchbarBase(uint32 pciAddress, uint8 barRegister, uint64& baseAddress)
    {
        // MCHBAR is valid only on an Intel host bridge and carries its enable bit in the low register.
        auto status = ValidateIntelPciDevice(pciAddress, true);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint32 low = 0;

        // Read the MCHBAR low dword, including its hardware enable flag.
        status = Device::ReadPciConfigUInt32(pciAddress, barRegister, low);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((low & 1) == 0)
        {
            return STATUS_DEVICE_NOT_READY;
        }

        auto value = static_cast<uint64>(low);

        // The modern 0x48 layout is 64-bit; older supported layouts fit entirely in the low dword.
        if (barRegister == 0x48)
        {
            uint32 high = 0;

            // Complete the physical MCHBAR address from the upper PCI configuration dword.
            status = Device::ReadPciConfigUInt32(pciAddress, barRegister + 4, high);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            value |= static_cast<uint64>(high) << 32;
        }

        // Clear enable and alignment flags to obtain the actual 32-KiB-aligned physical base.
        value &= ~0x7FFFull;

        if (value == 0)
        {
            return STATUS_NOT_SUPPORTED;
        }

        baseAddress = value;

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Retrieves an ACPI table from firmware and validates its returned signature and declared length.
    /// </summary>
    /// <param name="signature">The signature used by the operation.</param>
    /// <param name="table">The table used by the operation.</param>
    /// <param name="tableLength">The table length used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS LoadAcpiTable(uint32 signature, void*& table, uint32& tableLength)
    {
        // Query size first because firmware tables have variable length and AuxKlib owns the retrieval contract.
        table       = nullptr;
        tableLength = 0;

        if (!g_AuxKlibAvailable)
        {
            return STATUS_NOT_SUPPORTED;
        }

        ULONG requiredLength = 0;

        // Ask firmware for the exact ACPI table size without requesting table data yet.
        auto  status         = AuxKlibGetSystemFirmwareTable(AcpiProviderSignature, signature, nullptr, 0, &requiredLength);

        if (requiredLength < AcpiTableHeaderLength || (status != STATUS_BUFFER_TOO_SMALL && !NT_SUCCESS(status)))
        {
            return NT_SUCCESS(status) ? STATUS_NOT_FOUND : status;
        }

#pragma warning(push)
#pragma warning(disable: 4996)
        auto* buffer = ExAllocatePoolWithTag(NonPagedPoolNx, requiredLength, CpuPoolTag);
#pragma warning(pop)

        if (buffer == nullptr)
        {
            return STATUS_INSUFFICIENT_RESOURCES;
        }

        ULONG returnedLength = requiredLength;

        // Fetch the complete ACPI table from firmware using the exact size obtained by the preceding query.
        status = AuxKlibGetSystemFirmwareTable(AcpiProviderSignature, signature, buffer, requiredLength, &returnedLength);

        if (!NT_SUCCESS(status) || returnedLength < AcpiTableHeaderLength || returnedLength > requiredLength)
        {
            ExFreePoolWithTag(buffer, CpuPoolTag);

            return NT_SUCCESS(status) ? STATUS_DATA_ERROR : status;
        }

        uint32 returnedSignature = 0;
        uint32 declaredLength    = 0;

        auto bytes = static_cast<uint8*>(buffer);

        // Copy potentially unaligned ACPI header fields instead of dereferencing packed integer pointers.
        RtlCopyMemory(&returnedSignature, bytes + AcpiTableSignatureOffset, sizeof(returnedSignature));
        RtlCopyMemory(&declaredLength   , bytes + AcpiTableLengthOffset   , sizeof(declaredLength   ));

        if (returnedSignature != signature
         || declaredLength < AcpiTableHeaderLength
         || declaredLength > returnedLength)
        {
            ExFreePoolWithTag(buffer, CpuPoolTag);

            return STATUS_DATA_ERROR;
        }

        table       = buffer;
        tableLength = declaredLength;

        return STATUS_SUCCESS;
    }

    /// <summary>
    /// Parses the firmware PCCT and resolves the indexed generic communications subspace.
    /// </summary>
    /// <param name="subspaceIndex">The subspace index used by the operation.</param>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <param name="regionLength">The region length used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS FindPcctSubspace(uint32 subspaceIndex, uint64& baseAddress, uint64& regionLength)
    {
        // Load the PCCT table for the record walk, which checks each header and declared record length against the table size.
        void*  table       = nullptr;
        uint32 tableLength = 0;
        auto   status      = LoadAcpiTable(PcctTableSignature, table, tableLength);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = STATUS_NOT_FOUND;

        uint32 currentIndex = 0;
        uint32 offset       = PcctSubspaceOffset;

        auto bytes = static_cast<uint8*>(table);

        if (offset > tableLength)
        {
            ExFreePoolWithTag(table, CpuPoolTag);

            return STATUS_DATA_ERROR;
        }

        // Walk every variable-length PCCT subspace until the requested type-0 entry is found.
        while (offset < tableLength)
        {
            const uint32 remainingLength = tableLength - offset;

            if (remainingLength < 2)
            {
                status = STATUS_DATA_ERROR;
                break;
            }

            const uint8 type   = bytes[offset];
            const uint8 length = bytes[offset + 1];

            if (length < 2 || length > remainingLength)
            {
                status = STATUS_DATA_ERROR;
                break;
            }

            if (type == 0 && length >= 24)
            {
                // Type zero places the generic communications region base and length at fixed offsets.
                if (currentIndex++ == subspaceIndex)
                {
                    RtlCopyMemory(&baseAddress , bytes + offset +  8, sizeof(baseAddress ));
                    RtlCopyMemory(&regionLength, bytes + offset + 16, sizeof(regionLength));

                    status = baseAddress != 0 && regionLength != 0 ? STATUS_SUCCESS : STATUS_DATA_ERROR;
                    break;
                }
            }

            offset += length;
        }

        ExFreePoolWithTag(table, CpuPoolTag);

        return status;
    }

    /// <summary>
    /// Parses the firmware DMAR table and resolves the indexed remapping hardware definition register base.
    /// </summary>
    /// <param name="drhdIndex">The drhd index used by the operation.</param>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS FindDmarDrhd(uint32 drhdIndex, uint64& baseAddress)
    {
        // DMAR structures use 16-bit type and length fields and may contain unrelated entries between DRHD blocks.
        void*  table       = nullptr;
        uint32 tableLength = 0;
        auto   status      = LoadAcpiTable(DmarTableSignature, table, tableLength);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        status = STATUS_NOT_FOUND;

        uint32 currentIndex = 0;
        uint32 offset       = DmarStructureOffset;

        auto bytes = static_cast<uint8*>(table);

        if (offset > tableLength)
        {
            ExFreePoolWithTag(table, CpuPoolTag);

            return STATUS_DATA_ERROR;
        }

        // Walk every variable-length DMAR structure until the requested DRHD entry is found.
        while (offset < tableLength)
        {
            const uint32 remainingLength = tableLength - offset;

            if (remainingLength < 4)
            {
                status = STATUS_DATA_ERROR;
                break;
            }

            uint16 type   = 0;
            uint16 length = 0;

            RtlCopyMemory(&type  , bytes + offset    , sizeof(type  ));
            RtlCopyMemory(&length, bytes + offset + 2, sizeof(length));

            if (length < 4 || length > remainingLength)
            {
                status = STATUS_DATA_ERROR;
                break;
            }

            if (type == 0 && length >= 16 && currentIndex++ == drhdIndex)
            {
                // Extract the DRHD register base only after the remapping structure has passed its length checks.
                RtlCopyMemory(&baseAddress, bytes + offset + 8, sizeof(baseAddress));

                status = baseAddress != 0 ? STATUS_SUCCESS : STATUS_DATA_ERROR;
                break;
            }

            offset += length;
        }

        ExFreePoolWithTag(table, CpuPoolTag);

        return status;
    }

    /// <summary>
    /// Polls a physical MMIO mailbox command register until hardware clears its busy bit.
    /// </summary>
    /// <param name="commandAddress">The command address used by the operation.</param>
    /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
    /// <param name="statusValue">The status value used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WaitForPhysicalMailbox(uint64 commandAddress, uint32 timeoutMicroseconds, uint32& statusValue)
    {
        const auto timeout = ClampTimeout(timeoutMicroseconds);

        // Poll the command register itself; BUSY clearing makes all response fields in the same snapshot stable.
        for (uint32 elapsed = 0; elapsed < timeout; elapsed += 10)
        {
            // Map and read the mailbox command/status dword from its validated MMIO address.
            auto status = ReadPhysicalUInt32(commandAddress, statusValue);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if ((statusValue & IntelMailboxBusyMask) == 0)
            {
                return STATUS_SUCCESS;
            }

            KeStallExecutionProcessor(10);
        }

        return STATUS_IO_TIMEOUT;
    }

    /// <summary>
    /// Executes a complete command/data transaction through a physical MMIO mailbox.
    /// </summary>
    /// <param name="dataAddress">The data address used by the operation.</param>
    /// <param name="commandAddress">The command address used by the operation.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <param name="statusValue">The status value used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ExecutePhysicalMailbox(uint64 dataAddress, uint64 commandAddress, uint32 command, uint32 timeoutMicroseconds, bool write, uint32& data, uint32& statusValue)
    {
        // Poll the MMIO command register until any previous hardware transaction releases BUSY.
        auto status = WaitForPhysicalMailbox(commandAddress, timeoutMicroseconds, statusValue);

        if (NT_SUCCESS(status))
        {
            // Publish caller data, or zero for a read command, into the mailbox's MMIO data register.
            status = WritePhysicalUInt32(dataAddress, write ? data : 0);
        }

        if (NT_SUCCESS(status))
        {
            uint32 verify = 0;

            // The readback orders the data write before BUSY is asserted and detects an inaccessible mailbox window.
            status = ReadPhysicalUInt32(dataAddress, verify);

            if (NT_SUCCESS(status) && verify != (write ? data : 0))
            {
                status = STATUS_DATA_ERROR;
            }
        }

        if (NT_SUCCESS(status))
        {
            // Setting BUSY is the hardware doorbell; command bits are published in the same write.
            status = WritePhysicalUInt32(commandAddress, command | IntelMailboxBusyMask);
        }

        if (NT_SUCCESS(status))
        {
            // Poll the MMIO command register until firmware completes the submitted command.
            status = WaitForPhysicalMailbox(commandAddress, timeoutMicroseconds, statusValue);
        }

        if (NT_SUCCESS(status))
        {
            // Both read and write operations may return result data, so always copy the terminal data register.
            status = ReadPhysicalUInt32(dataAddress, data);
        }

        return status;
    }

    /// <summary>
    /// Polls a PCI configuration mailbox command register until hardware clears its busy bit.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="commandOffset">The command offset used by the operation.</param>
    /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
    /// <param name="statusValue">The status value used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS WaitForPciMailbox(uint32 pciAddress, uint16 commandOffset, uint32 timeoutMicroseconds, uint32& statusValue)
    {
        const auto timeout = ClampTimeout(timeoutMicroseconds);

        // PCI mailboxes expose their hardware-owned BUSY bit through the PCI configuration command register.
        for (uint32 elapsed = 0; elapsed < timeout; elapsed += 10)
        {
            // Read the current command/status dword directly from PCI configuration space.
            auto status = Device::ReadPciConfigUInt32(pciAddress, commandOffset, statusValue);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if ((statusValue & IntelMailboxBusyMask) == 0)
            {
                return STATUS_SUCCESS;
            }

            // Keep the short polling interval below scheduler granularity while the mailbox lock is held.
            // Keep the short polling interval without yielding the serialized mailbox transaction.
            KeStallExecutionProcessor(10);
        }

        return STATUS_IO_TIMEOUT;
    }

    /// <summary>
    /// Executes a complete command/data transaction through a PCI configuration mailbox.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="dataOffset">The data offset used by the operation.</param>
    /// <param name="commandOffset">The command offset used by the operation.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="data">The transfer data supplied to or returned by the operation.</param>
    /// <param name="statusValue">The status value used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ExecutePciMailbox(uint32 pciAddress, uint16 dataOffset, uint16 commandOffset, uint32 command, uint32 timeoutMicroseconds, bool write, uint32& data, uint32& statusValue)
    {
        // Poll the PCI command register before replacing any in-flight mailbox transaction.
        auto status = WaitForPciMailbox(pciAddress, commandOffset, timeoutMicroseconds, statusValue);

        if (NT_SUCCESS(status))
        {
            // Publish caller data, or zero for a read command, through the PCI mailbox data register.
            status = Device::WritePciConfigUInt32(pciAddress, dataOffset, write ? data : 0);
        }

        if (NT_SUCCESS(status))
        {
            uint32 verify = 0;

            // Readback flushes the posted PCI write before the command doorbell is issued.
            status = Device::ReadPciConfigUInt32(pciAddress, dataOffset, verify);

            if (NT_SUCCESS(status) && verify != (write ? data : 0))
            {
                status = STATUS_DATA_ERROR;
            }
        }

        if (NT_SUCCESS(status))
        {
            // Set BUSY together with the command to ring the PCI mailbox hardware doorbell.
            status = Device::WritePciConfigUInt32(pciAddress, commandOffset, command | IntelMailboxBusyMask);
        }

        if (NT_SUCCESS(status))
        {
            // Poll the command register until firmware clears BUSY for the submitted transaction.
            status = WaitForPciMailbox(pciAddress, commandOffset, timeoutMicroseconds, statusValue);
        }

        if (NT_SUCCESS(status))
        {
            // Read the terminal result value from the mailbox's PCI data register.
            status = Device::ReadPciConfigUInt32(pciAddress, dataOffset, data);
        }

        return status;
    }

    /// <summary>
    /// Walks Intel PCI DVSEC metadata and resolves the indexed TPMI power-limit reporting block.
    /// </summary>
    /// <param name="pciAddress">The PCI address used by the operation.</param>
    /// <param name="plrIndex">The plr index used by the operation.</param>
    /// <param name="plrBase">The plr base used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS FindTpmiPlrBase(uint32 pciAddress, uint8 plrIndex, uint64& plrBase)
    {
        // Walk the forward-linked PCI extended-capability list and reject cycles, regressions and unaligned links.
        uint32 capabilityOffset = TpmiExtendedCapabilityStart;

        // Follow the PCI extended-capability chain until the validated TPMI DVSEC is located.
        while (capabilityOffset >= TpmiExtendedCapabilityStart && capabilityOffset + 16 <= TpmiExtendedCapabilityEnd)
        {
            uint32 header = 0;

            // Read the current PCI extended-capability header and its forward-link pointer.
            auto   status = Device::ReadPciConfigUInt32(pciAddress, capabilityOffset, header);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if (static_cast<uint16>(header) == TpmiExtendedCapabilityID)
            {
                uint32 dvsecHeader = 0;

                // Read the DVSEC identity to distinguish Intel TPMI from other vendor-specific capabilities.
                status = Device::ReadPciConfigUInt32(pciAddress, capabilityOffset + 4, dvsecHeader);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                if (static_cast<uint16>(dvsecHeader) == TpmiDvsecID)
                {
                    // The DVSEC descriptor locates a typed entry table inside one of the device BARs.
                    uint32 descriptor0 = 0;
                    uint32 descriptor1 = 0;

                    // Read the TPMI descriptor containing entry count, stride, BAR index and table offset.
                    status = Device::ReadPciConfigUInt32(pciAddress, capabilityOffset + 8, descriptor0);

                    if (NT_SUCCESS(status))
                    {
                        // Read the second descriptor dword only after the first half was retrieved successfully.
                        status = Device::ReadPciConfigUInt32(pciAddress, capabilityOffset + 12, descriptor1);
                    }

                    if (!NT_SUCCESS(status))
                    {
                        return status;
                    }

                    const uint32 entryCount        = (descriptor0 >> 16) & 0xFF;
                    const uint32 entryStrideDwords = (descriptor0 >> 24) & 0xFF;
                    const uint32 barIndex          = descriptor1 & 7;
                    const uint32 tableOffset       = descriptor1 >> 3;

                    if (entryCount == 0 || entryStrideDwords < 2 || barIndex > 5)
                    {
                        return STATUS_DATA_ERROR;
                    }

                    const auto tableLength64 = static_cast<uint64>(entryCount) * entryStrideDwords * sizeof(uint32);

                    if (tableLength64 > MaximumBlockReadLength)
                    {
                        return STATUS_DATA_ERROR;
                    }

                    const auto tableLength = static_cast<uint32>(tableLength64);

                    uint64 barBase = 0;

                    // Resolve the physical MMIO base from the BAR selected by the TPMI descriptor.
                    status = ReadPciBarBase(pciAddress, static_cast<uint8>(0x10 + barIndex * 4), barBase);

                    if (!NT_SUCCESS(status) || AddOverflows(barBase, tableOffset))
                    {
                        return NT_SUCCESS(status) ? STATUS_INTEGER_OVERFLOW : status;
                    }

                    const uint32 entryStride  = entryStrideDwords * sizeof(uint32);
                    const uint64 tableAddress = barBase + tableOffset;
                    uint32       entryOffset  = 0;

                    status = STATUS_NOT_FOUND;

                    // Read only each fixed header while searching; the selected entry supplies its separate block
                    // offset.
                    for (uint32 i = 0; i < entryCount; ++i)
                    {
                        if (entryOffset > tableLength || tableLength - entryOffset < TpmiEntryHeaderLength
                         || AddOverflows(tableAddress, entryOffset))
                        {
                            status = STATUS_DATA_ERROR;
                            break;
                        }

                        uint8 entryHeader[TpmiEntryHeaderLength] = { 0 };

                        // Map and read only this TPMI entry header instead of exposing the entire device table.
                        status = ReadPhysicalBlock(tableAddress + entryOffset, sizeof(entryHeader), entryHeader);

                        if (!NT_SUCCESS(status))
                        {
                            break;
                        }

                        if (entryHeader[0] == TpmiPlrEntryType && plrIndex < entryHeader[1])
                        {
                            // Block offsets are encoded in KiB units relative to the table's BAR region.
                            const auto blockOffset     = static_cast<uint16>(entryHeader[TpmiEntryBlockOffset]) | static_cast<uint16>(entryHeader[TpmiEntryBlockOffset + 1] << 8);
                            const auto relativeAddress = static_cast<uint64>(tableOffset) + (static_cast<uint64>(blockOffset) << 10);

                            if (AddOverflows(barBase, relativeAddress))
                            {
                                status = STATUS_INTEGER_OVERFLOW;
                                break;
                            }

                            plrBase = barBase + relativeAddress;
                            status  = STATUS_SUCCESS;

                            break;
                        }

                        status = STATUS_NOT_FOUND;

                        if (i + 1 < entryCount)
                        {
                            if (entryStride > tableLength - entryOffset)
                            {
                                status = STATUS_DATA_ERROR;
                                break;
                            }

                            entryOffset += entryStride;
                        }
                    }

                    return status;
                }
            }

            // A zero next pointer terminates the standard PCI capability chain.
            const uint32 nextOffset = (header >> 20) & 0xFFF;

            if (nextOffset == 0)
            {
                break;
            }

            if ((nextOffset & 3) != 0 || nextOffset <= capabilityOffset || nextOffset >= TpmiExtendedCapabilityEnd)
            {
                return STATUS_DATA_ERROR;
            }

            capabilityOffset = nextOffset;
        }

        return STATUS_NOT_FOUND;
    }

    /// <summary>
    /// Executes and reads or clears one TPMI power-limit reporting entry through its MMIO block.
    /// </summary>
    /// <param name="baseAddress">The base address used by the operation.</param>
    /// <param name="plrIndex">The plr index used by the operation.</param>
    /// <param name="clear">The clear used by the operation.</param>
    /// <param name="timeoutMicroseconds">The timeout microseconds used by the operation.</param>
    /// <param name="value0">The value0 used by the operation.</param>
    /// <param name="value1">The value1 used by the operation.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS ExecuteTpmiPlr(uint64 baseAddress, uint8 plrIndex, bool clear, uint32 timeoutMicroseconds, uint64& value0, uint64& value1)
    {
        // Wait for prior ownership to clear before modifying the PLR value or control registers.
        const auto timeout = ClampTimeout(timeoutMicroseconds);
        uint64     control = 0;
        NTSTATUS   status  = STATUS_IO_TIMEOUT;

        // Poll until any prior TPMI PLR operation releases the busy bit.
        for (uint32 elapsed = 0; elapsed < timeout; elapsed += 10)
        {
            // Read the PLR control register directly from the resolved TPMI MMIO block.
            status = ReadPhysicalUInt64(baseAddress + TpmiControlOffset, control);

            if (!NT_SUCCESS(status) || (control & TpmiBusyMask) == 0)
            {
                break;
            }

            // Keep the short hardware polling interval while the serialized TPMI transaction remains active.
            KeStallExecutionProcessor(10);
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((control & TpmiBusyMask) != 0)
        {
            return STATUS_IO_TIMEOUT;
        }

        if (clear)
        {
            // Clearing is explicit data initialization followed by a control command; zeroing alone does not execute
            // it.
            // Clear the first PLR result register before issuing the clear command.
            status = WritePhysicalUInt64(baseAddress + TpmiValue0Offset, 0);

            if (NT_SUCCESS(status))
            {
                // Clear the second PLR result register only when the first MMIO write succeeded.
                status = WritePhysicalUInt64(baseAddress + TpmiValue1Offset, 0);
            }
        }

        if (NT_SUCCESS(status))
        {
            // BUSY acts as the PLR doorbell and carries both entry index and operation selector.
            control = TpmiBusyMask | (static_cast<uint64>(plrIndex) << 8) | (clear ? 1ull : 0ull);

            // Write the control value to TPMI MMIO to submit the selected PLR operation to hardware.
            status = WritePhysicalUInt64(baseAddress + TpmiControlOffset, control);
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Wait for the submitted operation's busy bit to clear within the requested timeout.
        status = STATUS_IO_TIMEOUT;

        // Poll until the newly submitted TPMI PLR operation clears its busy bit.
        for (uint32 elapsed = 0; elapsed < timeout; elapsed += 10)
        {
            // Re-read the PLR control register until hardware clears the command doorbell.
            status = ReadPhysicalUInt64(baseAddress + TpmiControlOffset, control);

            if (!NT_SUCCESS(status))
            {
                return status;
            }

            if ((control & TpmiBusyMask) == 0)
            {
                status = STATUS_SUCCESS;
                break;
            }

            // Delay the next MMIO status read without yielding the serialized hardware transaction.
            KeStallExecutionProcessor(10);
        }

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Values are stable only after BUSY clears; return both halves from the same completed snapshot.
        // Read the first 64-bit PLR result from the completed TPMI operation.
        status = ReadPhysicalUInt64(baseAddress + TpmiValue0Offset, value0);

        if (NT_SUCCESS(status))
        {
            // Read the second result only when the first result register was accessible.
            status = ReadPhysicalUInt64(baseAddress + TpmiValue1Offset, value1);
        }

        return status;
    }

    /// <summary>
    /// Maps and reads or writes one width-constrained scalar MMIO register.
    /// </summary>
    /// <param name="address">The address used by the operation.</param>
    /// <param name="width">The width used by the operation.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS AccessPhysicalScalar(uint64 address, uint8 width, bool write, uint32& value)
    {
        // Keep CPU-specific width and RAM checks before using the shared scalar MMIO accessor.
        if ((width != sizeof(uint8) && width != sizeof(uint16) && width != sizeof(uint32))
         || AddOverflows(address, width) || OverlapsSystemMemory(address, width))
        {
            return STATUS_ACCESS_DENIED;
        }

        HAWKHardwareAccessPacket packet = {};
        packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
        packet.Operation = write ? HAWKHardwareAccessOperation::Write : HAWKHardwareAccessOperation::Read;
        packet.Length    = width;
        packet.Address   = address;
        packet.Value     = value;

        const auto status = Device::AccessPhysicalMemory(packet);

        if (NT_SUCCESS(status) && !write)
        {
            value = static_cast<uint32>(packet.Value);
        }

        return status;
    }
}

namespace CpuAccess
{
    /// <inheritdoc/>
    void Initialize()
    {
        // Initialize the mutex that serializes every indirect selector/data pair and mailbox transaction.
        KeInitializeMutex(&g_CpuAccessMutex, 0);

        // Initialize the kernel firmware-table provider used later for PCCT and DMAR discovery.
        g_AuxKlibAvailable = NT_SUCCESS(AuxKlibInitialize());
    }

    /// <inheritdoc/>
    _Use_decl_annotations_
    void CleanupSession(PFILE_OBJECT fileObject)
    {
        if (fileObject == nullptr)
        {
            return;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return;
        }

        fileObject->FsContext2 = &g_ClosedCpuSession;
        auto link = &g_AmdEffectiveClockCounters;

        // Release all counters owned by this file object, leaving other sessions' list entries intact.
        while (*link != nullptr)
        {
            if ((*link)->Owner == fileObject)
            {
                ReleaseAmdEffectiveClockCounter(*link);
            }
            else
            {
                link = &(*link)->Next;
            }
        }
    }

    /// <inheritdoc/>
    NTSTATUS HandleCpuid(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Validate ABI and processor topology before pinning the thread that will execute CPUID.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuCpuidPacket), sizeof(CpuCpuidPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuCpuidPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuCpuidPacket)))
        {
            return STATUS_INVALID_PARAMETER;
        }

        status = ValidateTarget(packet->Target);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if (!IsCpuidLeafAllowed(packet->Target, packet->Leaf))
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Leaf availability was checked on this same target, avoiding heterogeneous-core mismatches.
        ProcessorAffinityGuard guard(packet->Target);
        int registers[CpuidRegisterCount] = { 0 };

        // Execute the policy-approved CPUID leaf and subleaf on the requested logical processor.
        ExecuteCpuid(packet->Leaf, packet->Subleaf, registers);

        packet->Eax = static_cast<uint32>(registers[CpuidEaxIndex]);
        packet->Ebx = static_cast<uint32>(registers[CpuidEbxIndex]);
        packet->Ecx = static_cast<uint32>(registers[CpuidEcxIndex]);
        packet->Edx = static_cast<uint32>(registers[CpuidEdxIndex]);

        information = sizeof(CpuCpuidPacket);

        return STATUS_SUCCESS;
    }

    /// <inheritdoc/>
    NTSTATUS HandleReadMsr(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        information = 0;

        // A single packet supplies the target and register.
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuMsrPacket), sizeof(CpuMsrPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuMsrPacket*>(buffer);

        // The target CPU's capabilities determine whether the register may be read.
        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuMsrPacket))
         || !CpuAccessPolicy::IsMsrReadAllowed(packet->Target, packet->Register))
        {
            return STATUS_ACCESS_DENIED;
        }

        // Serialize this register read with multi-register mailbox and clock operations.
        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Read the allowed register on the requested logical processor.
        status = ReadMsrOnTarget(packet->Target, packet->Register, packet->Value);

        // Return the packet only when it contains a successful read.
        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuMsrPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleReadMsrBatch(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        information = 0;

        if (KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            return STATUS_INVALID_DEVICE_STATE;
        }

        // Both directions need space for the fixed header used to determine the batch size.
        const auto bufferStatus = ValidateBuffer(buffer, inputLength, outputLength,
            sizeof(CpuMsrReadBatchHeader), sizeof(CpuMsrReadBatchHeader));

        if (!NT_SUCCESS(bufferStatus))
        {
            return bufferStatus;
        }

        const auto* header = static_cast<const CpuMsrReadBatchHeader*>(buffer);
        const auto count   = header->Count;

        if (header->Version != CPU_ACCESS_VERSION || count == 0 || count > CpuMsrReadBatchMaximumCount)
        {
            return STATUS_INVALID_PARAMETER;
        }

        // The buffer holds register requests on input.
        const auto size = sizeof(CpuMsrReadBatchHeader) + count * sizeof(CpuMsrReadResult);

        if (header->Size != size || inputLength != size)
        {
            return STATUS_INVALID_PARAMETER;
        }

        if (outputLength < size)
        {
            return STATUS_BUFFER_TOO_SMALL;
        }

        // Hold the CPU access lock across target validation and every read in the batch.
        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        const auto targetStatus = ValidateTarget(header->Target);

        if (!NT_SUCCESS(targetStatus))
        {
            return targetStatus;
        }

        ProcessorAffinityGuard affinityGuard(header->Target);
        PROCESSOR_NUMBER current = { 0 };

        // Confirm that the thread is running on the requested processor.
        KeGetCurrentProcessorNumberEx(&current);

        if (current.Group != header->Target.Group || current.Number != header->Target.Number)
        {
            return STATUS_INVALID_PARAMETER;
        }

        auto* entries = reinterpret_cast<CpuMsrReadResult*>(static_cast<uint8*>(buffer) + sizeof(CpuMsrReadBatchHeader));
        bool useAmdFamily10CounterPair = false;

        // Evaluate all read permissions with one capability sample on the selected processor.
        const auto allowed = CpuAccessPolicy::GetAllowedMsrReadMaskOnCurrentProcessor(entries, count, useAmdFamily10CounterPair);

        // Fill each MSR result, combining adjacent permitted APERF and MPERF entries on Family 10h.
        for (uint32 index = 0; index < count; ++index)
        {
            auto& entry = entries[index];

            if (useAmdFamily10CounterPair
             && index + 1 < count
             && ((allowed >> index) & AdjacentMsrReadPairMask) == AdjacentMsrReadPairMask)
            {
                auto& next           = entries[index + 1];
                const bool aperfFirst = entry.Register == MsrIa32Aperf && next.Register == MsrIa32Mperf;
                const bool mperfFirst = entry.Register == MsrIa32Mperf && next.Register == MsrIa32Aperf;

                if (aperfFirst || mperfFirst)
                {
                    uint64 aperf = 0;
                    uint64 mperf = 0;

                    const auto status = ReadAperfMperfSnapshot(true, aperf, mperf);

                    if (status != STATUS_SUCCESS)
                    {
                        aperf = 0;
                        mperf = 0;
                    }

                    // Place both values in request order, or mark both unavailable if the pair faulted.
                    entry.StatusCode = static_cast<int32_t>(status);
                    next .StatusCode = static_cast<int32_t>(status);

                    entry.Value = aperfFirst ? aperf : mperf;
                    next .Value = aperfFirst ? mperf : aperf;

                    // The paired read also filled the next entry.
                    ++index;

                    continue;
                }
            }

            uint64 value = 0;

            // Read only entries marked in the permission mask. Report failures per register.
            const auto status = (allowed & (1u << index)) != 0
                              ? ReadMsrUnsafe(entry.Register, value)
                              : STATUS_ACCESS_DENIED;

            entry.StatusCode = static_cast<int32_t>(status);
            entry.Value      = status == STATUS_SUCCESS ? value : 0;
        }

        information = size;

        return STATUS_SUCCESS;
    }

    /// <inheritdoc/>
    NTSTATUS HandleWriteMsr(void* buffer, uint32 inputLength, uint64& information)
    {
        information = 0;

        // The write uses an input packet and returns status only.
        auto status = ValidateBuffer(buffer, inputLength, 0, sizeof(CpuMsrPacket), 0);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuMsrPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuMsrPacket)))
        {
            return STATUS_INVALID_PARAMETER;
        }

        // Keep the write policy, reservation check and register write under the same lock.
        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Check both the register and the requested value against the target CPU's write policy.
        if (!CpuAccessPolicy::IsMsrWriteAllowed(packet->Target, packet->Register, packet->Value))
        {
            return STATUS_ACCESS_DENIED;
        }

        // A reserved AMD effective-clock register belongs to an active measurement session.
        if (IsAmdEffectiveClockRegisterReserved(packet->Target, packet->Register))
        {
            return STATUS_DEVICE_BUSY;
        }

        // Write the approved value on the requested logical processor.
        return WriteMsrOnTarget(packet->Target, packet->Register, packet->Value);
    }

    /// <inheritdoc/>
    NTSTATUS HandleMeasureClock(PFILE_OBJECT fileObject, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Measurements execute entirely on one logical processor so TSC and performance-counter deltas are comparable.
        information = 0;

        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuClockMeasurementPacket), sizeof(CpuClockMeasurementPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuClockMeasurementPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuClockMeasurementPacket)))
        {
            return STATUS_INVALID_PARAMETER;
        }

        const auto sampleAmdEffectiveClock = packet->Kind == CpuClockMeasurementKind::AmdFamily10EffectiveClock;

        if ((packet->Kind == CpuClockMeasurementKind::AmdLegacyBusCalibration || sampleAmdEffectiveClock)
         && KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            return STATUS_INVALID_DEVICE_STATE;
        }

        status = ValidateTarget(packet->Target);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        bool useAmdFamily10CounterPair = false;

        if (!CpuAccessPolicy::IsClockMeasurementAllowed(packet->Target, packet->Kind, useAmdFamily10CounterPair))
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Clamp the sampling window to prevent noisy near-zero samples and unreasonably long blocked IOCTLs.
        uint32 duration = packet->DurationMicroseconds;

        if (duration < MinimumClockDurationMicroseconds)
        {
            duration = MinimumClockDurationMicroseconds;
        }

        if (duration > MaximumClockDurationMicroseconds)
        {
            duration = MaximumClockDurationMicroseconds;
        }

        ProcessorAffinityGuard affinityGuard(packet->Target);
        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        if (sampleAmdEffectiveClock)
        {
            if (packet->DurationMicroseconds != 0)
            {
                return STATUS_INVALID_PARAMETER;
            }

            status = SampleAmdEffectiveClock(*packet, fileObject);

            if (NT_SUCCESS(status))
            {
                information = sizeof(CpuClockMeasurementPacket);
            }

            return status;
        }

        if (packet->Kind == CpuClockMeasurementKind::AmdLegacyBusCalibration)
        {
            status = MeasureAmdLegacyBus(*packet);

            if (NT_SUCCESS(status))
            {
                information = sizeof(CpuClockMeasurementPacket);
            }

            return status;
        }

        // Read QPC and its frequency before sampling; this measures elapsed wall time independently of CPU counters.
        LARGE_INTEGER qpcFrequency = { 0 };
        const auto    qpcStart     = static_cast<uint64>(KeQueryPerformanceCounter(&qpcFrequency).QuadPart);

        // Read the target CPU's timestamp counter at the start of every measurement kind.
        packet->TimestampStart = __rdtsc();
        packet->CounterStart   = 0;
        packet->ReferenceStart = 0;

        uint64 savedControl           = 0;
        uint64 savedFixedControl      = 0;
        uint64 savedGlobalControl     = 0;
        uint64 savedIntelEventSelect  = 0;
        uint64 savedIntelCounter      = 0;
        uint64 intelCountersInUse     = 0;
        uint64 intelCounterEnableMask = 0;
        uint32 intelEventSelectMsr    = 0;
        uint32 intelCounterMsr        = 0;

        bool   restoreAmdControl              = false;
        bool   restoreIntelControl            = false;
        bool   restoreIntelPerformanceControl = false;

        // Capture start counters and, where necessary, temporarily enable the vendor-specific counting source.
        switch (packet->Kind)
        {
            case CpuClockMeasurementKind::TimestampCounter:
                break;
            case CpuClockMeasurementKind::AperfMperf:
            {
                status = ReadAperfMperfSnapshot(useAmdFamily10CounterPair, packet->CounterStart, packet->ReferenceStart);
            } break;
            case CpuClockMeasurementKind::IntelFixedCounter:
            {
                if (!IsIntel(packet->Target))
                {
                    status = STATUS_NOT_SUPPORTED;
                    break;
                }

                // Read the fixed-counter control MSR so its original event and privilege configuration can be restored.
                status = ReadMsrUnsafe(MsrIa32FixedCounterControl, savedFixedControl);

                if (NT_SUCCESS(status))
                {
                    // Read the global PMU enable mask before temporarily enabling fixed counter one.
                    status = ReadMsrUnsafe(MsrIa32PerfGlobalControl, savedGlobalControl);
                }

                if (NT_SUCCESS(status))
                {
                    // Enable fixed counter one in both OS and user mode while retaining every existing control bit.
                    restoreIntelControl = true;
                    status              = WriteMsrUnsafe(MsrIa32FixedCounterControl, savedFixedControl | 0x30ull);
                }

                if (NT_SUCCESS(status))
                {
                    // Enable fixed counter one globally; bit 33 is the architectural gate for that counter.
                    status = WriteMsrUnsafe(MsrIa32PerfGlobalControl, savedGlobalControl | (1ull << 33));
                }

                if (NT_SUCCESS(status))
                {
                    // Capture the initial fixed counter value after the PMU controls have been enabled.
                    status = ReadMsrUnsafe(MsrIa32FixedCounter1, packet->CounterStart);
                }
            } break;
            case CpuClockMeasurementKind::IntelLastLevelCacheMisses:
            {
                // Use an unconfigured architectural counter and leave counters already owned by the OS alone.
                int registers[CpuidRegisterCount] = { 0 };

                ExecuteCpuid(CpuidArchitecturalPerformanceMonitoringLeaf, 0, registers);

                const auto availableCounters =
                    (static_cast<uint32>(registers[CpuidEaxIndex]) >> IntelPerformanceCounterCountShift)
                  & IntelPerformanceCounterCountMask;

                const auto counterLimit = availableCounters < MaximumIntelGeneralPerformanceCounters
                                        ? availableCounters : MaximumIntelGeneralPerformanceCounters;

                status = ReadMsrUnsafe(MsrIa32PerfGlobalControl, savedGlobalControl);

                if (NT_SUCCESS(status)
                 && (static_cast<uint32>(registers[CpuidEaxIndex]) & CpuidPerformanceVersionMask)
                    >= IntelPerformanceGlobalInUseMinimumVersion)
                {
                    status = ReadMsrUnsafe(MsrIa32PerfGlobalInUse, intelCountersInUse);
                }

                // Walk the architectural performance counters to find one that is not already in use and is unconfigured.
                for (uint32 index = 0; NT_SUCCESS(status) && index < counterLimit; ++index)
                {
                    const auto enableMask = IntelPerformanceCounterEnableBase << index;

                    if (((savedGlobalControl | intelCountersInUse) & enableMask) != 0)
                    {
                        continue;
                    }

                    const auto eventSelectMsr = MsrIa32PerfEventSelect0 + index;
                    uint64 eventSelect = 0;

                    status = ReadMsrUnsafe(eventSelectMsr, eventSelect);

                    if (NT_SUCCESS(status) && eventSelect == 0)
                    {
                        intelCounterEnableMask = enableMask;
                        intelEventSelectMsr    = eventSelectMsr;
                        intelCounterMsr        = MsrIa32Pmc0 + index;
                        savedIntelEventSelect  = eventSelect;

                        break;
                    }
                }

                if (NT_SUCCESS(status) && intelCounterEnableMask == 0)
                {
                    status = STATUS_DEVICE_BUSY;
                }

                if (NT_SUCCESS(status))
                {
                    status = ReadMsrUnsafe(intelCounterMsr, savedIntelCounter);
                }

                if (NT_SUCCESS(status))
                {
                    restoreIntelPerformanceControl = true;
                    status = WriteMsrUnsafe(intelCounterMsr, 0);
                }

                if (NT_SUCCESS(status))
                {
                    status = WriteMsrUnsafe(intelEventSelectMsr, IntelLastLevelCacheMissEventSelect);
                }

                if (NT_SUCCESS(status))
                {
                    status = WriteMsrUnsafe(MsrIa32PerfGlobalControl, savedGlobalControl | intelCounterEnableMask);
                }

                if (NT_SUCCESS(status))
                {
                    status = ReadMsrUnsafe(intelCounterMsr, packet->CounterStart);
                }
            } break;
            case CpuClockMeasurementKind::AmdPerformanceCounter:
            {
                if (!IsAmd(packet->Target))
                {
                    status = STATUS_NOT_SUPPORTED;
                    break;
                }

                if (IsAmdEffectiveClockRegisterReserved(packet->Target, MsrAmdPerformanceControl0))
                {
                    status = STATUS_DEVICE_BUSY;
                    break;
                }

                // Read AMD performance-control register zero so the caller's PMU configuration can be restored.
                status = ReadMsrUnsafe(MsrAmdPerformanceControl0, savedControl);

                if (NT_SUCCESS(status))
                {
                    // Select non-halted cycles in operating-system mode for the duration of this sample.
                    restoreAmdControl = true;
                    status            = WriteMsrUnsafe(MsrAmdPerformanceControl0, 0x420076ull);
                }

                if (NT_SUCCESS(status))
                {
                    // Capture the initial AMD performance-counter value for the non-halted clock event.
                    status = ReadMsrUnsafe(MsrAmdPerformanceCounter0, packet->CounterStart);
                }
            } break;
            default:
            {
                status = STATUS_INVALID_PARAMETER;
            } break;
        }

        if (NT_SUCCESS(status))
        {
            LARGE_INTEGER interval = { 0 };
            interval.QuadPart      = -10ll * static_cast<LONGLONG>(duration);

            // Suspend this kernel thread for the sampling interval instead of busy-waiting on the target processor.
            status = KeDelayExecutionThread(KernelMode, FALSE, &interval);

            // Capture the target CPU's timestamp counter immediately after the sampling interval.
            packet->TimestampEnd = __rdtsc();

            if (NT_SUCCESS(status))
            {
                // Read the matching end counter without changing the processor affinity established above.
                switch (packet->Kind)
                {
                    case CpuClockMeasurementKind::TimestampCounter:
                        break;
                    case CpuClockMeasurementKind::AperfMperf:
                    {
                        status = ReadAperfMperfSnapshot(useAmdFamily10CounterPair, packet->CounterEnd, packet->ReferenceEnd);
                    } break;
                    case CpuClockMeasurementKind::IntelFixedCounter:
                    {
                        // Read fixed counter one after the interval while its temporary enable state is still active.
                        status = ReadMsrUnsafe(MsrIa32FixedCounter1, packet->CounterEnd);
                    } break;
                    case CpuClockMeasurementKind::IntelLastLevelCacheMisses:
                    {
                        status = ReadMsrUnsafe(intelCounterMsr, packet->CounterEnd);
                    } break;
                    case CpuClockMeasurementKind::AmdPerformanceCounter:
                    {
                        // Read AMD performance counter zero after the interval and before restoring its event selector.
                        status = ReadMsrUnsafe(MsrAmdPerformanceCounter0, packet->CounterEnd);
                    } break;
                    default:
                        break;
                }
            }
        }

        // Restoration runs even when sampling failed after enabling a counter, preventing persistent PMU changes.
        NTSTATUS restoreStatus = STATUS_SUCCESS;

        if (restoreIntelControl)
        {
            // Restore the global PMU mask before restoring the fixed-counter-specific configuration.
            const auto globalStatus = WriteMsrUnsafe(MsrIa32PerfGlobalControl, savedGlobalControl);
            const auto fixedStatus  = WriteMsrUnsafe(MsrIa32FixedCounterControl, savedFixedControl);

            restoreStatus = !NT_SUCCESS(globalStatus) ? globalStatus : fixedStatus;
        }

        if (restoreIntelPerformanceControl)
        {
            // Disable our event before restoring the previous selector and counter contents.
            const auto globalStatus = WriteMsrUnsafe(MsrIa32PerfGlobalControl, savedGlobalControl);
            const auto eventStatus = WriteMsrUnsafe(intelEventSelectMsr, savedIntelEventSelect);
            const auto counterStatus = WriteMsrUnsafe(intelCounterMsr, savedIntelCounter);

            restoreStatus = !NT_SUCCESS(globalStatus) ? globalStatus
                          : !NT_SUCCESS(eventStatus) ? eventStatus : counterStatus;
        }

        if (restoreAmdControl)
        {
            // Restore the caller's original AMD performance event and control bits even after a sampling failure.
            const auto amdStatus = WriteMsrUnsafe(MsrAmdPerformanceControl0, savedControl);

            if (NT_SUCCESS(restoreStatus))
            {
                restoreStatus = amdStatus;
            }
        }

        if (NT_SUCCESS(status) && !NT_SUCCESS(restoreStatus))
        {
            status = restoreStatus;
        }

        // Read QPC again to report the actual scheduler-observed interval, including any wake-up latency.
        const auto qpcEnd = static_cast<uint64>(KeQueryPerformanceCounter(nullptr).QuadPart);

        packet->ElapsedNanoseconds = qpcFrequency.QuadPart > 0 && qpcEnd >= qpcStart
                                   ? ((qpcEnd - qpcStart) * 1000000000ull) / static_cast<uint64>(qpcFrequency.QuadPart)
                                   : 0;

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuClockMeasurementPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelOcMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information)
    {
        // The OC mailbox packs command, parameter, domain, and optional payload into one MSR transaction.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuIntelOcMailboxPacket), sizeof(CpuIntelOcMailboxPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelOcMailboxPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelOcMailboxPacket))
         || !IsIntel(packet->Target)
         || !CpuAccessPolicy::IsIntelOcMailboxCommandAllowed(packet->Target, packet->Command, packet->Domain, packet->Parameter, write))
        {
            return STATUS_ACCESS_DENIED;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        uint64 value = 0;

        // Read the OC mailbox MSR repeatedly until firmware clears BUSY from any earlier command.
        status = WaitForMsrBusyBit(packet->Target, MsrIntelOcMailbox, IntelOcMailboxBusyMask, false, packet->TimeoutMicroseconds, value);

        if (NT_SUCCESS(status))
        {
            // BUSY is the doorbell; all request fields must be combined before the single MSR write.
            const uint64 request = IntelOcMailboxBusyMask
                                 | (static_cast<uint64>(packet->Command) << 32)
                                 | (static_cast<uint64>(packet->Parameter) << 40)
                                 | (static_cast<uint64>(packet->Domain) << 56)
                                 | (write ? packet->Data : 0u);

            // Write the assembled request to the target CPU's OC mailbox MSR; BUSY submits it to firmware.
            status = WriteMsrOnTarget(packet->Target, MsrIntelOcMailbox, request);
        }

        if (NT_SUCCESS(status))
        {
            // Poll the same MSR until firmware clears BUSY and publishes its response and completion code.
            status = WaitForMsrBusyBit(packet->Target, MsrIntelOcMailbox, IntelOcMailboxBusyMask, false, packet->TimeoutMicroseconds, value);
        }

        if (NT_SUCCESS(status))
        {
            // The completed MSR contains both returned payload and firmware completion code.
            packet->Data           = static_cast<uint32>(value);
            packet->CompletionCode = static_cast<uint8>((value >> 32) & 0xFF);
            information            = sizeof(CpuIntelOcMailboxPacket);

            if (packet->CompletionCode != 0)
            {
                status = STATUS_DEVICE_PROTOCOL_ERROR;
            }
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelBiosMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information)
    {
        // BIOS mailbox data and command occupy separate MSRs and therefore require the global CPU transaction lock.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuIntelBiosMailboxPacket), sizeof(CpuIntelBiosMailboxPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelBiosMailboxPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelBiosMailboxPacket))
         || !IsIntel(packet->Target)
         || !CpuAccessPolicy::IsIntelBiosMailboxCommandAllowed(packet->Target, packet->Mailbox, packet->Command, write))
        {
            return STATUS_ACCESS_DENIED;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        uint64 commandValue = 0;

        // Poll the BIOS command MSR until firmware releases BUSY from any previous mailbox request.
        status = WaitForMsrBusyBit(packet->Target, MsrIntelBiosMailboxCommand, IntelMailboxBusyMask, false, packet->TimeoutMicroseconds, commandValue);

        if (NT_SUCCESS(status))
        {
            // Publish data before setting BUSY in the command MSR; reads use zero to avoid carrying stale input.
            status = WriteMsrOnTarget(packet->Target, MsrIntelBiosMailboxData, write ? packet->Data : 0);
        }

        if (NT_SUCCESS(status))
        {
            const auto request = static_cast<uint64>(packet->Command) | IntelMailboxBusyMask;

            // Write the command with BUSY set to ring the BIOS mailbox doorbell on the target CPU.
            status = WriteMsrOnTarget(packet->Target, MsrIntelBiosMailboxCommand, request);
        }

        if (NT_SUCCESS(status))
        {
            // Poll the command MSR until firmware clears BUSY and leaves the terminal status value.
            status = WaitForMsrBusyBit(packet->Target, MsrIntelBiosMailboxCommand, IntelMailboxBusyMask, false, packet->TimeoutMicroseconds, commandValue);
        }

        if (NT_SUCCESS(status))
        {
            uint64 data = 0;

            // Read the BIOS mailbox data MSR only after the command has completed.
            status = ReadMsrOnTarget(packet->Target, MsrIntelBiosMailboxData, data);

            packet->Data   = static_cast<uint32>(data);
            packet->Status = static_cast<uint32>(commandValue);
        }

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuIntelBiosMailboxPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelSideband(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Sideband access is exposed only as an allowlisted read against an actual Intel PCI function.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuIntelSidebandPacket), sizeof(CpuIntelSidebandPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelSidebandPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelSidebandPacket))
         || packet->Device >= DeviceCount || packet->Function >= FunctionCount || packet->Reserved != 0
         || packet->Operation != CpuRegisterOperation::Read
         || !IsIntel(packet->Target)
         || !CpuAccessPolicy::IsIntelSidebandRegisterAllowed(
                packet->Target,
                packet->Segment,
                packet->Bus,
                packet->Device,
                packet->Function,
                packet->Port,
                packet->Register,
                packet->Length))
        {
            return STATUS_ACCESS_DENIED;
        }

        const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);
        uint16     vendor     = 0;

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Read the function's PCI vendor ID and reject non-Intel devices before touching sideband registers.
        status = Device::ReadPciConfigUInt16(pciAddress, VendorIDOffset, vendor);

        if (!NT_SUCCESS(status) || vendor != IntelVendorID)
        {
            return STATUS_NOT_SUPPORTED;
        }

        uint32 classRegister = 0;

        // Read its PCI class tuple and require the memory-controller function expected by this sideband window.
        status = Device::ReadPciConfigUInt32(pciAddress, PciClassCodeOffset, classRegister);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto baseClass = static_cast<uint8>(classRegister >> 24);
        const auto subClass  = static_cast<uint8>(classRegister >> 16);

        if (baseClass != PciMemoryControllerBaseClass || subClass != PciMemoryControllerOtherSubClass)
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Encode the sideband port and register exactly as expected by the PCI command/data window.
        const auto command = (static_cast<uint32>(packet->Register) | ((static_cast<uint32>(packet->Port) | 0x1000u) << 8)) << 8;

        // Write the encoded selector to the PCI sideband command register to latch the requested port and register.
        status = Device::WritePciConfigUInt32(pciAddress, IntelSidebandCommandOffset, command);

        if (NT_SUCCESS(status))
        {
            // Read the selected sideband register through the paired PCI data register.
            status = Device::ReadPciConfigUInt32(pciAddress, IntelSidebandDataOffset, packet->Value);
        }

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuIntelSidebandPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdSmn(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information)
    {
        // This handler owns ABI framing; AccessAmdSmn performs device discovery and value-dependent policy checks.
        information = 0;

        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuAmdSmnPacket), write ? 0 : sizeof(CpuAmdSmnPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdSmnPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdSmnPacket)))
        {
            return STATUS_INVALID_PARAMETER;
        }

        // Perform the allowlisted SMN read or read-modify-write through the discovered AMD host bridge.
        status = AccessAmdSmn(packet->HostBridgeIndex, packet->Register, write, packet->Value);

        if (NT_SUCCESS(status) && !write)
        {
            information = sizeof(CpuAmdSmnPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdSmu(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Validate register layout, argument counts, and message allowlist before touching the indirect SMN mailbox.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuAmdSmuPacket), sizeof(CpuAmdSmuPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdSmuPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdSmuPacket))
         || packet->ArgumentCount > constArraySize(packet->Arguments)
         || packet->ResultCount > constArraySize(packet->Arguments)
         || !CpuAccessPolicy::IsAmdSmuCommandAllowed(*packet))
        {
            return STATUS_ACCESS_DENIED;
        }

        uint32 pciAddress = 0;

        // Resolve the PCI address of the requested AMD host bridge.
        status = FindHostBridge(AmdVendorID, packet->HostBridgeIndex, pciAddress);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Read the PCI IDs and apply the command's host bridge restriction.
        uint32 vendorDevice = 0;
        status = Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, vendorDevice);

        if (!NT_SUCCESS(status)
         || static_cast<uint16>(vendorDevice) != AmdVendorID
         || !AmdSmuCommandPolicy::IsRawCommandHostBridgeAllowed(packet->Message, static_cast<uint16>(vendorDevice >> 16)))
        {
            return NT_SUCCESS(status) ? STATUS_NOT_SUPPORTED : status;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Clear a stale response before writing arguments; a nonzero value is the SMU completion handshake.
        uint32 response = 0;

        // Read the SMU response register through the host bridge's SMN index/data pair.
        status = AccessAmdSmnRawLocked(pciAddress, packet->ResponseRegister, false, response);

        if (NT_SUCCESS(status) && response != 0)
        {
            response = 0;

            // Write zero through the SMN aperture to arm the response register for a new command.
            status   = AccessAmdSmnRawLocked(pciAddress, packet->ResponseRegister, true, response);
        }

        // Write the complete argument window so omitted arguments cannot inherit state from an earlier command.
        for (uint32 i = 0; NT_SUCCESS(status) && i < constArraySize(packet->Arguments); ++i)
        {
            uint32 argument = i < packet->ArgumentCount ? packet->Arguments[i] : 0;

            // Write this argument dword through the indirect SMN aperture before submitting the message.
            status = AccessAmdSmnRawLocked(pciAddress, packet->ArgumentRegister + i * sizeof(uint32), true, argument);
        }

        if (NT_SUCCESS(status))
        {
            uint32 message = packet->Message;

            // Write the message register last; this is the firmware doorbell for the prepared SMU command.
            status = AccessAmdSmnRawLocked(pciAddress, packet->MessageRegister, true, message);
        }

        // Bound firmware polling even when the SMU never acknowledges the command.
        const auto timeout = ClampTimeout(packet->TimeoutMicroseconds);

        if (NT_SUCCESS(status))
        {
            status = STATUS_IO_TIMEOUT;

            // Poll the SMU response register until firmware acknowledges the submitted message.
            for (uint32 elapsed = 0; elapsed < timeout; elapsed += 10)
            {
                response        = 0;

                // Re-read the response register through SMN until firmware publishes a nonzero completion value.
                auto readStatus = AccessAmdSmnRawLocked(pciAddress, packet->ResponseRegister, false, response);

                if (!NT_SUCCESS(readStatus))
                {
                    status = readStatus;
                    break;
                }

                if (response != 0)
                {
                    status = STATUS_SUCCESS;
                    break;
                }

                // Keep the ten-microsecond polling cadence without yielding the serialized mailbox transaction.
                KeStallExecutionProcessor(10);
            }
        }

        // Completed commands may overwrite the argument window with result values requested by user mode.
        for (uint32 i = 0; NT_SUCCESS(status) && i < packet->ResultCount; ++i)
        {
            // Read this result dword from the SMU argument window through the indirect SMN aperture.
            status = AccessAmdSmnRawLocked(pciAddress, packet->ArgumentRegister + i * sizeof(uint32), false, packet->Arguments[i]);
        }

        packet->Response = response;

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuAmdSmuPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdPmtConfiguration(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Resolve a trusted mailbox layout from PCI identity rather than accepting register addresses from user mode.
        information = 0;

        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuAmdPmtConfigurationPacket), sizeof(CpuAmdPmtConfigurationPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdPmtConfigurationPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdPmtConfigurationPacket))
         || packet->Reserved != 0)
        {
            return STATUS_INVALID_PARAMETER;
        }

        uint32 pciAddress = 0;

        // Locate the requested AMD host bridge whose PCI identity selects the supported PMT mailbox layout.
        status = FindHostBridge(AmdVendorID, packet->HostBridgeIndex, pciAddress);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint32 vendorDevice = 0;

        // Read the host bridge vendor/device tuple used to choose one immutable SMU register layout.
        status = Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, vendorDevice);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        const auto vendorID = static_cast<uint16>(vendorDevice);
        const auto deviceID = static_cast<uint16>(vendorDevice >> 16);

        if (vendorID != AmdVendorID)
        {
            return STATUS_NOT_SUPPORTED;
        }

        const auto* mailboxLayout = FindAmdPmtMailboxLayout(deviceID);

        if (mailboxLayout == nullptr)
        {
            return STATUS_NOT_SUPPORTED;
        }

        // Return the exact BDF and register set that a subsequent PMT table request must echo for validation.
        packet->VendorID         = vendorID;
        packet->DeviceID         = deviceID;
        packet->Bus              = static_cast<uint8>((pciAddress >> 8) & 0xFF);
        packet->Device           = static_cast<uint8>((pciAddress >> 3) & 0x1F);
        packet->Function         = static_cast<uint8>(pciAddress & 7);
        packet->MessageRegister  = mailboxLayout->MessageRegister;
        packet->ResponseRegister = mailboxLayout->ResponseRegister;
        RtlCopyMemory(packet->ArgumentRegisters, mailboxLayout->ArgumentRegisters, sizeof(packet->ArgumentRegisters));
        information = sizeof(CpuAmdPmtConfigurationPacket);

        return STATUS_SUCCESS;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdPmtRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // The request must match a previously discoverable PMT configuration before firmware messages are accepted.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuAmdPmtReadPacket), sizeof(CpuAmdPmtReadPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdPmtReadPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdPmtReadPacket))
         || !CpuAccessPolicy::IsAmdPmtReadAllowed(*packet))
        {
            return STATUS_INVALID_PARAMETER;
        }

        const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);

        status = ValidateAmdPmtPacketConfiguration(pciAddress, *packet);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Reset all output fields so partial failures cannot return stale user-supplied values as kernel results.
        packet->TableLength     = AmdPmtFallbackLength;
        packet->RetryCount      = 0;
        packet->TableVersion    = 0;
        packet->PhysicalAddress = 0;
        packet->Response        = 0;
        packet->BytesReturned   = 0;

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        uint32   commandArguments[AmdSmuMailboxArgumentRegisterCount] = { 0 };
        uint32   response            = 0;
        uint64   physicalAddress     = 0;
        NTSTATUS sequenceStatus      = STATUS_DEVICE_PROTOCOL_ERROR;

        // Firmware sequences occasionally fail transiently during table setup, so retry the complete ordered sequence.
        for (uint32 retry = 0; retry < AmdPmtMaximumAttempts; ++retry)
        {
            packet->RetryCount = retry;
            sequenceStatus     = STATUS_SUCCESS;

            // Keep response validation identical across enable, version, transfer, set, and address commands.
            auto executeCommand = [&](uint32 message, uint32 argument) -> NTSTATUS
            {
                RtlZeroMemory(commandArguments, sizeof(commandArguments));
                commandArguments[0] = argument;

                // Execute one complete PMT firmware command through the PCI indirect-address and data registers.
                auto commandStatus = ExecuteAmdSmuMailboxCommandLocked(
                    pciAddress,
                    packet->MessageRegister,
                    packet->ResponseRegister,
                    packet->ArgumentRegisters,
                    message,
                    commandArguments,
                    response);

                packet->Response = response;

                if (!NT_SUCCESS(commandStatus))
                {
                    return commandStatus;
                }

                return response == AmdPmtSuccessResponse ? STATUS_SUCCESS : STATUS_DEVICE_PROTOCOL_ERROR;
            };

            if (packet->EnableMessage != 0)
            {
                // Enable may require firmware settling time before the version or transfer command is accepted.
                sequenceStatus = executeCommand(packet->EnableMessage, 0);

                if (NT_SUCCESS(sequenceStatus))
                {
                    DelayExecutionMicroseconds(AmdPmtEnableDelayMicroseconds);
                }
            }

            if (NT_SUCCESS(sequenceStatus) && packet->VersionMessage != 0)
            {
                // Version selects the expected telemetry table length; unknown versions use the conservative fallback.
                sequenceStatus = executeCommand(packet->VersionMessage, 0);

                if (NT_SUCCESS(sequenceStatus))
                {
                    packet->TableVersion = commandArguments[0];
                    packet->TableLength  = ResolveAmdPmtTableLength(packet->TableVersion);
                }
            }

            if (NT_SUCCESS(sequenceStatus) && packet->TransferMessage != 0)
            {
                sequenceStatus = executeCommand(packet->TransferMessage, packet->TransferArgument);
            }

            if (NT_SUCCESS(sequenceStatus) && packet->SetMessage != 0)
            {
                sequenceStatus = executeCommand(packet->SetMessage, packet->SetArgument);
            }

            if (NT_SUCCESS(sequenceStatus))
            {
                // The address command returns low and high physical-address halves in the argument registers.
                sequenceStatus = executeCommand(packet->AddressMessage, packet->AddressArgument);

                if (NT_SUCCESS(sequenceStatus))
                {
                    physicalAddress = static_cast<uint64>(commandArguments[0]) | (static_cast<uint64>(commandArguments[1]) << 32);

                    if (physicalAddress == 0)
                    {
                        sequenceStatus = STATUS_DEVICE_PROTOCOL_ERROR;
                    }
                }
            }

            if (NT_SUCCESS(sequenceStatus))
            {
                break;
            }
        }

        if (!NT_SUCCESS(sequenceStatus))
        {
            packet->RetryCount = AmdPmtMaximumAttempts;
            information        = sizeof(CpuAmdPmtReadPacket);

            return sequenceStatus;
        }

        // Size the variable response only after firmware has identified the table version and therefore its length.
        const uint32 requiredOutputLength = sizeof(CpuAmdPmtReadPacket) + packet->TableLength;

        if (requiredOutputLength < sizeof(CpuAmdPmtReadPacket) || outputLength < requiredOutputLength)
        {
            information = sizeof(CpuAmdPmtReadPacket);

            return STATUS_BUFFER_TOO_SMALL;
        }

        packet->PhysicalAddress = physicalAddress;
        auto output             = static_cast<uint8*>(buffer) + sizeof(CpuAmdPmtReadPacket);

        // Map and copy the firmware-provided telemetry table after rejecting RAM overlap and invalid page layout.
        status = ReadAmdPmtPhysicalBlock(physicalAddress, packet->TableLength, output);

        if (!NT_SUCCESS(status))
        {
            information = sizeof(CpuAmdPmtReadPacket);

            return status;
        }

        packet->BytesReturned = packet->TableLength;
        information           = requiredOutputLength;

        return STATUS_SUCCESS;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdFch(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information)
    {
        // FCH offsets are relative to a fixed ACPI MMIO base; policy constrains both width and writable bits.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuAmdFchPacket), write ? 0 : sizeof(CpuAmdFchPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdFchPacket*>(buffer);

        const CpuRegisterOperation expectedOperation = write ? CpuRegisterOperation::Write : CpuRegisterOperation::Read;

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdFchPacket))
         || packet->Operation != expectedOperation
         || !CpuAccessPolicy::IsAmdFchRegisterAllowed(packet->Register, packet->Width, write))
        {
            return STATUS_ACCESS_DENIED;
        }

        // Serialize the temporary physical mapping with other CPU and chipset register transactions.
        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Map exactly the allowlisted FCH register and perform the requested width-specific MMIO access.
        status = AccessPhysicalScalar(AmdFchAcpiMmioBase + packet->Register, packet->Width, write, packet->Value);

        if (NT_SUCCESS(status) && !write)
        {
            information = sizeof(CpuAmdFchPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdPciConfigRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Check the requested AMD register family before constructing the BDF and verifying the actual device identity.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuAmdPciConfigPacket), sizeof(CpuAmdPciConfigPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdPciConfigPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdPciConfigPacket))
         || !IsAmdPciConfigReadAllowed(*packet))
        {
            return STATUS_ACCESS_DENIED;
        }

        const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);

        status = ValidateAmdPciConfigRead(pciAddress, *packet);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Read the allowlisted dword directly from the already validated AMD PCI function.
        status = Device::ReadPciConfigUInt32(pciAddress, packet->Offset, packet->Value);

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuAmdPciConfigPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdLegacyThermtripRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // This selector-based interface is limited to Family 0Fh and two package/core indices.
        information = 0;
        auto status = ValidateBuffer(
            buffer,
            inputLength,
            outputLength,
            sizeof(CpuAmdLegacyThermtripPacket),
            sizeof(CpuAmdLegacyThermtripPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdLegacyThermtripPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdLegacyThermtripPacket))
         || packet->CpuIndex > 1
         || packet->CoreIndex > 1)
        {
            return STATUS_INVALID_PARAMETER;
        }

        uint32 family = 0;
        uint32 model  = 0;

        if (!TryGetAmdFamilyModel(family, model) || family != 0x0F)
        {
            return STATUS_NOT_SUPPORTED;
        }

        const auto device     = static_cast<uint8>(AmdLegacyBaseDevice + packet->CpuIndex);
        const auto pciAddress = PciBusDevFunc(0, device, AmdLegacyMiscControlFunction);
        uint32 vendorDevice   = 0;

        // Read the legacy northbridge function identity before using its selector-based temperature register.
        status = Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, vendorDevice);

        if (!NT_SUCCESS(status)
         || static_cast<uint16>(vendorDevice) != AmdVendorID
         || static_cast<uint16>(vendorDevice >> 16) != AmdFamily0FMiscControlDeviceID)
        {
            return NT_SUCCESS(status) ? STATUS_NOT_SUPPORTED : status;
        }

        // Core selector polarity changed at model 40h; derive it before taking the shared PCI access lock.
        const uint32 selector = model < 40
                              ? (packet->CoreIndex == 0 ? 0u : 4u)
                              : (packet->CoreIndex == 0 ? 4u : 0u);

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Write the core selector into the shared thermtrip PCI register to choose the temperature source.
        status = Device::WritePciConfigUInt32(pciAddress, AmdLegacyThermtripStatusOffset, selector);

        if (NT_SUCCESS(status))
        {
            // Read the same PCI register after selection; hardware now returns the selected core's thermtrip value.
            status = Device::ReadPciConfigUInt32(pciAddress, AmdLegacyThermtripStatusOffset, packet->Value);
        }

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuAmdLegacyThermtripPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleAmdLegacyCstateResidencyRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Legacy C-state counters exist only on the supported pre-Zen family range and southbridge identities.
        information = 0;
        auto status = ValidateBuffer(
            buffer,
            inputLength,
            outputLength,
            sizeof(CpuAmdLegacyCstateResidencyPacket),
            sizeof(CpuAmdLegacyCstateResidencyPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuAmdLegacyCstateResidencyPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuAmdLegacyCstateResidencyPacket)))
        {
            return STATUS_INVALID_PARAMETER;
        }

        uint32 family = 0;
        uint32 model  = 0;

        if (!TryGetAmdFamilyModel(family, model) || family < 0x10 || family > 0x16)
        {
            return STATUS_NOT_SUPPORTED;
        }

        const auto pciAddress = PciBusDevFunc(0, AmdLegacySouthbridgeDevice, 0);
        uint32 vendorDevice   = 0;

        // Read the southbridge identity to select the generation-specific PM register indices.
        status = Device::ReadPciConfigUInt32(pciAddress, VendorIDOffset, vendorDevice);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint8 index = 0;

        // Southbridge generation determines which PM index pair contains the adjacent C2 and C3 counters.
        switch (vendorDevice)
        {
            case AmdLegacyHudson2Device:
            case AmdLegacyBoltonDevice:
            {
                index = 0x9C;
            } break;
            case AmdLegacyAtiSbDevice:
            {
                uint8 revision = 0;

                // Read the ATI southbridge revision because early silicon uses a different C-state index pair.
                status = Device::ReadPciConfigUInt8(pciAddress, PciClassCodeOffset, revision);

                if (!NT_SUCCESS(status))
                {
                    return status;
                }

                index = revision < 0x40 ? 0xB3 : 0x9C;
            } break;
            default:
                return STATUS_NOT_SUPPORTED;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        uint8 c2Residency = 0;
        uint8 c3Residency = 0;

        // Write the C2 counter index to the southbridge PM index I/O port.
        status = Device::WriteIoPortUInt8(AmdLegacyCstateIndexPort, index);

        if (NT_SUCCESS(status))
        {
            // Read the selected C2 residency byte from the paired PM data I/O port.
            status = Device::ReadIoPortUInt8(AmdLegacyCstateDataPort, c2Residency);
        }

        if (NT_SUCCESS(status))
        {
            // Select the adjacent C3 counter while the global access guard prevents index-port interference.
            status = Device::WriteIoPortUInt8(AmdLegacyCstateIndexPort, static_cast<uint8>(index + 1));
        }

        if (NT_SUCCESS(status))
        {
            // Read the selected C3 residency byte from the paired PM data I/O port.
            status = Device::ReadIoPortUInt8(AmdLegacyCstateDataPort, c3Residency);
        }

        if (NT_SUCCESS(status))
        {
            packet->Value = static_cast<uint32>(c2Residency)
                          | (static_cast<uint32>(c3Residency) << 8);
            information = sizeof(CpuAmdLegacyCstateResidencyPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandlePcctRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // PCCT supplies the physical region; user mode may choose only an allowlisted subspace-relative slice.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuPcctReadPacket), sizeof(CpuPcctReadPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuPcctReadPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuPcctReadPacket))
         || !CpuAccessPolicy::IsPcctReadAllowed(*packet)
         || outputLength < sizeof(CpuPcctReadPacket)
         || packet->Length > outputLength - sizeof(CpuPcctReadPacket))
        {
            return STATUS_INVALID_PARAMETER;
        }

        uint64 baseAddress  = 0;
        uint64 regionLength = 0;

        // Load and parse the firmware PCCT to resolve the requested communications subspace's base address and length.
        status = FindPcctSubspace(packet->SubspaceIndex, baseAddress, regionLength);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        // Validate subtraction before base addition so neither the firmware region nor uint64 arithmetic can be
        // escaped.
        if (packet->RegionOffset > regionLength
         || packet->Length > regionLength - packet->RegionOffset
         || AddOverflows(baseAddress, packet->RegionOffset))
        {
            return STATUS_INVALID_PARAMETER;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Variable payload follows the fixed packet header in the shared METHOD_BUFFERED system buffer.
        auto output = static_cast<uint8*>(buffer) + sizeof(CpuPcctReadPacket);

        // Map and copy the validated slice of the firmware-described PCCT communications region.
        status = ReadPhysicalBlock(baseAddress + packet->RegionOffset, packet->Length, output);

        if (NT_SUCCESS(status))
        {
            packet->BytesReturned = packet->Length;
            information           = sizeof(CpuPcctReadPacket) + packet->Length;
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleTpmiPlr(void* buffer, uint32 inputLength, uint32 outputLength, bool clear, uint64& information)
    {
        // Resolve the PLR block from trusted PCI capability metadata rather than a caller-provided physical address.
        information = 0;

        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuTpmiPlrPacket), sizeof(CpuTpmiPlrPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuTpmiPlrPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuTpmiPlrPacket))
         || !CpuAccessPolicy::IsTpmiPlrAllowed(*packet, clear))
        {
            return STATUS_ACCESS_DENIED;
        }

        const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);

        // Read PCI identity and reject a TPMI target that is not an Intel function.
        status = ValidateIntelPciDevice(pciAddress, false);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        uint64 plrBase = 0;

        // Resolve the PLR register base through PCI capability reads.
        status = FindTpmiPlrBase(pciAddress, packet->PlrIndex, plrBase);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Poll and execute the PLR transaction through the resolved TPMI MMIO register block.
        status = ExecuteTpmiPlr(plrBase, packet->PlrIndex, clear, packet->TimeoutMicroseconds, packet->Value0, packet->Value1);

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuTpmiPlrPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelMchbarMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information)
    {
        // Derive the physical mailbox addresses from a validated host-bridge BAR and fixed register offsets.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuIntelMchbarMailboxPacket), sizeof(CpuIntelMchbarMailboxPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelMchbarMailboxPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelMchbarMailboxPacket))
         || !CpuAccessPolicy::IsIntelMchbarMailboxAllowed(*packet, write))
        {
            return STATUS_ACCESS_DENIED;
        }

        const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);
        uint64     mchbarBase = 0;

        // Read and validate the Intel host bridge's enabled MCHBAR from PCI configuration space.
        status = ReadMchbarBase(pciAddress, packet->BarRegister, mchbarBase);

        if (!NT_SUCCESS(status) || AddOverflows(mchbarBase, IntelMchbarMailboxCommandOffset))
        {
            return NT_SUCCESS(status) ? STATUS_INTEGER_OVERFLOW : status;
        }

        // Serialize data, command, polling, and result as one mailbox transaction.
        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Execute the command through the fixed data and command registers in the MCHBAR MMIO window.
        status = ExecutePhysicalMailbox(
            mchbarBase + IntelMchbarMailboxDataOffset,
            mchbarBase + IntelMchbarMailboxCommandOffset,
            packet->Command,
            packet->TimeoutMicroseconds,
            write,
            packet->Data,
            packet->Status);

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuIntelMchbarMailboxPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelPciMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information)
    {
        // PCI mailbox policy constrains the register pair and command before actual device identity is checked.
        information = 0;

        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuIntelPciMailboxPacket), sizeof(CpuIntelPciMailboxPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelPciMailboxPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelPciMailboxPacket))
         || !CpuAccessPolicy::IsIntelPciMailboxAllowed(*packet, write))
        {
            return STATUS_ACCESS_DENIED;
        }

        const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);

        // Read PCI identity and class fields to require a supported Intel PCU mailbox function.
        status = ValidateIntelPciMailboxDevice(pciAddress);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Execute the command through the validated PCI configuration data and command register pair.
        status = ExecutePciMailbox(
            pciAddress,
            packet->DataOffset,
            packet->CommandOffset,
            packet->Command,
            packet->TimeoutMicroseconds,
            write,
            packet->Data,
            packet->Status);

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuIntelPciMailboxPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelDmrMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information)
    {
        // Select a DRHD unit by validated DMAR-table index, never by an arbitrary user-supplied MMIO address.
        information = 0;
        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuIntelDmrMailboxPacket), sizeof(CpuIntelDmrMailboxPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelDmrMailboxPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelDmrMailboxPacket))
         || !CpuAccessPolicy::IsIntelDmrMailboxAllowed(*packet, write))
        {
            return STATUS_ACCESS_DENIED;
        }

        uint64 drhdBase = 0;

        // Firmware table parsing verifies the structure boundary before exposing its register base.
        status = FindDmarDrhd(packet->DrhdIndex, drhdBase);

        if (!NT_SUCCESS(status) || AddOverflows(drhdBase, IntelDmrMailboxCommandOffset))
        {
            return NT_SUCCESS(status) ? STATUS_INTEGER_OVERFLOW : status;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Execute the command through the fixed data and command registers in the selected DRHD MMIO window.
        status = ExecutePhysicalMailbox(
            drhdBase + IntelDmrMailboxDataOffset,
            drhdBase + IntelDmrMailboxCommandOffset,
            packet->Command,
            packet->TimeoutMicroseconds,
            write,
            packet->Data,
            packet->Status);

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuIntelDmrMailboxPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelMchbarRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        // Policy approves the host bridge, BAR slot, register offset, and scalar width as one tuple.
        information = 0;

        auto status = ValidateBuffer(buffer, inputLength, outputLength, sizeof(CpuIntelMchbarReadPacket), sizeof(CpuIntelMchbarReadPacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelMchbarReadPacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelMchbarReadPacket))
         || !CpuAccessPolicy::IsIntelMchbarReadAllowed(*packet))
        {
            return STATUS_ACCESS_DENIED;
        }

        const auto pciAddress = PciBusDevFunc(packet->Bus, packet->Device, packet->Function);
        uint64     mchbarBase = 0;

        // Read and validate the Intel host bridge's enabled MCHBAR from PCI configuration space.
        status = ReadMchbarBase(pciAddress, packet->BarRegister, mchbarBase);

        if (!NT_SUCCESS(status) || AddOverflows(mchbarBase, packet->RegisterOffset))
        {
            return NT_SUCCESS(status) ? STATUS_INTEGER_OVERFLOW : status;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        // Address overflow was rejected above; select the width-specific MMIO accessor for the final read.
        const uint64 address = mchbarBase + packet->RegisterOffset;

        if (packet->Width == sizeof(uint64))
        {
            // Map and read the allowlisted 64-bit MCHBAR register with volatile MMIO semantics.
            status = ReadPhysicalUInt64(address, packet->Value);
        }
        else
        {
            uint32 value = 0;

            // Map and read the allowlisted 32-bit MCHBAR register with volatile MMIO semantics.
            status = ReadPhysicalUInt32(address, value);

            packet->Value = value;
        }

        if (NT_SUCCESS(status))
        {
            information = sizeof(CpuIntelMchbarReadPacket);
        }

        return status;
    }

    /// <inheritdoc/>
    NTSTATUS HandleIntelPchTemperatureRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information)
    {
        information = 0;

        auto status = ValidateBuffer(
            buffer,
            inputLength,
            outputLength,
            sizeof(CpuIntelPchTemperaturePacket),
            sizeof(CpuIntelPchTemperaturePacket));

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        auto packet = static_cast<CpuIntelPchTemperaturePacket*>(buffer);

        if (!IsPacketHeaderValid(packet->Size, packet->Version, sizeof(CpuIntelPchTemperaturePacket))
         || packet->Raw != 0 || packet->DeviceID != 0 || packet->Route != 0 || packet->Reserved != 0)
        {
            return STATUS_INVALID_PARAMETER;
        }

        CpuAccessGuard accessGuard;

        if (!NT_SUCCESS(accessGuard.Status()))
        {
            return accessGuard.Status();
        }

        const auto location = GetIntelPchTemperatureLocation();

        if (location.Route == IntelPchTemperatureRoute::None)
        {
            return STATUS_NO_SUCH_DEVICE;
        }

        // Keep the verified location on reading errors. A read failure is not a different thermal source.
        uint32 raw = 0;
        status     = ReadIntelPchTemperature(location, raw);

        if (NT_SUCCESS(status))
        {
            packet->Raw      = raw;
            packet->DeviceID = static_cast<uint16>(location.Identity >> 16);
            packet->Route    = static_cast<uint8>(location.Route);
            information      = sizeof(CpuIntelPchTemperaturePacket);
        }

        return status;
    }
}
