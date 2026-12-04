// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <CPU/AmdSmuCommandPolicy.h>

#include <Limits.h>

/// <summary>
/// Defines hardware constants shared by CPU access execution and its access policy.
/// </summary>
namespace CpuAccessConstants
{
    /// <summary>
    /// Defines the architectural CPUID leaves used to identify a processor and its capabilities.
    /// </summary>
    constexpr uint32 CpuidVendorLeaf                             = 0x00000000;
    constexpr uint32 CpuidFeatureLeaf                            = 0x00000001;
    constexpr uint32 CpuidThermalPowerLeaf                       = 0x00000006;
    constexpr uint32 CpuidArchitecturalPerformanceMonitoringLeaf = 0x0000000A;
    constexpr uint32 CpuidMaximumExtendedLeaf                    = 0x80000000;

    /// <summary>
    /// Defines the CPUID result layout.
    /// </summary>
    constexpr uint32 CpuidRegisterCount = 4;
    constexpr uint32 CpuidEaxIndex      = 0;
    constexpr uint32 CpuidEbxIndex      = 1;
    constexpr uint32 CpuidEcxIndex      = 2;
    constexpr uint32 CpuidEdxIndex      = 3;

    /// <summary>
    /// Defines the masks and shifts used to decode a CPUID processor signature.
    /// </summary>
    constexpr uint32 CpuidSignatureBaseFamilyMask       = 0x0000000F;
    constexpr uint32 CpuidSignatureBaseModelMask        = 0x0000000F;
    constexpr uint32 CpuidSignatureExtendedFamilyMask   = 0x000000FF;
    constexpr uint32 CpuidSignatureExtendedModelMask    = 0x0000000F;
    constexpr uint32 CpuidSignatureSteppingMask         = 0x0000000F;
    constexpr uint32 CpuidSignatureBaseFamilyShift      = 8;
    constexpr uint32 CpuidSignatureBaseModelShift       = 4;
    constexpr uint32 CpuidSignatureExtendedFamilyShift  = 20;
    constexpr uint32 CpuidSignatureExtendedModelShift   = 16;
    constexpr uint32 CpuidExtendedFamilyEncoding        = 0x0F;
    constexpr uint32 CpuidPerformanceVersionMask        = 0x000000FF;
    constexpr uint32 CpuidFixedCounterCountMask         = 0x0000001F;

    /// <summary>
    /// Defines CPUID capability bits and their masks.
    /// </summary>
    constexpr uint32 CpuidTscFeatureBit                       = 4;
    constexpr uint32 CpuidMsrFeatureBit                       = 5;
    constexpr uint32 CpuidAperfMperfFeatureBit                = 0;
    constexpr uint32 CpuidDigitalThermalSensorFeatureBit      = 0;
    constexpr uint32 CpuidPackageThermalManagementFeatureBit  = 6;
    constexpr uint32 CpuidTscFeatureMask                      = 1u << CpuidTscFeatureBit;
    constexpr uint32 CpuidMsrFeatureMask                      = 1u << CpuidMsrFeatureBit;
    constexpr uint32 CpuidAperfMperfFeatureMask               = 1u << CpuidAperfMperfFeatureBit;
    constexpr uint32 CpuidDigitalThermalSensorFeatureMask     = 1u << CpuidDigitalThermalSensorFeatureBit;
    constexpr uint32 CpuidPackageThermalManagementFeatureMask = 1u << CpuidPackageThermalManagementFeatureBit;

    /// <summary>
    /// Defines the architectural maximum number of logical processors in one Windows processor group.
    /// </summary>
    constexpr uint32 MaximumProcessorNumberPerGroup = 64;

    /// <summary>
    /// Defines the register values returned by the CPUID vendor leaf for Intel and AMD processors.
    /// </summary>
    constexpr uint32 IntelVendorEbx = 0x756E6547;
    constexpr uint32 IntelVendorEdx = 0x49656E69;
    constexpr uint32 IntelVendorEcx = 0x6C65746E;
    constexpr uint32 AmdVendorEbx   = 0x68747541;
    constexpr uint32 AmdVendorEdx   = 0x69746E65;
    constexpr uint32 AmdVendorEcx   = 0x444D4163;

    /// <summary>
    /// Defines MSRs used both by request execution and by the access policy.
    /// </summary>
    constexpr uint32 MsrIa32Mperf                = 0x000000E7;
    constexpr uint32 MsrIa32Aperf                = 0x000000E8;
    constexpr uint32 MsrIa32Pmc0                 = 0x000000C1;
    constexpr uint32 MsrIa32PerfEventSelect0     = 0x00000186;
    constexpr uint32 MsrIntelOcMailbox           = 0x00000150;
    constexpr uint32 MsrIa32FixedCounter1        = 0x0000030A;
    constexpr uint32 MsrIa32FixedCounterControl  = 0x0000038D;
    constexpr uint32 MsrIa32PerfGlobalControl    = 0x0000038F;
    constexpr uint32 MsrIa32PerfGlobalInUse      = 0x00000392;
    constexpr uint32 MsrIntelBiosMailboxCommand  = 0x00000607;
    constexpr uint32 MsrIntelBiosMailboxData     = 0x00000608;
    constexpr uint32 MsrAmdPerformanceControl0   = 0xC0010000;
    constexpr uint32 MsrAmdPerformanceCounter0   = 0xC0010004;

    /// <summary>
    /// Defines the maximum time for a caller-controlled hardware polling operation.
    /// </summary>
    constexpr uint32 MaximumTimeoutMicroseconds = 1000000;

    /// <summary>
    /// Defines the size of the AMD FCH ACPI MMIO window.
    /// </summary>
    constexpr uint32 AmdFchMmioLength = 0x2000;

    /// <summary>
    /// Defines the number of contiguous argument registers in an AMD SMU mailbox layout.
    /// </summary>
    using AmdSmuCommandPolicy::AmdSmuMailboxArgumentRegisterCount;

    /// <summary>
    /// Represents one complete, known AMD SMU mailbox register layout.
    /// </summary>
    struct AmdSmuMailboxLayout
    {
        /// <summary>
        /// Stores the register that submits a firmware message.
        /// </summary>
        uint32 MessageRegister;

        /// <summary>
        /// Stores the register that reports firmware completion.
        /// </summary>
        uint32 ResponseRegister;

        /// <summary>
        /// Stores the contiguous argument and result registers used by the mailbox.
        /// </summary>
        uint32 ArgumentRegisters[AmdSmuMailboxArgumentRegisterCount];
    };

    /// <summary>
    /// Defines the indices of the known AMD SMU mailbox layouts.
    /// </summary>
    constexpr uint32 AmdSmuMailboxConfiguration0Index = 0;
    constexpr uint32 AmdSmuMailboxConfiguration1Index = 1;
    constexpr uint32 AmdSmuMailboxConfiguration2Index = 2;

    /// <summary>
    /// Defines all AMD SMU mailbox layouts accepted by CPU access and its policy.
    /// </summary>
    constexpr AmdSmuMailboxLayout AmdSmuMailboxLayouts[] =
    {
        {
            AmdSmuCommandPolicy::EarlyDesktopMailbox.MessageRegister,
            AmdSmuCommandPolicy::EarlyDesktopMailbox.ResponseRegister,
            { AmdSmuCommandPolicy::EarlyDesktopMailbox.ArgumentRegister, 0x03B10594, 0x03B10598, 0x03B1059C, 0x03B105A0, 0x03B105A4 },
        },
        {
            AmdSmuCommandPolicy::RsmuMessageRegister,
            AmdSmuCommandPolicy::RsmuResponseRegister,
            { AmdSmuCommandPolicy::RsmuArgumentRegister, 0x03B10A44, 0x03B10A48, 0x03B10A4C, 0x03B10A50, 0x03B10A54 },
        },
        {
            AmdSmuCommandPolicy::EarlyApuMailbox.MessageRegister,
            AmdSmuCommandPolicy::EarlyApuMailbox.ResponseRegister,
            { AmdSmuCommandPolicy::EarlyApuMailbox.ArgumentRegister, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C },
        },
    };
}
