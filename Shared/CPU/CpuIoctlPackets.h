// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stddef.h>
#include <stdint.h>

/// <summary>
/// Selects the processor clock source measured by either native backend.
/// </summary>
enum class CpuClockMeasurementKind : uint16_t
{
    /// <summary>
    /// Selects the timestamp counter CPU clock measurement kind option.
    /// </summary>
    TimestampCounter      = 0,

    /// <summary>
    /// Selects the APERF MPERF CPU clock measurement kind option.
    /// </summary>
    AperfMperf            = 1,

    /// <summary>
    /// Selects the Intel fixed counter CPU clock measurement kind option.
    /// </summary>
    IntelFixedCounter     = 2,

    /// <summary>
    /// Selects the AMD performance counter CPU clock measurement kind option.
    /// </summary>
    AmdPerformanceCounter = 3,

    /// <summary>
    /// Samples the architectural Intel last-level cache miss event.
    /// </summary>
    IntelLastLevelCacheMisses = 4,

    /// <summary>
    /// Measures non-halted cycles and samples COFVID on a legacy AMD processor during an active interval.
    /// </summary>
    AmdLegacyBusCalibration   = 5,

    /// <summary>
    /// Samples non-halted core cycles between successive Windows driver requests on AMD Family 10h.
    /// </summary>
    AmdFamily10EffectiveClock = 6,
};

/// <summary>
/// Selects a CPU register read, write, or clear operation.
/// </summary>
enum class CpuRegisterOperation : uint8_t
{
    /// <summary>
    /// Selects the read CPU register operation option.
    /// </summary>
    Read  = 0,

    /// <summary>
    /// Selects the write CPU register operation option.
    /// </summary>
    Write = 1,

    /// <summary>
    /// Selects the clear CPU register operation option.
    /// </summary>
    Clear = 2,
};

#pragma pack(push, 4)

/// <summary>
/// Identifies a logical processor by group and number.
/// </summary>
struct CpuLogicalProcessorTarget
{
    /// <summary>
    /// Carries the group value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t Group;

    /// <summary>
    /// Carries the number value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t Number;
};

static_assert(sizeof(CpuLogicalProcessorTarget) == 4, "Unexpected CPU target layout.");

/// <summary>
/// Carries a CPUID request and its returned registers.
/// </summary>
struct CpuCpuidPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t                    Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Version;

    /// <summary>
    /// Carries the target value exchanged through the driver I/O control contract.
    /// </summary>
    CpuLogicalProcessorTarget Target;

    /// <summary>
    /// Carries the leaf value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Leaf;

    /// <summary>
    /// Carries the subleaf value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Subleaf;

    /// <summary>
    /// Carries the eax value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Eax;

    /// <summary>
    /// Carries the EBX value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Ebx;

    /// <summary>
    /// Carries the ECX value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Ecx;

    /// <summary>
    /// Carries the EDX value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Edx;
};

static_assert(offsetof(CpuCpuidPacket, Target) == 8, "Unexpected CPUID target offset.");
static_assert(sizeof(CpuCpuidPacket) == 36, "Unexpected CPUID packet layout.");

/// <summary>
/// Carries a model-specific register transaction.
/// </summary>
struct CpuMsrPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t                    Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Version;

    /// <summary>
    /// Carries the target value exchanged through the driver I/O control contract.
    /// </summary>
    CpuLogicalProcessorTarget Target;

    /// <summary>
    /// Carries the register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Register;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Reserved;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t                    Value;
};

static_assert(sizeof(CpuMsrPacket) == 28, "Unexpected MSR packet layout.");

/// <summary>
/// Limits the number of registers in a single read-only MSR request.
/// </summary>
constexpr uint32_t CpuMsrReadBatchMaximumCount = 16;

/// <summary>
/// Frames a contiguous array of MSR read entries for one logical processor.
/// </summary>
struct CpuMsrReadBatchHeader
{
    /// <summary>
    /// Stores the combined header and entry size in bytes.
    /// </summary>
    uint32_t                  Size;

    /// <summary>
    /// Stores the CPU access protocol version.
    /// </summary>
    uint32_t                  Version;

    /// <summary>
    /// Identifies the processor shared by all entries.
    /// </summary>
    CpuLogicalProcessorTarget Target;

    /// <summary>
    /// Stores the number of entries immediately following this header.
    /// </summary>
    uint32_t                  Count;
};

/// <summary>
/// Carries one requested register and its individual read result.
/// </summary>
struct CpuMsrReadResult
{
    /// <summary>
    /// Identifies the model-specific register to read.
    /// </summary>
    uint32_t Register;

    /// <summary>
    /// Stores zero on success or the platform error code on failure.
    /// </summary>
    int32_t  StatusCode;

    /// <summary>
    /// Stores the register value on success or zero on failure.
    /// </summary>
    uint64_t Value;
};

static_assert(sizeof(CpuMsrReadBatchHeader) == 16, "Unexpected MSR batch header layout.");
static_assert(offsetof(CpuMsrReadResult, Value) == 8, "Unexpected MSR batch value offset.");
static_assert(sizeof(CpuMsrReadResult) == 16, "Unexpected MSR batch result layout.");

/// <summary>
/// Carries a processor clock measurement request and its results.
/// </summary>
struct CpuClockMeasurementPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t                    Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t                    Version;

    /// <summary>
    /// Carries the target value exchanged through the driver I/O control contract.
    /// </summary>
    CpuLogicalProcessorTarget Target;

    /// <summary>
    /// Carries the kind value exchanged through the driver I/O control contract.
    /// </summary>
    CpuClockMeasurementKind   Kind;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t                    Reserved;

    /// <summary>
    /// Supplies a timed sample's duration in microseconds. The Family 10h effective clock mode uses successive requests.
    /// </summary>
    uint32_t                    DurationMicroseconds;

    /// <summary>
    /// Carries the timestamp start value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t                    TimestampStart;

    /// <summary>
    /// Carries the timestamp end value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t                    TimestampEnd;

    /// <summary>
    /// Carries the counter start value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t                    CounterStart;

    /// <summary>
    /// Carries the counter end value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t                    CounterEnd;

    /// <summary>
    /// Carries the initial reference counter or the initial COFVID status for AMD legacy bus calibration.
    /// </summary>
    uint64_t                    ReferenceStart;

    /// <summary>
    /// Carries the final reference counter or the final COFVID status for AMD legacy bus calibration.
    /// </summary>
    uint64_t                    ReferenceEnd;

    /// <summary>
    /// Stores the measurement interval in nanoseconds, or zero while the Family 10h effective clock mode has no interval.
    /// </summary>
    uint64_t                    ElapsedNanoseconds;
};

static_assert(sizeof(CpuClockMeasurementPacket) == 76, "Unexpected clock packet layout.");
static_assert(offsetof(CpuClockMeasurementPacket, Kind) == 12, "Unexpected clock kind offset.");

/// <summary>
/// Carries an AMD system-management network register transaction.
/// </summary>
struct CpuAmdSmnPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Carries the host bridge index value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t HostBridgeIndex;

    /// <summary>
    /// Carries the register value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t Register;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t Value;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t Reserved;
};

static_assert(sizeof(CpuAmdSmnPacket) == 24, "Unexpected AMD SMN packet layout.");

/// <summary>
/// Carries an AMD FCH register transaction.
/// </summary>
struct CpuAmdFchPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t               Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t               Version;

    /// <summary>
    /// Carries the register value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t               Register;

    /// <summary>
    /// Carries the width value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t                Width;

    /// <summary>
    /// Carries the operation value exchanged through the driver I/O control contract.
    /// </summary>
    CpuRegisterOperation Operation;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t               Value;
};

static_assert(sizeof(CpuAmdFchPacket) == 16, "Unexpected AMD FCH packet layout.");

/// <summary>
/// Carries an AMD PCI configuration register transaction.
/// </summary>
struct CpuAmdPciConfigPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Function;

    /// <summary>
    /// Carries the width value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Width;

    /// <summary>
    /// Carries the offset value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t Offset;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t Reserved;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t Value;
};

static_assert(sizeof(CpuAmdPciConfigPacket) == 20, "Unexpected AMD PCI packet layout.");
static_assert(offsetof(CpuAmdPciConfigPacket, Value) == 16, "Unexpected AMD PCI value offset.");

/// <summary>
/// Returns a read-only Intel PCH temperature register and its recognized layout.
/// </summary>
struct CpuIntelPchTemperaturePacket
{
    /// <summary>
    /// Contains the packet size.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Contains the CPU access contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Receives the raw temperature register.
    /// </summary>
    uint32_t Raw;

    /// <summary>
    /// Receives the recognized Intel PCI device identifier.
    /// </summary>
    uint16_t DeviceID;

    /// <summary>
    /// Receives layout 1 for a thermal BAR or 2 for the fixed PWRM window.
    /// </summary>
    uint8_t Route;

    /// <summary>
    /// Reserved for future versions.
    /// </summary>
    uint8_t Reserved;
};

static_assert(sizeof(CpuIntelPchTemperaturePacket) == 16, "Unexpected Intel PCH temperature packet layout.");

/// <summary>
/// Carries an Intel memory-controller hub BAR register read.
/// </summary>
struct CpuIntelMchbarReadPacket
{
    /// <summary>
    /// Stores the number of items currently held by this instance.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Carries the version value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Carries the segment value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t Segment;

    /// <summary>
    /// Carries the bus value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Bus;

    /// <summary>
    /// Carries the device value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Device;

    /// <summary>
    /// Carries the function value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Function;

    /// <summary>
    /// Carries the BAR register value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  BarRegister;

    /// <summary>
    /// Carries the width value exchanged through the driver I/O control contract.
    /// </summary>
    uint8_t  Width;

    /// <summary>
    /// Carries the reserved value exchanged through the driver I/O control contract.
    /// </summary>
    uint16_t Reserved;

    /// <summary>
    /// Carries the register offset value exchanged through the driver I/O control contract.
    /// </summary>
    uint32_t RegisterOffset;

    /// <summary>
    /// Carries the value value exchanged through the driver I/O control contract.
    /// </summary>
    uint64_t Value;
};

static_assert(sizeof(CpuIntelMchbarReadPacket) == 32, "Unexpected MCHBAR packet layout.");
static_assert(offsetof(CpuIntelMchbarReadPacket, RegisterOffset) == 20, "Unexpected MCHBAR register offset.");
static_assert(offsetof(CpuIntelMchbarReadPacket, Value) == 24, "Unexpected MCHBAR value offset.");

#pragma pack(pop)
