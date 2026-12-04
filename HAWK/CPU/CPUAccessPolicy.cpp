// SPDX-License-Identifier: MPL-2.0

#include <CPU/CPUAccessPolicy.h>
#include <CPU/AmdLegacyHardware.h>
#include <CPU/AmdSmuCommandPolicy.h>
#include <CPU/AmdThermalHardware.h>
#include <CPU/CPUAccessConstants.h>
#include <Device.h>

#include <intrin.h>

#ifndef HAWK_ENABLE_CPU_PLATFORM_WRITES
/// <summary>
/// Defines the HAWK enable CPU platform writes preprocessor value used by the native driver.
/// </summary>
#define HAWK_ENABLE_CPU_PLATFORM_WRITES 1
#endif

using namespace CpuAccessConstants;
using namespace PciConfiguration;
using namespace AmdLegacyHardware;
using namespace AmdThermalHardware;

namespace
{
    /// <summary>
    /// Defines the fixed Intel family6 value used by the native driver.
    /// </summary>
    constexpr uint32 IntelFamily6                                = 0x06;

    /// <summary>
    /// Defines the fixed AMD minimum supported family value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMinimumSupportedFamily                   = 0x10;

    /// <summary>
    /// Identifies AMD Family 10h, whose performance counters require consecutive reads.
    /// </summary>
    constexpr uint32 AmdFamily10                                 = 0x10;

    /// <summary>
    /// Defines the fixed AMD zen minimum family value used by the native driver.
    /// </summary>
    constexpr uint32 AmdZenMinimumFamily                         = 0x17;

    /// <summary>
    /// Defines the fixed minimum fixed counter count for clock measurement value used by the native driver.
    /// </summary>
    constexpr uint32 MinimumFixedCounterCountForClockMeasurement = 2;

    /// <summary>
    /// Identifies the architectural LLC-miss event in the CPUID PMU availability vector.
    /// </summary>
    constexpr uint32 IntelLastLevelCacheMissEventIndex = 4;

    /// <summary>
    /// Identifies the minimum PMU event-vector length needed to inspect the LLC-miss bit.
    /// </summary>
    constexpr uint32 IntelLastLevelCacheMissEventVectorLength = IntelLastLevelCacheMissEventIndex + 1;

    /// <summary>
    /// Identifies the CPUID EAX field containing the number of general-purpose PMU counters.
    /// </summary>
    constexpr uint32 CpuidPerformanceCounterCountShift = 8;

    /// <summary>
    /// Identifies the CPUID EAX field containing the architectural event-vector length.
    /// </summary>
    constexpr uint32 CpuidPerformanceEventVectorLengthShift = 24;

    /// <summary>
    /// Selects the eight-bit CPUID PMU counter-count field.
    /// </summary>
    constexpr uint32 CpuidPerformanceCounterCountMask = 0xFFu;

    /// <summary>
    /// Defines the fixed maximum Intel turbo ratio value used by the native driver.
    /// </summary>
    constexpr uint8  MaximumIntelTurboRatio                      = 0x7F;

    /// <summary>
    /// Defines the fixed Intel turbo ratio field count value used by the native driver.
    /// </summary>
    constexpr uint32 IntelTurboRatioFieldCount                   = sizeof(uint64);

    /// <summary>
    /// Defines the fixed Intel turbo ratio field bit count value used by the native driver.
    /// </summary>
    constexpr uint32 IntelTurboRatioFieldBitCount                = 8;

    /// <summary>
    /// Defines the fixed Intel model sandy bridge value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelSandyBridge      = 0x2A;

    /// <summary>
    /// Defines the fixed Intel model sandy bridge x value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelSandyBridgeX     = 0x2D;

    /// <summary>
    /// Defines the fixed Intel model atom silvermont value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomSilvermont   = 0x37;

    /// <summary>
    /// Defines the fixed Intel model ivy bridge value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelIvyBridge        = 0x3A;

    /// <summary>
    /// Defines the fixed Intel model haswell value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelHaswell          = 0x3C;

    /// <summary>
    /// Defines the fixed Intel model broadwell value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelBroadwell        = 0x3D;

    /// <summary>
    /// Defines the fixed Intel model ivy bridge x value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelIvyBridgeX       = 0x3E;

    /// <summary>
    /// Defines the fixed Intel model haswell x value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelHaswellX         = 0x3F;

    /// <summary>
    /// Defines the fixed Intel model haswell l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelHaswellL         = 0x45;

    /// <summary>
    /// Defines the fixed Intel model haswell g value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelHaswellG         = 0x46;

    /// <summary>
    /// Defines the fixed Intel model broadwell g value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelBroadwellG       = 0x47;

    /// <summary>
    /// Defines the fixed Intel model skylake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelSkylakeL         = 0x4E;

    /// <summary>
    /// Defines the fixed Intel model broadwell x value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelBroadwellX       = 0x4F;

    /// <summary>
    /// Defines the fixed Intel model skylake x value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelSkylakeX         = 0x55;

    /// <summary>
    /// Defines the fixed Intel model broadwell d value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelBroadwellD       = 0x56;

    /// <summary>
    /// Defines the fixed Intel model atom goldmont value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomGoldmont     = 0x5C;

    /// <summary>
    /// Defines the fixed Intel model atom goldmont d value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomGoldmontD    = 0x5F;

    /// <summary>
    /// Defines the fixed Intel model cannon lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelCannonLakeL      = 0x66;

    /// <summary>
    /// Defines the fixed Intel model atom goldmont plus value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomGoldmontPlus = 0x7A;

    /// <summary>
    /// Defines the fixed Intel model ice lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelIceLake          = 0x7D;

    /// <summary>
    /// Defines the fixed Intel model ice lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelIceLakeL         = 0x7E;

    /// <summary>
    /// Defines the fixed Intel model atom tremont d value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomTremontD     = 0x86;

    /// <summary>
    /// Defines the fixed Intel model tiger lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelTigerLakeL       = 0x8C;

    /// <summary>
    /// Defines the fixed Intel model tiger lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelTigerLake        = 0x8D;

    /// <summary>
    /// Defines the fixed Intel model kaby lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelKabyLakeL        = 0x8E;

    /// <summary>
    /// Defines the fixed Intel model atom tremont value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomTremont      = 0x96;

    /// <summary>
    /// Defines the fixed Intel model alder lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAlderLake        = 0x97;

    /// <summary>
    /// Defines the fixed Intel model alder lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAlderLakeL       = 0x9A;

    /// <summary>
    /// Defines the fixed Intel model atom tremont l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomTremontL     = 0x9C;

    /// <summary>
    /// Defines the fixed Intel model kaby lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelKabyLake         = 0x9E;

    /// <summary>
    /// Defines the fixed Intel model comet lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelCometLake        = 0xA5;

    /// <summary>
    /// Defines the fixed Intel model comet lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelCometLakeL       = 0xA6;

    /// <summary>
    /// Defines the fixed Intel model meteor lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelMeteorLakeL      = 0xAA;

    /// <summary>
    /// Defines the fixed Intel model meteor lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelMeteorLake       = 0xAC;

    /// <summary>
    /// Defines the fixed Intel model arrow lake u value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelArrowLakeU       = 0xB5;

    /// <summary>
    /// Defines the fixed Intel model atom crestmont value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomCrestmont    = 0xB6;

    /// <summary>
    /// Defines the fixed Intel model raptor lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelRaptorLake       = 0xB7;

    /// <summary>
    /// Defines the fixed Intel model raptor lake p value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelRaptorLakeP      = 0xBA;

    /// <summary>
    /// Defines the fixed Intel model lunar lake m value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelLunarLakeM       = 0xBD;

    /// <summary>
    /// Defines the fixed Intel model atom gracemont value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelAtomGracemont    = 0xBE;

    /// <summary>
    /// Defines the fixed Intel model raptor lake s value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelRaptorLakeS      = 0xBF;

    /// <summary>
    /// Defines the fixed Intel model arrow lake h value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelArrowLakeH       = 0xC5;

    /// <summary>
    /// Defines the fixed Intel model arrow lake value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelArrowLake        = 0xC6;

    /// <summary>
    /// Defines the fixed Intel model panther lake l value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelPantherLakeL     = 0xCC;

    /// <summary>
    /// Defines the fixed Intel model emerald rapids x value used by the native driver.
    /// </summary>
    constexpr uint32 IntelModelEmeraldRapidsX   = 0xCF;

    /// <summary>
    /// Defines the fixed MSR timestamp counter value used by the native driver.
    /// </summary>
    constexpr uint32 MsrTimestampCounter                            = 0x00000010;

    /// <summary>
    /// Defines the fixed MSR Intel platform ID value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelPlatformID                             = 0x00000017;

    /// <summary>
    /// Defines Intel's PPIN enable-control MSR for read-only inventory access.
    /// </summary>
    constexpr uint32 MsrIntelPPINControl                            = 0x0000004E;

    /// <summary>
    /// Defines Intel's protected processor inventory number MSR.
    /// </summary>
    constexpr uint32 MsrIntelPPIN                                   = 0x0000004F;

    /// <summary>
    /// Defines AMD's PPIN enable-control MSR for read-only inventory access.
    /// </summary>
    constexpr uint32 MsrAmdPPINControl                              = 0xC00102F0;

    /// <summary>
    /// Defines AMD's protected processor inventory number MSR.
    /// </summary>
    constexpr uint32 MsrAmdPPIN                                     = 0xC00102F1;

    /// <summary>
    /// Defines the fixed MSR Intel platform info value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelPlatformInfo                           = 0x000000CE;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select0 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect0                        = 0x00000186;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select1 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect1                        = 0x00000187;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select2 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect2                        = 0x00000188;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select3 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect3                        = 0x00000189;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select4 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect4                        = 0x0000018A;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select5 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect5                        = 0x0000018B;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select6 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect6                        = 0x0000018C;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select7 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfEventSelect7                        = 0x0000018D;

    /// <summary>
    /// Defines the fixed MSR ia32 perf status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfStatus                              = 0x00000198;

    /// <summary>
    /// Defines the fixed MSR ia32 perf control value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfControl                             = 0x00000199;

    /// <summary>
    /// Defines the fixed MSR ia32 thermal status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32ThermalStatus                           = 0x0000019C;

    /// <summary>
    /// Defines the fixed MSR ia32 misc enable value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32MiscEnable                              = 0x000001A0;

    /// <summary>
    /// Defines the fixed MSR ia32 temperature target value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32TemperatureTarget                       = 0x000001A2;

    /// <summary>
    /// Defines the fixed MSR Intel turbo ratio limit value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelTurboRatioLimit                        = 0x000001AD;

    /// <summary>
    /// Defines the fixed MSR Intel turbo ratio limit1 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelTurboRatioLimit1                       = 0x000001AE;

    /// <summary>
    /// Defines the fixed MSR Intel turbo ratio limit2 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelTurboRatioLimit2                       = 0x000001AF;

    /// <summary>
    /// Defines the fixed MSR ia32 package thermal status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PackageThermalStatus                    = 0x000001B1;

    /// <summary>
    /// Defines the fixed MSR ia32 fixed counter0 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32FixedCounter0                           = 0x00000309;

    /// <summary>
    /// Defines the fixed MSR ia32 fixed counter2 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32FixedCounter2                           = 0x0000030B;

    /// <summary>
    /// Defines the fixed MSR ia32 perf global status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfGlobalStatus                        = 0x0000038E;

    /// <summary>
    /// Defines the fixed MSR ia32 perf global overflow control value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfGlobalOverflowControl               = 0x00000390;

    /// <summary>
    /// Defines the fixed MSR ia32 perf global status reset value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfGlobalStatusReset                   = 0x00000391;

    /// <summary>
    /// Defines the fixed MSR ia32 perf global status set value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfGlobalStatusSet                     = 0x00000392;

    /// <summary>
    /// Defines the fixed MSR ia32 perf global in use value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerfGlobalInUse                         = 0x00000393;

    /// <summary>
    /// Defines the fixed MSR ia32 pebs data configuration value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PebsDataConfiguration                   = 0x00000394;

    /// <summary>
    /// Defines the fixed MSR ia32 pebs load latency value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PebsLoadLatency                         = 0x00000395;

    /// <summary>
    /// Defines the fixed MSR ia32 pebs frontend value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PebsFrontend                            = 0x00000396;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register397 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister397        = 0x00000397;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register398 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister398        = 0x00000398;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register399 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister399        = 0x00000399;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register39 a value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister39A        = 0x0000039A;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register39 b value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister39B        = 0x0000039B;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register39 c value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister39C        = 0x0000039C;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register39 d value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister39D        = 0x0000039D;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register39 e value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister39E        = 0x0000039E;

    /// <summary>
    /// Defines the fixed MSR ia32 performance monitoring register39 f value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIa32PerformanceMonitoringRegister39F        = 0x0000039F;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b0 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B0 = 0x000003B0;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b1 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B1 = 0x000003B1;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b2 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B2 = 0x000003B2;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b3 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B3 = 0x000003B3;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b4 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B4 = 0x000003B4;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b5 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B5 = 0x000003B5;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b6 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B6 = 0x000003B6;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b7 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B7 = 0x000003B7;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b8 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B8 = 0x000003B8;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 b9 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3B9 = 0x000003B9;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 ba value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3BA = 0x000003BA;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 bb value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3BB = 0x000003BB;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 bc value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3BC = 0x000003BC;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 bd value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3BD = 0x000003BD;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 be value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3BE = 0x000003BE;

    /// <summary>
    /// Defines the fixed MSR Intel uncore performance monitoring register3 bf value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerformanceMonitoringRegister3BF = 0x000003BF;

    /// <summary>
    /// Defines the fixed MSR Intel core c3 residency value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelCoreC3Residency                        = 0x000003FC;

    /// <summary>
    /// Defines the fixed MSR Intel core c6 residency value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelCoreC6Residency                        = 0x000003FD;

    /// <summary>
    /// Defines the fixed MSR Intel core c7 residency value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelCoreC7Residency                        = 0x000003FE;

    /// <summary>
    /// Defines the fixed MSR Intel rapl power unit value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelRaplPowerUnit                          = 0x00000606;

    /// <summary>
    /// Defines the fixed MSR Intel package power limit value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelPackagePowerLimit                      = 0x00000610;

    /// <summary>
    /// Defines the fixed MSR Intel package energy status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelPackageEnergyStatus                    = 0x00000611;

    /// <summary>
    /// Defines the fixed MSR Intel dram energy status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelDramEnergyStatus                       = 0x00000619;

    /// <summary>
    /// Defines the fixed MSR Intel uncore perf status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelUncorePerfStatus                       = 0x00000621;

    /// <summary>
    /// Defines the fixed MSR Intel core energy status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelCoreEnergyStatus                       = 0x00000639;

    /// <summary>
    /// Defines the fixed MSR Intel graphics energy status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelGraphicsEnergyStatus                   = 0x00000641;

    /// <summary>
    /// Defines the fixed MSR Intel platform energy status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelPlatformEnergyStatus                   = 0x0000064D;

    /// <summary>
    /// Defines the fixed MSR Intel perf limit reasons value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelPerfLimitReasons                       = 0x0000064F;

    /// <summary>
    /// Defines the fixed MSR Intel core perf limit reasons value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelCorePerfLimitReasons                   = 0x00000690;

    /// <summary>
    /// Defines the fixed MSR Intel graphics perf limit reasons value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelGraphicsPerfLimitReasons               = 0x000006B0;

    /// <summary>
    /// Defines the fixed MSR Intel ring perf limit reasons value used by the native driver.
    /// </summary>
    constexpr uint32 MsrIntelRingPerfLimitReasons                   = 0x000006B1;

    /// <summary>
    /// Defines the fixed MSR AMD performance control1 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPerformanceControl1                      = 0xC0010001;

    /// <summary>
    /// Defines the fixed MSR AMD performance control2 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPerformanceControl2                      = 0xC0010002;

    /// <summary>
    /// Defines the fixed MSR AMD performance control3 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPerformanceControl3                      = 0xC0010003;

    /// <summary>
    /// Defines the fixed MSR AMD performance counter1 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPerformanceCounter1                      = 0xC0010005;

    /// <summary>
    /// Defines the fixed MSR AMD performance counter2 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPerformanceCounter2                      = 0xC0010006;

    /// <summary>
    /// Defines the fixed MSR AMD performance counter3 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPerformanceCounter3                      = 0xC0010007;

    /// <summary>
    /// Defines the fixed MSR AMD MPERF read only value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdMperfReadOnly                            = 0xC00000E7;

    /// <summary>
    /// Defines the fixed MSR AMD fid vid status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdFidVidStatus                             = 0xC0010042;

    /// <summary>
    /// Defines the fixed MSR AMD pstate0 value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPstate0                                  = 0xC0010064;

    /// <summary>
    /// Defines the fixed MSR AMD hardware pstate status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdHardwarePstateStatus                     = 0xC0010293;

    /// <summary>
    /// Defines the fixed MSR AMD rapl power unit value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdRaplPowerUnit                            = 0xC0010299;

    /// <summary>
    /// Defines the fixed MSR AMD core energy status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdCoreEnergyStatus                         = 0xC001029A;

    /// <summary>
    /// Defines the fixed MSR AMD package energy status value used by the native driver.
    /// </summary>
    constexpr uint32 MsrAmdPackageEnergyStatus                      = 0xC001029B;

    /// <summary>
    /// Defines the fixed MSR ia32 perf event select reserved mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIa32PerfEventSelectReservedMask    = 0xFFFFFFF000000000ull;

    /// <summary>
    /// Defines the fixed MSR ia32 fixed counter reserved mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIa32FixedCounterReservedMask       = 0xFFFF000000000000ull;

    /// <summary>
    /// Defines the fixed MSR ia32 perf control allowed mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIa32PerfControlAllowedMask         = 0x000000010000FFFFull;

    /// <summary>
    /// Defines the fixed MSR ia32 thermal status clear mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIa32ThermalStatusClearMask         = 0x000000000000AAAAull;

    /// <summary>
    /// Defines the fixed MSR ia32 misc enable allowed mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIa32MiscEnableAllowedMask          = 0x0000000002610000ull;

    /// <summary>
    /// Defines the fixed MSR ia32 fixed counter control allowed mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIa32FixedCounterControlAllowedMask = 0x0000000000000FFFull;

    /// <summary>
    /// Defines the fixed MSR ia32 perf global control allowed mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIa32PerfGlobalControlAllowedMask   = 0x00000007000000FFull;

    /// <summary>
    /// Defines the fixed MSR Intel package power limit allowed mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrIntelPackagePowerLimitAllowedMask  = 0x00FFFFFF00FFFFFFull;

    /// <summary>
    /// Defines the fixed MSR AMD performance control reserved mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrAmdPerformanceControlReservedMask  = 0xFFFFFFFF00000000ull;

    /// <summary>
    /// Defines the fixed MSR AMD performance counter reserved mask value used by the native driver.
    /// </summary>
    constexpr uint64 MsrAmdPerformanceCounterReservedMask  = 0xFFFF000000000000ull;

    /// <summary>
    /// Defines the fixed maximum pcct region offset value used by the native driver.
    /// </summary>
    constexpr uint32 MaximumPcctRegionOffset               = 0x01000000;

    /// <summary>
    /// Defines the fixed maximum pcct read length value used by the native driver.
    /// </summary>
    constexpr uint32 MaximumPcctReadLength                 = 0x4000;

    /// <summary>
    /// Defines the fixed AMD memory controller base value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerBase               = 0x00050000;

    /// <summary>
    /// Defines the fixed AMD memory controller stride value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerStride             = 0x00100000;

    /// <summary>
    /// Defines the fixed AMD memory controller probe count value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerProbeCount         = 16;

    /// <summary>
    /// Defines the fixed AMD memory controller ratio first offset value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerRatioFirstOffset   = 0x00000200;

    /// <summary>
    /// Defines the fixed AMD memory controller ratio last offset value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerRatioLastOffset    = 0x00000500;

    /// <summary>
    /// Defines the fixed AMD memory controller ratio offset step value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerRatioOffsetStep    = 0x00000100;

    /// <summary>
    /// Defines the fixed AMD memory controller clock control offset value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerClockControlOffset = 0x00000D6C;

    /// <summary>
    /// Defines the fixed AMD memory controller status offset value used by the native driver.
    /// </summary>
    constexpr uint32 AmdMemoryControllerStatusOffset       = 0x00000DF0;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout78 sensor0 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout78Sensor0Register              = 0x00059878;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout78 sensor1 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout78Sensor1Register              = 0x0005987C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor0 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor0Register               = 0x00059954;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor1 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor1Register               = 0x00059958;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor2 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor2Register               = 0x0005995C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor3 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor3Register               = 0x00059960;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor4 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor4Register               = 0x00059964;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor5 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor5Register               = 0x00059968;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor6 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor6Register               = 0x0005996C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature default sensor7 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureDefaultSensor7Register               = 0x00059970;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor0 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor0Register             = 0x000599F0;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor1 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor1Register             = 0x000599F4;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor2 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor2Register             = 0x000599F8;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor3 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor3Register             = 0x000599FC;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor4 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor4Register             = 0x00059A00;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor5 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor5Register             = 0x00059A04;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor6 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor6Register             = 0x00059A08;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor7 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor7Register             = 0x00059A0C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor8 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor8Register             = 0x00059A10;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor9 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor9Register             = 0x00059A14;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor10 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor10Register            = 0x00059A18;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor11 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor11Register            = 0x00059A1C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor12 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor12Register            = 0x00059A20;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor13 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor13Register            = 0x00059A24;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor14 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor14Register            = 0x00059A28;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout1 f0 sensor15 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout1F0Sensor15Register            = 0x00059A2C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor0 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor0Register             = 0x00059B00;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor1 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor1Register             = 0x00059B04;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor2 or308 sensor0 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor2Or308Sensor0Register = 0x00059B08;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor3 or308 sensor1 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor3Or308Sensor1Register = 0x00059B0C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor4 or308 sensor2 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor4Or308Sensor2Register = 0x00059B10;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor5 or308 sensor3 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor5Or308Sensor3Register = 0x00059B14;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor6 or308 sensor4 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor6Or308Sensor4Register = 0x00059B18;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor7 or308 sensor5 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor7Or308Sensor5Register = 0x00059B1C;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor8 or308 sensor6 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor8Or308Sensor6Register = 0x00059B20;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor9 or308 sensor7 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor9Or308Sensor7Register = 0x00059B24;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor10 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor10Register            = 0x00059B28;

    /// <summary>
    /// Defines the fixed AMD ccd temperature layout300 sensor11 register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdCcdTemperatureLayout300Sensor11Register            = 0x00059B2C;

    /// <summary>
    /// Defines the fixed AMD svi telemetry status register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdSviTelemetryStatusRegister                         = 0x0005A008;

    /// <summary>
    /// Defines the fixed AMD svi telemetry plane0 default register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdSviTelemetryPlane0DefaultRegister                  = 0x0005A00C;

    /// <summary>
    /// Defines the fixed AMD svi telemetry plane1 default register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdSviTelemetryPlane1DefaultRegister                  = 0x0005A010;

    /// <summary>
    /// Defines the fixed AMD svi telemetry plane0 threadripper register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdSviTelemetryPlane0ThreadripperRegister             = 0x0005A014;

    /// <summary>
    /// Defines the fixed AMD SMN initialization register value used by the native driver.
    /// </summary>
    constexpr uint32 AmdSmnInitializationRegister     = 0xD823000C;

    /// <summary>
    /// Defines the fixed AMD SMN initialization mode mask value used by the native driver.
    /// </summary>
    constexpr uint32 AmdSmnInitializationModeMask     = 0x3u;

    /// <summary>
    /// Defines the fixed AMD SMN initialization required mode value used by the native driver.
    /// </summary>
    constexpr uint32 AmdSmnInitializationRequiredMode = 1u;

    /// <summary>
    /// Defines the fixed Intel sideband telemetry port value used by the native driver.
    /// </summary>
    constexpr uint16 IntelSidebandTelemetryPort            = 0x04;

    /// <summary>
    /// Defines the fixed Intel sideband maximum telemetry register value used by the native driver.
    /// </summary>
    constexpr uint16 IntelSidebandMaximumTelemetryRegister = 0x02;

    /// <summary>
    /// Defines the only PCI segment containing the legacy Intel P2SB function.
    /// </summary>
    constexpr uint16 IntelP2sbSegment                       = 0;

    /// <summary>
    /// Defines the only PCI bus containing the legacy Intel P2SB function.
    /// </summary>
    constexpr uint8  IntelP2sbBus                           = 0;

    /// <summary>
    /// Defines the default Intel P2SB PCI device number.
    /// </summary>
    constexpr uint8  IntelP2sbDefaultDevice                 = 31;

    /// <summary>
    /// Defines the default Intel P2SB PCI function number.
    /// </summary>
    constexpr uint8  IntelP2sbDefaultFunction               = 1;

    /// <summary>
    /// Defines the Intel Goldmont and Goldmont Plus P2SB PCI device number.
    /// </summary>
    constexpr uint8  IntelP2sbGoldmontDevice                = 13;

    /// <summary>
    /// Defines the Intel Goldmont and Goldmont Plus P2SB PCI function number.
    /// </summary>
    constexpr uint8  IntelP2sbGoldmontFunction              = 0;

    /// <summary>
    /// Defines the fixed AMD FCH power management first register value used by the native driver.
    /// </summary>
    constexpr uint16 AmdFchPowerManagementFirstRegister = 0x0000;

    /// <summary>
    /// Defines the fixed AMD FCH power management last register value used by the native driver.
    /// </summary>
    constexpr uint16 AmdFchPowerManagementLastRegister  = 0x03FF;

    /// <summary>
    /// Defines the fixed AMD FCH power management end value used by the native driver.
    /// </summary>
    constexpr uint32 AmdFchPowerManagementEnd           = 0x0400;

    /// <summary>
    /// Defines the fixed AMD FCH clock control first register value used by the native driver.
    /// </summary>
    constexpr uint16 AmdFchClockControlFirstRegister    = 0x0E00;

    /// <summary>
    /// Defines the fixed AMD FCH clock control last register value used by the native driver.
    /// </summary>
    constexpr uint16 AmdFchClockControlLastRegister     = 0x0EFF;

    /// <summary>
    /// Defines the fixed AMD FCH clock control end value used by the native driver.
    /// </summary>
    constexpr uint32 AmdFchClockControlEnd              = 0x0F00;

    /// <summary>
    /// Defines the fixed Intel MCHBAR alternate BAR register value used by the native driver.
    /// </summary>
    constexpr uint8  IntelMchbarAlternateBarRegister                  = 0x44;

    /// <summary>
    /// Defines the fixed Intel MCHBAR primary BAR register value used by the native driver.
    /// </summary>
    constexpr uint8  IntelMchbarPrimaryBarRegister                    = 0x48;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel0 slot0 gear register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel0Slot0GearRegister     = 0x04088;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel0 slot1 gear register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel0Slot1GearRegister     = 0x04488;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel0 slot0 presence register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel0Slot0PresenceRegister = 0x0500C;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel0 slot1 presence register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel0Slot1PresenceRegister = 0x05010;

    /// <summary>
    /// Specifies the Comet Lake MCHBAR register for the GT slice activity counter.
    /// </summary>
    constexpr uint32 IntelMchbarCometLakeGTActivityRegister           = 0x05848;

    /// <summary>
    /// Specifies the Comet Lake MCHBAR register for the GT media activity counter.
    /// </summary>
    constexpr uint32 IntelMchbarCometLakeMediaActivityRegister        = 0x05858;

    /// <summary>
    /// Specifies the Comet Lake MCHBAR register containing the GT limit reasons.
    /// </summary>
    constexpr uint32 IntelMchbarCometLakeGTPerformanceLimitRegister   = 0x05900;

    /// <summary>
    /// Defines the fixed Intel MCHBAR memory clock ratio register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarMemoryClockRatioRegister              = 0x05918;

    /// <summary>
    /// Specifies the Comet Lake MCHBAR register containing the GT frequency and VID status.
    /// </summary>
    constexpr uint32 IntelMchbarCometLakeGTPerformanceRegister        = 0x05948;

    /// <summary>
    /// Specifies the Comet Lake MCHBAR register containing the GT temperature.
    /// </summary>
    constexpr uint32 IntelMchbarCometLakeGTTemperatureRegister        = 0x05980;

    /// <summary>
    /// Defines the fixed Intel MCHBAR memory clock div3 register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarMemoryClockDiv3Register               = 0x05E04;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x indexed gear0 register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXIndexedGear0Register          = 0x0E088;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x indexed gear1 register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXIndexedGear1Register          = 0x0E888;

    /// <summary>
    /// Defines the fixed Intel MCHBAR memory clock div3 register12910 value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarMemoryClockDiv3Register12910          = 0x12910;

    /// <summary>
    /// Defines the fixed Intel MCHBAR memory clock div3 register13 d10 value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarMemoryClockDiv3Register13D10          = 0x13D10;

    /// <summary>
    /// Defines the fixed Intel MCHBAR arrow lake memory clock register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarArrowLakeMemoryClockRegister          = 0x13D98;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel1 slot0 gear register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel1Slot0GearRegister     = 0x14088;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel1 slot1 gear register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel1Slot1GearRegister     = 0x14488;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel1 slot0 presence register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel1Slot0PresenceRegister = 0x1500C;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x channel1 slot1 presence register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXChannel1Slot1PresenceRegister = 0x15010;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x indexed gear2 register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXIndexedGear2Register          = 0x1E088;

    /// <summary>
    /// Defines the fixed Intel MCHBAR skylake x indexed gear3 register value used by the native driver.
    /// </summary>
    constexpr uint32 IntelMchbarSkylakeXIndexedGear3Register          = 0x1E888;

    /// <summary>
    /// Defines the fixed Intel PCI punit mailbox device value used by the native driver.
    /// </summary>
    constexpr uint8  IntelPciPunitMailboxDevice        = 30;

    /// <summary>
    /// Defines the fixed Intel PCI punit mailbox function value used by the native driver.
    /// </summary>
    constexpr uint8  IntelPciPunitMailboxFunction      = 1;

    /// <summary>
    /// Defines the fixed Intel PCI punit mailbox data offset value used by the native driver.
    /// </summary>
    constexpr uint16 IntelPciPunitMailboxDataOffset    = 0x00A0;

    /// <summary>
    /// Defines the fixed Intel PCI punit mailbox command offset value used by the native driver.
    /// </summary>
    constexpr uint16 IntelPciPunitMailboxCommandOffset = 0x00A4;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command01 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand01        = 0x01;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command02 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand02        = 0x02;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command04 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand04        = 0x04;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command05 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand05        = 0x05;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command0 a value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand0A        = 0x0A;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command10 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand10        = 0x10;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command12 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand12        = 0x12;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command16 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand16        = 0x16;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command18 value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand18        = 0x18;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command1 a value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand1A        = 0x1A;

    /// <summary>
    /// Defines the fixed Intel oc mailbox command2 a value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxCommand2A        = 0x2A;

    /// <summary>
    /// Defines the fixed Intel oc mailbox maximum domain value used by the native driver.
    /// </summary>
    constexpr uint8  IntelOcMailboxMaximumDomain    = 7;

    /// <summary>
    /// Defines the fixed Intel oc mailbox maximum parameter value used by the native driver.
    /// </summary>
    constexpr uint16 IntelOcMailboxMaximumParameter = 0x7FFF;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command0019 value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand0019 = 0x0019;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command0022 value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand0022 = 0x0022;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command002 e value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand002E = 0x002E;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command012 e value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand012E = 0x012E;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command022 e value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand022E = 0x022E;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command032 e value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand032E = 0x032E;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command0301 value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand0301 = 0x0301;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command055 e value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand055E = 0x055E;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command130 a value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand130A = 0x130A;

    /// <summary>
    /// Defines the fixed Intel BIOS mailbox command1237 value used by the native driver.
    /// </summary>
    constexpr uint16 IntelBiosMailboxCommand1237 = 0x1237;

    /// <summary>
    /// Defines the fixed dword alignment mask value used by the native driver.
    /// </summary>
    constexpr uint32 DwordAlignmentMask       = sizeof(uint32) - 1;

    /// <summary>
    /// Defines the fixed maximum pcct subspace count value used by the native driver.
    /// </summary>
    constexpr uint32 MaximumPcctSubspaceCount = 256;

    /// <summary>
    /// Defines the fixed maximum tpmi plr index value used by the native driver.
    /// </summary>
    constexpr uint8  MaximumTpmiPlrIndex      = 0x0F;

    /// <summary>
    /// Defines the fixed maximum dmar drhd count value used by the native driver.
    /// </summary>
    constexpr uint32 MaximumDmarDrhdCount     = 64;

    static_assert(
        sizeof(decltype(CpuAmdSmuPacket::Arguments)) / sizeof(uint32) == AmdSmuMailboxArgumentRegisterCount,
        "CpuAmdSmuPacket argument count does not match the SMU mailbox contract.");

    static_assert(
        sizeof(decltype(CpuAmdPmtReadPacket::ArgumentRegisters)) / sizeof(uint32) == AmdSmuMailboxArgumentRegisterCount,
        "CpuAmdPmtReadPacket argument count does not match the SMU mailbox contract.");

    /// <summary>
    /// Defines the supported CPU vendor values.
    /// </summary>
    enum class CpuVendor
    {
        /// <summary>
        /// Indicates that the CPU vendor value is unknown.
        /// </summary>
        Unknown,

        /// <summary>
        /// Selects the Intel CPU vendor option.
        /// </summary>
        Intel,

        /// <summary>
        /// Selects the AMD CPU vendor option.
        /// </summary>
        Amd,
    };

    /// <summary>
    /// Represents CPU info state used by the kernel driver.
    /// </summary>
    struct CpuInfo
    {
        /// <summary>
        /// Stores the vendor state associated with this instance.
        /// </summary>
        CpuVendor Vendor;

        /// <summary>
        /// Stores the maximum basic leaf state associated with this instance.
        /// </summary>
        uint32    MaximumBasicLeaf;

        /// <summary>
        /// Stores the maximum extended leaf state associated with this instance.
        /// </summary>
        uint32    MaximumExtendedLeaf;

        /// <summary>
        /// Stores the family state associated with this instance.
        /// </summary>
        uint32    Family;

        /// <summary>
        /// Stores the model state associated with this instance.
        /// </summary>
        uint32    Model;

        /// <summary>
        /// Stores the stepping state associated with this instance.
        /// </summary>
        uint32    Stepping;

        /// <summary>
        /// Stores the feature ECX state associated with this instance.
        /// </summary>
        uint32    FeatureEcx;

        /// <summary>
        /// Stores the feature EDX state associated with this instance.
        /// </summary>
        uint32    FeatureEdx;

        /// <summary>
        /// Stores the thermal eax state associated with this instance.
        /// </summary>
        uint32    ThermalEax;

        /// <summary>
        /// Stores the thermal ECX state associated with this instance.
        /// </summary>
        uint32    ThermalEcx;

        /// <summary>
        /// Stores the performance version state associated with this instance.
        /// </summary>
        uint32    PerformanceVersion;

        /// <summary>
        /// Stores the number of general-purpose architectural performance counters.
        /// </summary>
        uint32    PerformanceCounterCount;

        /// <summary>
        /// Stores the number of architectural event availability bits.
        /// </summary>
        uint32    PerformanceEventVectorLength;

        /// <summary>
        /// Stores architectural events reported as unavailable by CPUID.
        /// </summary>
        uint32    PerformanceUnavailableEvents;

        /// <summary>
        /// Stores the fixed counter count state associated with this instance.
        /// </summary>
        uint32    FixedCounterCount;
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
            GROUP_AFFINITY affinity = { 0 };
            affinity.Group          = target.Group;
            affinity.Mask           = 1ull << target.Number;

            // Move the system thread to the selected processor group so the following register instruction targets the requested CPU.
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
                // Restore the caller's original processor group and affinity after the policy hardware query.
                KeRevertToUserGroupAffinityThread(&_PreviousAffinity);
            }
        }

    private:
        /// <summary>
        /// Stores the previous affinity state associated with this instance.
        /// </summary>
        GROUP_AFFINITY _PreviousAffinity = { 0 };

        /// <summary>
        /// Stores the active state associated with this instance.
        /// </summary>
        bool           _Active;
    };

    /// <summary>
    /// Reads the processor identity and feature leaves on the current logical processor.
    /// </summary>
    /// <returns>The current processor's capabilities.</returns>
    CpuInfo ReadCurrentCpuInfo()
    {
        // Resolve the request against a known hardware contract; an unrecognized selector remains denied.
        CpuInfo result = { CpuVendor::Unknown };

        int registers[CpuidRegisterCount] = { 0 };

        // Read the vendor leaf on the selected logical processor and capture its maximum architectural leaf.
        __cpuidex(registers, CpuidVendorLeaf, 0);
        result.MaximumBasicLeaf = static_cast<uint32>(registers[CpuidEaxIndex]);
        const auto ebx          = static_cast<uint32>(registers[CpuidEbxIndex]);
        const auto edx          = static_cast<uint32>(registers[CpuidEdxIndex]);
        const auto ecx          = static_cast<uint32>(registers[CpuidEcxIndex]);

        if (ebx == IntelVendorEbx && edx == IntelVendorEdx && ecx == IntelVendorEcx)
        {
            result.Vendor = CpuVendor::Intel;
        }
        else if (ebx == AmdVendorEbx && edx == AmdVendorEdx && ecx == AmdVendorEcx)
        {
            result.Vendor = CpuVendor::Amd;
        }
        else
        {
            return result;
        }

        // Read the independently reported upper bound for extended CPUID leaves.
        __cpuidex(registers, CpuidMaximumExtendedLeaf, 0);
        result.MaximumExtendedLeaf = static_cast<uint32>(registers[CpuidEaxIndex]);

        if (result.MaximumBasicLeaf >= CpuidFeatureLeaf)
        {
            // Read the processor signature and base feature bits used by MSR and clock policy decisions.
            __cpuidex(registers, CpuidFeatureLeaf, 0);
            const auto   signature  = static_cast<uint32>(registers[CpuidEaxIndex]);
            const uint32 baseFamily = (signature >> CpuidSignatureBaseFamilyShift) & CpuidSignatureBaseFamilyMask;
            const uint32 baseModel  = (signature >> CpuidSignatureBaseModelShift) & CpuidSignatureBaseModelMask;

            result.Family = baseFamily == CpuidExtendedFamilyEncoding
                          ? baseFamily + ((signature >> CpuidSignatureExtendedFamilyShift) & CpuidSignatureExtendedFamilyMask)
                          : baseFamily;

            result.Model  = (baseFamily == IntelFamily6
                          || baseFamily == CpuidExtendedFamilyEncoding)
                          ? baseModel | (((signature >> CpuidSignatureExtendedModelShift) & CpuidSignatureExtendedModelMask) << CpuidSignatureBaseModelShift)
                          : baseModel;

            result.Stepping   = signature & CpuidSignatureSteppingMask;
            result.FeatureEcx = static_cast<uint32>(registers[CpuidEcxIndex]);
            result.FeatureEdx = static_cast<uint32>(registers[CpuidEdxIndex]);
        }

        if (result.MaximumBasicLeaf >= CpuidThermalPowerLeaf)
        {
            // Read thermal, package-temperature and APERF/MPERF capabilities before allowing those access paths.
            __cpuidex(registers, CpuidThermalPowerLeaf, 0);
            result.ThermalEax = static_cast<uint32>(registers[CpuidEaxIndex]);
            result.ThermalEcx = static_cast<uint32>(registers[CpuidEcxIndex]);
        }

        if (result.MaximumBasicLeaf >= CpuidArchitecturalPerformanceMonitoringLeaf)
        {
            // Read the PMU version and fixed-counter count required by fixed-counter clock measurements.
            __cpuidex(registers, CpuidArchitecturalPerformanceMonitoringLeaf, 0);

            result.PerformanceVersion           = static_cast<uint32>(registers[CpuidEaxIndex]) & CpuidPerformanceVersionMask;
            result.PerformanceCounterCount      = (static_cast<uint32>(registers[CpuidEaxIndex]) >> CpuidPerformanceCounterCountShift) & CpuidPerformanceCounterCountMask;
            result.PerformanceEventVectorLength = static_cast<uint32>(registers[CpuidEaxIndex]) >> CpuidPerformanceEventVectorLengthShift;
            result.PerformanceUnavailableEvents = static_cast<uint32>(registers[CpuidEbxIndex]);
            result.FixedCounterCount            = static_cast<uint32>(registers[CpuidEdxIndex]) & CpuidFixedCounterCountMask;
        }

        return result;
    }

    /// <summary>
    /// Reads the capabilities of a validated logical processor under its thread affinity.
    /// </summary>
    /// <param name="target">The processor to query.</param>
    /// <returns>The target processor's capabilities, or an unknown vendor for an invalid target.</returns>
    CpuInfo GetCpuInfo(const CpuLogicalProcessorTarget& target)
    {
        if (target.Group >= KeQueryActiveGroupCount()
         || target.Number >= KeQueryActiveProcessorCountEx(target.Group)
         || target.Number >= MaximumProcessorNumberPerGroup)
        {
            return CpuInfo { CpuVendor::Unknown };
        }

        ProcessorAffinityGuard guard(target);

        return ReadCurrentCpuInfo();
    }

    /// <summary>
    /// Retrieves current processor target.
    /// </summary>
    /// <returns>The value produced by get current processor target.</returns>
    CpuLogicalProcessorTarget GetCurrentProcessorTarget()
    {
        PROCESSOR_NUMBER processorNumber = { 0 };

        KeGetCurrentProcessorNumberEx(&processorNumber);

        CpuLogicalProcessorTarget target = { 0 };
        target.Group                     = processorNumber.Group;
        target.Number                    = processorNumber.Number;

        return target;
    }

    /// <summary>
    /// Determines whether the in range condition is satisfied.
    /// </summary>
    /// <param name="value">The value read from or written to the target.</param>
    /// <param name="first">The first used by the operation.</param>
    /// <param name="last">The last used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsInRange(uint32 value, uint32 first, uint32 last)
    {
        return value >= first && value <= last;
    }

    /// <summary>
    /// Determines whether the AMD memory controller SMN read allowed condition is satisfied.
    /// </summary>
    /// <param name="reg">The reg used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdMemoryControllerSmnReadAllowed(uint32 reg)
    {
        // Compare the requested SMN register with every allowlisted memory-controller probe window.
        for (uint32 index = 0; index < AmdMemoryControllerProbeCount; ++index)
        {
            const uint32 base = AmdMemoryControllerBase + index * AmdMemoryControllerStride;

            if (!IsInRange(reg, base, base + AmdMemoryControllerStatusOffset))
            {
                continue;
            }

            const uint32 offset = reg - base;

            if (offset == AmdMemoryControllerClockControlOffset
             || offset == AmdMemoryControllerStatusOffset)
            {
                return true;
            }

            return IsInRange(offset, AmdMemoryControllerRatioFirstOffset, AmdMemoryControllerRatioLastOffset)
                && ((offset - AmdMemoryControllerRatioFirstOffset) % AmdMemoryControllerRatioOffsetStep) == 0;
        }

        return false;
    }

    /// <summary>
    /// Determines whether the AMD thermal SMN read allowed condition is satisfied.
    /// </summary>
    /// <param name="reg">The reg used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdThermalSmnReadAllowed(uint32 reg)
    {
        // Thermal SMN access is an exact register allowlist because adjacent addresses may control the processor.
        switch (reg)
        {
            case AmdZenReportedTemperatureRegister:
            case AmdCcdTemperatureLayout78Sensor0Register:
            case AmdCcdTemperatureLayout78Sensor1Register:
            case AmdCcdTemperatureDefaultSensor0Register:
            case AmdCcdTemperatureDefaultSensor1Register:
            case AmdCcdTemperatureDefaultSensor2Register:
            case AmdCcdTemperatureDefaultSensor3Register:
            case AmdCcdTemperatureDefaultSensor4Register:
            case AmdCcdTemperatureDefaultSensor5Register:
            case AmdCcdTemperatureDefaultSensor6Register:
            case AmdCcdTemperatureDefaultSensor7Register:
            case AmdCcdTemperatureLayout1F0Sensor0Register:
            case AmdCcdTemperatureLayout1F0Sensor1Register:
            case AmdCcdTemperatureLayout1F0Sensor2Register:
            case AmdCcdTemperatureLayout1F0Sensor3Register:
            case AmdCcdTemperatureLayout1F0Sensor4Register:
            case AmdCcdTemperatureLayout1F0Sensor5Register:
            case AmdCcdTemperatureLayout1F0Sensor6Register:
            case AmdCcdTemperatureLayout1F0Sensor7Register:
            case AmdCcdTemperatureLayout1F0Sensor8Register:
            case AmdCcdTemperatureLayout1F0Sensor9Register:
            case AmdCcdTemperatureLayout1F0Sensor10Register:
            case AmdCcdTemperatureLayout1F0Sensor11Register:
            case AmdCcdTemperatureLayout1F0Sensor12Register:
            case AmdCcdTemperatureLayout1F0Sensor13Register:
            case AmdCcdTemperatureLayout1F0Sensor14Register:
            case AmdCcdTemperatureLayout1F0Sensor15Register:
            case AmdCcdTemperatureLayout300Sensor0Register:
            case AmdCcdTemperatureLayout300Sensor1Register:
            case AmdCcdTemperatureLayout300Sensor2Or308Sensor0Register:
            case AmdCcdTemperatureLayout300Sensor3Or308Sensor1Register:
            case AmdCcdTemperatureLayout300Sensor4Or308Sensor2Register:
            case AmdCcdTemperatureLayout300Sensor5Or308Sensor3Register:
            case AmdCcdTemperatureLayout300Sensor6Or308Sensor4Register:
            case AmdCcdTemperatureLayout300Sensor7Or308Sensor5Register:
            case AmdCcdTemperatureLayout300Sensor8Or308Sensor6Register:
            case AmdCcdTemperatureLayout300Sensor9Or308Sensor7Register:
            case AmdCcdTemperatureLayout300Sensor10Register:
            case AmdCcdTemperatureLayout300Sensor11Register:
            case AmdSviTelemetryStatusRegister:
            case AmdSviTelemetryPlane0DefaultRegister:
            case AmdSviTelemetryPlane1DefaultRegister:
            case AmdSviTelemetryPlane0ThreadripperRegister:
            case AmdFamily15ReportedTemperatureRegister:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the AMD SMU mailbox register set allowed condition is satisfied.
    /// </summary>
    /// <param name="messageRegister">The message register used by the operation.</param>
    /// <param name="responseRegister">The response register used by the operation.</param>
    /// <param name="argumentRegisters">The argument registers used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdSmuMailboxRegisterSetAllowed(
        uint32 messageRegister,
        uint32 responseRegister,
        const uint32 (&argumentRegisters)[AmdSmuMailboxArgumentRegisterCount])
    {
        // Compare every register against one shared immutable layout. This prevents execution and policy from
        // drifting apart if a future mailbox uses a non-contiguous argument window.
        for (uint32 layoutIndex = 0; layoutIndex < constArraySize(AmdSmuMailboxLayouts); ++layoutIndex)
        {
            const auto& layout = AmdSmuMailboxLayouts[layoutIndex];

            if (layout.MessageRegister != messageRegister || layout.ResponseRegister != responseRegister)
            {
                continue;
            }

            bool argumentsMatch = true;

            for (uint32 argumentIndex = 0; argumentIndex < AmdSmuMailboxArgumentRegisterCount; ++argumentIndex)
            {
                if (layout.ArgumentRegisters[argumentIndex] != argumentRegisters[argumentIndex])
                {
                    argumentsMatch = false;
                    break;
                }
            }

            return argumentsMatch;
        }

        return false;
    }

    /// <summary>
    /// Executes RDMSR on the current logical processor and converts processor faults into a denied policy result.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryReadMsrUnsafe(uint32 msr, uint64& value)
    {
        // Contain faults from privileged memory or register access so invalid hardware state becomes a controlled
        // failure.
        __try
        {
            // Read the current hardware value so write policy can verify that only explicitly allowed bits change.
            value = __readmsr(msr);

            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            value = 0;

            return false;
        }
    }

    /// <summary>
    /// Pins execution to a validated logical processor and reads an MSR for value-dependent policy evaluation.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool TryReadMsr(const CpuLogicalProcessorTarget& target, uint32 msr, uint64& value)
    {
        // Revalidate the live processor topology immediately before applying affinity for the MSR read.
        if (target.Group >= KeQueryActiveGroupCount()
         || target.Number >= KeQueryActiveProcessorCountEx(target.Group)
         || target.Number >= MaximumProcessorNumberPerGroup)
        {
            value = 0;

            return false;
        }

        ProcessorAffinityGuard guard(target);

        // Execute RDMSR while the requested processor affinity remains active.
        return TryReadMsrUnsafe(msr, value);
    }

    /// <summary>
    /// Performs the changes only allowed bits operation for the native driver.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <param name="allowedMask">The allowed mask used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ChangesOnlyAllowedBits(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value, uint64 allowedMask)
    {
        uint64 current = 0;

        return TryReadMsr(target, msr, current) && ((current ^ value) & ~allowedMask) == 0;
    }

    /// <summary>
    /// Performs the clears only allowed bits operation for the native driver.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <param name="allowedMask">The allowed mask used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool ClearsOnlyAllowedBits(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value, uint64 allowedMask)
    {
        uint64 current = 0;

        return TryReadMsr(target, msr, current)
            && ((current ^ value) & ~allowedMask) == 0
            && (value & allowedMask & ~current) == 0;
    }

    /// <summary>
    /// Determines whether the Intel rapl model condition is satisfied.
    /// </summary>
    /// <param name="model">The model used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelRaplModel(uint32 model)
    {
        switch (model)
        {
            case IntelModelSandyBridge:
            case IntelModelSandyBridgeX:
            case IntelModelAtomSilvermont:
            case IntelModelIvyBridge:
            case IntelModelHaswell:
            case IntelModelBroadwell:
            case IntelModelIvyBridgeX:
            case IntelModelHaswellX:
            case IntelModelHaswellL:
            case IntelModelHaswellG:
            case IntelModelBroadwellG:
            case IntelModelSkylakeL:
            case IntelModelBroadwellX:
            case IntelModelSkylakeX:
            case IntelModelBroadwellD:
            case IntelModelAtomGoldmont:
            case IntelModelAtomGoldmontD:
            case IntelModelCannonLakeL:
            case IntelModelAtomGoldmontPlus:
            case IntelModelIceLake:
            case IntelModelIceLakeL:
            case IntelModelAtomTremontD:
            case IntelModelTigerLakeL:
            case IntelModelTigerLake:
            case IntelModelKabyLakeL:
            case IntelModelAtomTremont:
            case IntelModelAlderLake:
            case IntelModelAlderLakeL:
            case IntelModelAtomTremontL:
            case IntelModelKabyLake:
            case IntelModelCometLake:
            case IntelModelCometLakeL:
            case IntelModelMeteorLakeL:
            case IntelModelMeteorLake:
            case IntelModelArrowLakeU:
            case IntelModelAtomCrestmont:
            case IntelModelRaptorLake:
            case IntelModelRaptorLakeP:
            case IntelModelLunarLakeM:
            case IntelModelAtomGracemont:
            case IntelModelRaptorLakeS:
            case IntelModelArrowLakeH:
            case IntelModelArrowLake:
            case IntelModelPantherLakeL:
            case IntelModelEmeraldRapidsX:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the Intel thermal MSR condition is satisfied.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelThermalMsr(uint32 msr)
    {
        return msr == MsrIa32ThermalStatus
            || msr == MsrIa32TemperatureTarget
            || msr == MsrIa32PackageThermalStatus;
    }

    /// <summary>
    /// Determines whether the Intel rapl MSR condition is satisfied.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelRaplMsr(uint32 msr)
    {
        switch (msr)
        {
            case MsrIntelRaplPowerUnit:
            case MsrIntelPackagePowerLimit:
            case MsrIntelPackageEnergyStatus:
            case MsrIntelDramEnergyStatus:
            case MsrIntelCoreEnergyStatus:
            case MsrIntelGraphicsEnergyStatus:
            case MsrIntelPlatformEnergyStatus:
            case MsrIntelPerfLimitReasons:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the performance monitoring MSR condition is satisfied.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsPerformanceMonitoringMsr(uint32 msr)
    {
        switch (msr)
        {
            case MsrIa32PerfEventSelect0:
            case MsrIa32PerfEventSelect1:
            case MsrIa32PerfEventSelect2:
            case MsrIa32PerfEventSelect3:
            case MsrIa32PerfEventSelect4:
            case MsrIa32PerfEventSelect5:
            case MsrIa32PerfEventSelect6:
            case MsrIa32PerfEventSelect7:
            case MsrIa32FixedCounter0:
            case MsrIa32FixedCounter1:
            case MsrIa32FixedCounter2:
            case MsrIa32FixedCounterControl:
            case MsrIa32PerfGlobalStatus:
            case MsrIa32PerfGlobalControl:
            case MsrIa32PerfGlobalOverflowControl:
            case MsrIa32PerfGlobalStatusReset:
            case MsrIa32PerfGlobalStatusSet:
            case MsrIa32PerfGlobalInUse:
            case MsrIa32PebsDataConfiguration:
            case MsrIa32PebsLoadLatency:
            case MsrIa32PebsFrontend:
            case MsrIa32PerformanceMonitoringRegister397:
            case MsrIa32PerformanceMonitoringRegister398:
            case MsrIa32PerformanceMonitoringRegister399:
            case MsrIa32PerformanceMonitoringRegister39A:
            case MsrIa32PerformanceMonitoringRegister39B:
            case MsrIa32PerformanceMonitoringRegister39C:
            case MsrIa32PerformanceMonitoringRegister39D:
            case MsrIa32PerformanceMonitoringRegister39E:
            case MsrIa32PerformanceMonitoringRegister39F:
            case MsrIntelUncorePerformanceMonitoringRegister3B0:
            case MsrIntelUncorePerformanceMonitoringRegister3B1:
            case MsrIntelUncorePerformanceMonitoringRegister3B2:
            case MsrIntelUncorePerformanceMonitoringRegister3B3:
            case MsrIntelUncorePerformanceMonitoringRegister3B4:
            case MsrIntelUncorePerformanceMonitoringRegister3B5:
            case MsrIntelUncorePerformanceMonitoringRegister3B6:
            case MsrIntelUncorePerformanceMonitoringRegister3B7:
            case MsrIntelUncorePerformanceMonitoringRegister3B8:
            case MsrIntelUncorePerformanceMonitoringRegister3B9:
            case MsrIntelUncorePerformanceMonitoringRegister3BA:
            case MsrIntelUncorePerformanceMonitoringRegister3BB:
            case MsrIntelUncorePerformanceMonitoringRegister3BC:
            case MsrIntelUncorePerformanceMonitoringRegister3BD:
            case MsrIntelUncorePerformanceMonitoringRegister3BE:
            case MsrIntelUncorePerformanceMonitoringRegister3BF:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the Intel read MSR condition is satisfied.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelReadMsr(uint32 msr)
    {
        switch (msr)
        {
            case MsrIntelPlatformID:
            case MsrIntelPlatformInfo:
            case MsrIa32PerfStatus:
            case MsrIa32ThermalStatus:
            case MsrIa32TemperatureTarget:
            case MsrIa32PackageThermalStatus:
            case MsrIntelCoreC3Residency:
            case MsrIntelCoreC6Residency:
            case MsrIntelCoreC7Residency:
            case MsrIntelRaplPowerUnit:
            case MsrIntelPackagePowerLimit:
            case MsrIntelPackageEnergyStatus:
            case MsrIntelDramEnergyStatus:
            case MsrIntelUncorePerfStatus:
            case MsrIntelCoreEnergyStatus:
            case MsrIntelGraphicsEnergyStatus:
            case MsrIntelPlatformEnergyStatus:
            case MsrIntelPerfLimitReasons:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the architectural read MSR condition is satisfied.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsArchitecturalReadMsr(uint32 msr)
    {
        return msr == MsrTimestampCounter
            || msr == MsrIa32Mperf
            || msr == MsrIa32Aperf;
    }

    /// <summary>
    /// Determines whether the AMD read MSR condition is satisfied.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdReadMsr(uint32 msr)
    {
        switch (msr)
        {
            case MsrAmdMperfReadOnly:
            case MsrAmdAperfReadOnly:
            case MsrAmdFidVidStatus:
            case MsrAmdPstate0:
            case MsrAmdCofVidStatus:
            case MsrAmdHardwareConfiguration:
            case MsrAmdHardwarePstateStatus:
            case MsrAmdRaplPowerUnit:
            case MsrAmdCoreEnergyStatus:
            case MsrAmdPackageEnergyStatus:
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the valid turbo ratio write condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsValidTurboRatioWrite(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value);

    /// <summary>
    /// Determines whether the Intel write MSR condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelWriteMsr(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value)
    {
        switch (msr)
        {
            case MsrIa32PerfEventSelect0:
            case MsrIa32PerfEventSelect1:
            case MsrIa32PerfEventSelect2:
            case MsrIa32PerfEventSelect3:
            case MsrIa32PerfEventSelect4:
            case MsrIa32PerfEventSelect5:
            case MsrIa32PerfEventSelect6:
            case MsrIa32PerfEventSelect7:
                return (value & MsrIa32PerfEventSelectReservedMask) == 0;
        }

        switch (msr)
        {
            case MsrIa32FixedCounter0:
            case MsrIa32FixedCounter1:
            case MsrIa32FixedCounter2:
                return (value & MsrIa32FixedCounterReservedMask) == 0;
        }

        switch (msr)
        {
            case MsrIa32PerfControl:
                return ChangesOnlyAllowedBits(target, msr, value, MsrIa32PerfControlAllowedMask);
            case MsrIa32ThermalStatus:
            case MsrIa32PackageThermalStatus:
                return ClearsOnlyAllowedBits(target, msr, value, MsrIa32ThermalStatusClearMask);
            case MsrIa32MiscEnable:
                return ChangesOnlyAllowedBits(target, msr, value, MsrIa32MiscEnableAllowedMask);
            case MsrIntelTurboRatioLimit:
            case MsrIntelTurboRatioLimit1:
            case MsrIntelTurboRatioLimit2:
                return IsValidTurboRatioWrite(target, msr, value);
            case MsrIa32FixedCounterControl:
                return (value & ~MsrIa32FixedCounterControlAllowedMask) == 0;
            case MsrIa32PerfGlobalControl:
                return (value & ~MsrIa32PerfGlobalControlAllowedMask) == 0;
            case MsrIntelPackagePowerLimit:
                return ChangesOnlyAllowedBits(target, msr, value, MsrIntelPackagePowerLimitAllowedMask);
            case MsrIntelPerfLimitReasons:
            case MsrIntelCorePerfLimitReasons:
            case MsrIntelGraphicsPerfLimitReasons:
            case MsrIntelRingPerfLimitReasons:
                return value == 0;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the valid turbo ratio write condition is satisfied.
    /// </summary>
    /// <param name="target">The logical processor or hardware target for the operation.</param>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsValidTurboRatioWrite(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value)
    {
        uint64 current = 0;

        if (!TryReadMsr(target, msr, current))
        {
            return false;
        }

        // Validate every packed turbo-ratio field against the target processor's writable limits.
        for (uint32 index = 0; index < IntelTurboRatioFieldCount; ++index)
        {
            const auto currentRatio   = static_cast<uint8>(current >> (index * IntelTurboRatioFieldBitCount));
            const auto requestedRatio = static_cast<uint8>(value   >> (index * IntelTurboRatioFieldBitCount));

            if (currentRatio != requestedRatio
             && (requestedRatio == 0 || requestedRatio > MaximumIntelTurboRatio))
            {
                return false;
            }
        }

        return true;
    }

    /// <summary>
    /// Determines whether the AMD write MSR condition is satisfied.
    /// </summary>
    /// <param name="msr">The MSR used by the operation.</param>
    /// <param name="value">The value read from or written to the target.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsAmdWriteMsr(uint32 msr, uint64 value)
    {
        switch (msr)
        {
            case MsrAmdPerformanceControl0:
            case MsrAmdPerformanceControl1:
            case MsrAmdPerformanceControl2:
            case MsrAmdPerformanceControl3:
                return (value & MsrAmdPerformanceControlReservedMask) == 0;
        }

        switch (msr)
        {
            case MsrAmdPerformanceCounter0:
            case MsrAmdPerformanceCounter1:
            case MsrAmdPerformanceCounter2:
            case MsrAmdPerformanceCounter3:
                return (value & MsrAmdPerformanceCounterReservedMask) == 0;
        }

        return false;
    }

    /// <summary>
    /// Evaluates the MSR read allowlist for the supplied processor capabilities.
    /// </summary>
    /// <param name="info">The capabilities of the processor that will execute the read.</param>
    /// <param name="msr">The requested register.</param>
    /// <returns>Whether the read is permitted.</returns>
    bool IsMsrReadAllowedForCpu(const CpuInfo& info, uint32 msr)
    {
        if (info.Vendor == CpuVendor::Unknown
         || (info.FeatureEdx & CpuidMsrFeatureMask) == 0)
        {
            return false;
        }

        if (msr == MsrTimestampCounter)
        {
            return (info.FeatureEdx & CpuidTscFeatureMask) != 0;
        }

        if (msr == MsrIa32Mperf || msr == MsrIa32Aperf)
        {
            return (info.ThermalEcx & CpuidAperfMperfFeatureMask) != 0;
        }

        // Reading PPIN is permitted only for the matching vendor. Its control register remains write-denied.
        if (msr == MsrIntelPPINControl || msr == MsrIntelPPIN)
        {
            return info.Vendor == CpuVendor::Intel;
        }

        if (msr == MsrAmdPPINControl || msr == MsrAmdPPIN)
        {
            return info.Vendor == CpuVendor::Amd;
        }

        if (info.Vendor == CpuVendor::Intel)
        {
            if (info.Family != IntelFamily6 || !IsIntelReadMsr(msr))
            {
                return false;
            }

            if (IsIntelThermalMsr(msr))
            {
                return msr == MsrIa32PackageThermalStatus
                     ? (info.ThermalEax & CpuidPackageThermalManagementFeatureMask) != 0
                     : (info.ThermalEax & CpuidDigitalThermalSensorFeatureMask) != 0;
            }

            if (IsIntelRaplMsr(msr))
            {
                return IsIntelRaplModel(info.Model);
            }

            if (IsPerformanceMonitoringMsr(msr))
            {
                return info.PerformanceVersion != 0;
            }

            return true;
        }

        if (info.Vendor != CpuVendor::Amd || !(IsArchitecturalReadMsr(msr) || IsAmdReadMsr(msr)))
        {
            return false;
        }

        if (msr == MsrAmdRaplPowerUnit
         || msr == MsrAmdCoreEnergyStatus
         || msr == MsrAmdPackageEnergyStatus)
        {
            return info.Family >= AmdZenMinimumFamily;
        }

        if (msr == MsrAmdMperfReadOnly || msr == MsrAmdAperfReadOnly)
        {
            return info.Family >= AmdZenMinimumFamily
                && (info.ThermalEcx & CpuidAperfMperfFeatureMask) != 0;
        }

        if (msr == MsrAmdPstate0 || msr == MsrAmdHardwarePstateStatus)
        {
            return info.Family >= AmdZenMinimumFamily;
        }

        if (msr == MsrAmdFidVidStatus)
        {
            return info.Family == 0x0F;
        }

        if (msr == MsrAmdCofVidStatus)
        {
            return info.Family >= 0x10 && info.Family <= 0x16;
        }

        if (msr == MsrAmdHardwareConfiguration)
        {
            return info.Family == 0x10;
        }

        return info.Family >= AmdMinimumSupportedFamily;
    }
}

namespace CpuAccessPolicy
{
    /// <inheritdoc/>
    bool IsMsrReadAllowed(const CpuLogicalProcessorTarget& target, uint32 msr)
    {
        return IsMsrReadAllowedForCpu(GetCpuInfo(target), msr);
    }

    /// <inheritdoc/>
    uint32 GetAllowedMsrReadMaskOnCurrentProcessor(const CpuMsrReadResult* entries, uint32 count, bool& useAmdFamily10CounterPair)
    {
        useAmdFamily10CounterPair = false;

        if (entries == nullptr || count == 0 || count > CpuMsrReadBatchMaximumCount)
        {
            return 0;
        }

        const auto info = ReadCurrentCpuInfo();
        uint32 allowed = 0;

        useAmdFamily10CounterPair = info.Vendor == CpuVendor::Amd && info.Family == AmdFamily10;

        // Apply the same register-specific policy to every entry using one capability sample.
        for (uint32 index = 0; index < count; ++index)
        {
            if (IsMsrReadAllowedForCpu(info, entries[index].Register))
            {
                allowed |= 1u << index;
            }
        }

        return allowed;
    }

    /// <inheritdoc/>
    bool IsMsrWriteAllowed(const CpuLogicalProcessorTarget& target, uint32 msr, uint64 value)
    {
        if (msr == MsrIntelOcMailbox
         || msr == MsrIntelBiosMailboxCommand
         || msr == MsrIntelBiosMailboxData)
        {
            return false;
        }

        const auto info = GetCpuInfo(target);

        if (info.Vendor == CpuVendor::Intel)
        {
            if (info.Family != IntelFamily6)
            {
                return false;
            }

            if (IsPerformanceMonitoringMsr(msr) && info.PerformanceVersion == 0)
            {
                return false;
            }

            return IsIntelWriteMsr(target, msr, value);
        }

        if (info.Vendor == CpuVendor::Amd)
        {
            return info.Family >= AmdMinimumSupportedFamily && IsAmdWriteMsr(msr, value);
        }

        return false;
    }

    /// <inheritdoc/>
    bool IsClockMeasurementAllowed(const CpuLogicalProcessorTarget& target, CpuClockMeasurementKind kind, bool& useAmdFamily10CounterPair)
    {
        const auto info = GetCpuInfo(target);

        useAmdFamily10CounterPair = kind == CpuClockMeasurementKind::AperfMperf
                                 && info.Vendor == CpuVendor::Amd
                                 && info.Family == AmdFamily10;

        // Each measurement mechanism requires different CPUID capabilities; hybrid-safe callers choose among them.
        switch (kind)
        {
            case CpuClockMeasurementKind::TimestampCounter:
                return (info.FeatureEdx & CpuidTscFeatureMask) != 0;
            case CpuClockMeasurementKind::AperfMperf:
            {
                return (info.FeatureEdx & CpuidMsrFeatureMask) != 0
                    && (info.ThermalEcx & CpuidAperfMperfFeatureMask) != 0;
            }
            case CpuClockMeasurementKind::IntelFixedCounter:
            {
                return info.Vendor == CpuVendor::Intel
                    && info.Family == IntelFamily6
                    && info.PerformanceVersion != 0
                    && info.FixedCounterCount >= MinimumFixedCounterCountForClockMeasurement;
            }
            case CpuClockMeasurementKind::IntelLastLevelCacheMisses:
            {
                // A set architectural availability bit explicitly means that LLC misses are unavailable.
                return info.Vendor == CpuVendor::Intel
                    && info.Family == IntelFamily6
                    && info.PerformanceVersion != 0
                    && info.PerformanceCounterCount != 0
                    && info.PerformanceEventVectorLength >= IntelLastLevelCacheMissEventVectorLength
                    && (info.PerformanceUnavailableEvents & (1u << IntelLastLevelCacheMissEventIndex)) == 0;
            }
            case CpuClockMeasurementKind::AmdPerformanceCounter:
            {
                return info.Vendor == CpuVendor::Amd
                    && info.Family >= AmdMinimumSupportedFamily
                    && (info.FeatureEdx & CpuidMsrFeatureMask) != 0;
            }
            case CpuClockMeasurementKind::AmdLegacyBusCalibration:
            {
                return info.Vendor == CpuVendor::Amd
                    && (info.FeatureEdx & (CpuidMsrFeatureMask | CpuidTscFeatureMask)) == (CpuidMsrFeatureMask | CpuidTscFeatureMask)
                    && IsAmdLegacyBusCalibrationFamily(info.Family);
            }
            case CpuClockMeasurementKind::AmdFamily10EffectiveClock:
            {
                return info.Vendor == CpuVendor::Amd
                    && info.Family == AmdFamily10
                    && (info.FeatureEdx & CpuidMsrFeatureMask) != 0;
            }
            default:
                return false;
        }
    }

    /// <inheritdoc/>
    bool IsIntelOcMailboxCommandAllowed(const CpuLogicalProcessorTarget& target, uint8 command, uint8 domain, uint16 parameter, bool write)
    {
        const auto info = GetCpuInfo(target);

        if (info.Vendor != CpuVendor::Intel
         || info.Family != IntelFamily6
         || !IsIntelRaplModel(info.Model)
         || domain > IntelOcMailboxMaximumDomain
         || parameter > IntelOcMailboxMaximumParameter)
        {
            return false;
        }

        switch (command)
        {
            case IntelOcMailboxCommand01:
            case IntelOcMailboxCommand02:
            case IntelOcMailboxCommand04:
            case IntelOcMailboxCommand05:
            case IntelOcMailboxCommand0A:
            case IntelOcMailboxCommand10:
            case IntelOcMailboxCommand12:
            case IntelOcMailboxCommand16:
            case IntelOcMailboxCommand18:
            case IntelOcMailboxCommand1A:
            case IntelOcMailboxCommand2A:
                return !write || HAWK_ENABLE_CPU_PLATFORM_WRITES != 0;
            default:
                return false;
        }
    }

    /// <summary>
    /// Determines whether the Intel BIOS mailbox command value allowed condition is satisfied.
    /// </summary>
    /// <param name="mailbox">The mailbox used by the operation.</param>
    /// <param name="command">The command or register identifier to process.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <returns>
    /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
    /// </returns>
    bool IsIntelBiosMailboxCommandValueAllowed(uint16 mailbox, uint16 command, bool write)
    {
        if (mailbox != 0)
        {
            return false;
        }

        switch (command)
        {
            case IntelBiosMailboxCommand0019:
            case IntelBiosMailboxCommand0022:
            case IntelBiosMailboxCommand002E:
            case IntelBiosMailboxCommand012E:
            case IntelBiosMailboxCommand022E:
            case IntelBiosMailboxCommand032E:
            case IntelBiosMailboxCommand0301:
            case IntelBiosMailboxCommand055E:
            case IntelBiosMailboxCommand130A:
            case IntelBiosMailboxCommand1237:
                return !write || HAWK_ENABLE_CPU_PLATFORM_WRITES != 0;
            default:
                return false;
        }
    }

    /// <inheritdoc/>
    bool IsIntelBiosMailboxCommandAllowed(const CpuLogicalProcessorTarget& target, uint16 mailbox, uint16 command, bool write)
    {
        const auto info = GetCpuInfo(target);

        return info.Vendor == CpuVendor::Intel
            && info.Family == IntelFamily6
            && IsIntelRaplModel(info.Model)
            && IsIntelBiosMailboxCommandValueAllowed(mailbox, command, write);
    }

    /// <inheritdoc/>
    bool IsIntelSidebandRegisterAllowed(
        const CpuLogicalProcessorTarget& target,
        uint16 segment,
        uint8 bus,
        uint8 device,
        uint8 function,
        uint16 port,
        uint16 reg,
        uint8 length)
    {
        const auto info = GetCpuInfo(target);

        if (info.Vendor != CpuVendor::Intel
         || info.Family != IntelFamily6
         || !IsIntelRaplModel(info.Model)
         || segment != IntelP2sbSegment
         || bus != IntelP2sbBus
         || port != IntelSidebandTelemetryPort
         || reg > IntelSidebandMaximumTelemetryRegister
         || length != sizeof(uint32))
        {
            return false;
        }

        const auto usesGoldmontLocation = info.Model == IntelModelAtomGoldmont
                                       || info.Model == IntelModelAtomGoldmontPlus;

        return usesGoldmontLocation
             ? device == IntelP2sbGoldmontDevice && function == IntelP2sbGoldmontFunction
             : device == IntelP2sbDefaultDevice  && function == IntelP2sbDefaultFunction;
    }

    /// <inheritdoc/>
    bool IsAmdSmnReadAllowed(uint32 reg)
    {
        return IsAmdMemoryControllerSmnReadAllowed(reg)
            || IsAmdThermalSmnReadAllowed(reg)
            || reg == AmdSmnInitializationRegister;
    }

    /// <inheritdoc/>
    bool IsAmdSmnWriteRequestAllowed(uint32 reg, uint32 value)
    {
        return HAWK_ENABLE_CPU_PLATFORM_WRITES != 0
            && reg == AmdSmnInitializationRegister
            && (value & AmdSmnInitializationModeMask) == AmdSmnInitializationRequiredMode;
    }

    /// <inheritdoc/>
    bool IsAmdSmnWriteChangeAllowed(uint32 currentValue, uint32 value)
    {
        return ((currentValue ^ value) & ~AmdSmnInitializationModeMask) == 0;
    }

    /// <inheritdoc/>
    bool IsAmdSmuRegisterAllowed(uint32 reg)
    {
        // Expose only complete, shared mailbox layouts; arbitrary SMU register access is unsafe.
        for (uint32 layoutIndex = 0; layoutIndex < constArraySize(AmdSmuMailboxLayouts); ++layoutIndex)
        {
            const auto& layout = AmdSmuMailboxLayouts[layoutIndex];

            if (reg == layout.MessageRegister || reg == layout.ResponseRegister)
            {
                return true;
            }

            for (uint32 argumentIndex = 0; argumentIndex < AmdSmuMailboxArgumentRegisterCount; ++argumentIndex)
            {
                if (reg == layout.ArgumentRegisters[argumentIndex])
                {
                    return true;
                }
            }
        }

        return false;
    }

    /// <inheritdoc/>
    bool IsAmdSmuCommandAllowed(const CpuAmdSmuPacket& packet)
    {
        const auto info = GetCpuInfo(GetCurrentProcessorTarget());

        return info.Vendor == CpuVendor::Amd
            && AmdSmuCommandPolicy::IsRawCommandAllowed(info.Family, info.Model, packet);
    }

    /// <inheritdoc/>
    bool IsAmdPmtReadAllowed(const CpuAmdPmtReadPacket& packet)
    {
        const auto info = GetCpuInfo(GetCurrentProcessorTarget());

        // Check the AMD vendor, PCI address fields and supported mailbox tuple.
        if (info.Vendor != CpuVendor::Amd
         || packet.Device >= DeviceCount
         || packet.Function >= FunctionCount
         || packet.Reserved != 0
         || packet.AddressMessage == 0
         || !IsAmdSmuMailboxRegisterSetAllowed(packet.MessageRegister, packet.ResponseRegister, packet.ArgumentRegisters)
         || (packet.MessageRegister & DwordAlignmentMask) != 0
         || (packet.ResponseRegister & DwordAlignmentMask) != 0)
        {
            return false;
        }

        // Check every argument register for allowlist membership and dword alignment.
        for (uint32 index = 0; index < AmdSmuMailboxArgumentRegisterCount; ++index)
        {
            if (!IsAmdSmuRegisterAllowed(packet.ArgumentRegisters[index])
             || (packet.ArgumentRegisters[index] & DwordAlignmentMask) != 0)
            {
                return false;
            }
        }

        return AmdSmuCommandPolicy::IsPmtProfileAllowed(info.Family, info.Model, packet);
    }

    /// <inheritdoc/>
    bool IsAmdFchRegisterAllowed(uint16 reg, uint8 width, bool write)
    {
        if (GetCpuInfo(GetCurrentProcessorTarget()).Vendor != CpuVendor::Amd
         || (width != sizeof(uint8) && width != sizeof(uint16) && width != sizeof(uint32)))
        {
            return false;
        }

        const auto end = static_cast<uint32>(reg) + width;

        if (end > AmdFchMmioLength)
        {
            return false;
        }

        const auto clockControl    = IsInRange(reg, AmdFchClockControlFirstRegister   , AmdFchClockControlLastRegister   ) && end <= AmdFchClockControlEnd;
        const auto powerManagement = IsInRange(reg, AmdFchPowerManagementFirstRegister, AmdFchPowerManagementLastRegister) && end <= AmdFchPowerManagementEnd;

        return (clockControl || powerManagement) && (!write || HAWK_ENABLE_CPU_PLATFORM_WRITES != 0);
    }

    /// <inheritdoc/>
    bool IsPcctReadAllowed(const CpuPcctReadPacket& packet)
    {
        return packet.SubspaceIndex < MaximumPcctSubspaceCount
            && packet.Length > 0
            && packet.Length <= MaximumPcctReadLength
            && packet.RegionOffset <= MaximumPcctRegionOffset
            && packet.Length <= MaximumPcctRegionOffset - packet.RegionOffset;
    }

    /// <inheritdoc/>
    bool IsTpmiPlrAllowed(const CpuTpmiPlrPacket& packet, bool clear)
    {
        if (packet.Segment != 0
         || packet.Device >= DeviceCount
         || packet.Function >= FunctionCount
         || packet.PlrIndex > MaximumTpmiPlrIndex)
        {
            return false;
        }

        if (packet.TimeoutMicroseconds > MaximumTimeoutMicroseconds)
        {
            return false;
        }

        return !clear || HAWK_ENABLE_CPU_PLATFORM_WRITES != 0;
    }

    /// <inheritdoc/>
    bool IsIntelMchbarMailboxAllowed(const CpuIntelMchbarMailboxPacket& packet, bool write)
    {
        return packet.Segment == 0
            && packet.Device < DeviceCount
            && packet.Function < FunctionCount
            && (packet.BarRegister == IntelMchbarAlternateBarRegister
            || packet.BarRegister == IntelMchbarPrimaryBarRegister)
            && packet.Command <= MAXUSHORT
            && packet.TimeoutMicroseconds <= MaximumTimeoutMicroseconds
            && GetCpuInfo(GetCurrentProcessorTarget()).Vendor == CpuVendor::Intel
            && IsIntelBiosMailboxCommandValueAllowed(packet.Mailbox, static_cast<uint16>(packet.Command), write);
    }

    /// <inheritdoc/>
    bool IsIntelMchbarReadAllowed(const CpuIntelMchbarReadPacket& packet)
    {
        if (packet.Segment != 0
         || packet.Device >= DeviceCount
         || packet.Function >= FunctionCount
         || (packet.BarRegister != IntelMchbarAlternateBarRegister
         && packet.BarRegister != IntelMchbarPrimaryBarRegister))
        {
            return false;
        }

        const auto cpu = GetCpuInfo(GetCurrentProcessorTarget());

        if (cpu.Vendor != CpuVendor::Intel)
        {
            return false;
        }

        // Restrict GT status and counters to the primary MCHBAR on a Comet Lake host bridge.
        const bool cometLakeHostBridge = packet.Bus == 0
            && packet.Device == 0
            && packet.Function == 0
            && packet.BarRegister == IntelMchbarPrimaryBarRegister
            && cpu.Family == IntelFamily6
            && (cpu.Model == IntelModelCometLake || cpu.Model == IntelModelCometLakeL);

        switch (packet.RegisterOffset)
        {
            case IntelMchbarCometLakeGTActivityRegister:
            case IntelMchbarCometLakeMediaActivityRegister:
                return cometLakeHostBridge && packet.Width == sizeof(uint64);
            case IntelMchbarCometLakeGTPerformanceLimitRegister:
            case IntelMchbarCometLakeGTPerformanceRegister:
            case IntelMchbarCometLakeGTTemperatureRegister:
                return cometLakeHostBridge && packet.Width == sizeof(uint32);
            case IntelMchbarSkylakeXChannel0Slot0GearRegister:
            case IntelMchbarSkylakeXChannel0Slot1GearRegister:
            case IntelMchbarSkylakeXChannel0Slot0PresenceRegister:
            case IntelMchbarSkylakeXChannel0Slot1PresenceRegister:
            case IntelMchbarMemoryClockRatioRegister:
            case IntelMchbarMemoryClockDiv3Register:
            case IntelMchbarSkylakeXIndexedGear0Register:
            case IntelMchbarSkylakeXIndexedGear1Register:
            case IntelMchbarMemoryClockDiv3Register12910:
            case IntelMchbarMemoryClockDiv3Register13D10:
            case IntelMchbarArrowLakeMemoryClockRegister:
            case IntelMchbarSkylakeXChannel1Slot0GearRegister:
            case IntelMchbarSkylakeXChannel1Slot1GearRegister:
            case IntelMchbarSkylakeXChannel1Slot0PresenceRegister:
            case IntelMchbarSkylakeXChannel1Slot1PresenceRegister:
            case IntelMchbarSkylakeXIndexedGear2Register:
            case IntelMchbarSkylakeXIndexedGear3Register:
                return packet.Width == sizeof(uint32);
            default:
                return false;
        }
    }

    /// <inheritdoc/>
    bool IsIntelPciMailboxAllowed(const CpuIntelPciMailboxPacket& packet, bool write)
    {
        // Intel assigns the package-local bus dynamically, but the PUNIT
        // configuration mailbox is exposed only by device 30, function 1.
        return packet.Segment == 0
            && packet.Device == IntelPciPunitMailboxDevice
            && packet.Function == IntelPciPunitMailboxFunction
            && packet.Reserved == 0
            && packet.Reserved2 == 0
            && packet.DataOffset == IntelPciPunitMailboxDataOffset
            && packet.CommandOffset == IntelPciPunitMailboxCommandOffset
            && packet.Command <= MAXUSHORT
            && packet.TimeoutMicroseconds <= MaximumTimeoutMicroseconds
            && GetCpuInfo(GetCurrentProcessorTarget()).Vendor == CpuVendor::Intel
            && IsIntelBiosMailboxCommandValueAllowed(packet.Mailbox, static_cast<uint16>(packet.Command), write);
    }

    /// <inheritdoc/>
    bool IsIntelDmrMailboxAllowed(const CpuIntelDmrMailboxPacket& packet, bool write)
    {
        return packet.DrhdIndex < MaximumDmarDrhdCount
            && packet.Command <= MAXUSHORT
            && packet.TimeoutMicroseconds <= MaximumTimeoutMicroseconds
            && GetCpuInfo(GetCurrentProcessorTarget()).Vendor == CpuVendor::Intel
            && IsIntelBiosMailboxCommandValueAllowed(packet.Mailbox, static_cast<uint16>(packet.Command), write);
    }
}
