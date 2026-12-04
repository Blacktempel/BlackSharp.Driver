// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "AmdGpuMemoryTemperature.h"
#include "NvidiaGpuMemoryTemperature.h"

#pragma pack(push, 4)

/// <summary>
/// Carries the six supported NVIDIA thermal registers across the native boundary.
/// </summary>
struct NvidiaGpuThermalRegisterPacket
{
    /// <summary>
    /// Specifies the caller's packet capacity in bytes.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Identifies the packet contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Identifies the adapter's PCI segment.
    /// </summary>
    uint16_t Segment;

    /// <summary>
    /// Identifies the adapter's PCI bus.
    /// </summary>
    uint8_t Bus;

    /// <summary>
    /// Identifies the adapter's PCI device.
    /// </summary>
    uint8_t Device;

    /// <summary>
    /// Identifies the adapter's PCI function.
    /// </summary>
    uint8_t Function;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint8_t Reserved;

    /// <summary>
    /// Receives the raw values of the six thermal channels.
    /// </summary>
    uint32_t HotSpotRaw[6];
};

static_assert(sizeof(NvidiaGpuThermalRegisterPacket) == 40, "Unexpected NVIDIA thermal packet layout.");
static_assert(offsetof(NvidiaGpuThermalRegisterPacket, HotSpotRaw) == 16, "Unexpected NVIDIA thermal register offset.");

/// <summary>
/// Carries NVIDIA memory-temperature topology and sensor values.
/// </summary>
struct NvidiaGpuMemoryTemperaturePacket
{
    /// <summary>
    /// Specifies the caller's packet capacity in bytes.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Identifies the packet contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Identifies the adapter's PCI segment.
    /// </summary>
    uint16_t Segment;

    /// <summary>
    /// Identifies the adapter's PCI bus.
    /// </summary>
    uint8_t Bus;

    /// <summary>
    /// Identifies the adapter's PCI device.
    /// </summary>
    uint8_t Device;

    /// <summary>
    /// Identifies the adapter's PCI function.
    /// </summary>
    uint8_t Function;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint8_t Reserved0;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint16_t Reserved1;

    /// <summary>
    /// Describes the physical position of the logical sensor slots.
    /// </summary>
    uint32_t Topology;

    /// <summary>
    /// Reports the number of logical temperature slots.
    /// </summary>
    uint32_t SensorCount;

    /// <summary>
    /// Receives temperatures or unavailable sentinels in physical order.
    /// </summary>
    int32_t Temperatures[NvidiaGpuMemoryTemperature::SensorCount];
};

static_assert(sizeof(NvidiaGpuMemoryTemperaturePacket) == 216, "Unexpected NVIDIA memory-temperature packet layout.");
static_assert(offsetof(NvidiaGpuMemoryTemperaturePacket, Topology) == 16, "Unexpected NVIDIA topology offset.");
static_assert(offsetof(NvidiaGpuMemoryTemperaturePacket, Temperatures) == 24, "Unexpected NVIDIA temperature offset.");

/// <summary>
/// Carries one allowlisted NVIDIA I2C register read.
/// </summary>
struct NvidiaGpuI2CReadPacket
{
    /// <summary>
    /// Specifies the caller's packet capacity in bytes.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Identifies the packet contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Identifies the adapter's PCI segment.
    /// </summary>
    uint16_t Segment;

    /// <summary>
    /// Identifies the adapter's PCI bus.
    /// </summary>
    uint8_t Bus;

    /// <summary>
    /// Identifies the adapter's PCI device.
    /// </summary>
    uint8_t Device;

    /// <summary>
    /// Identifies the adapter's PCI function.
    /// </summary>
    uint8_t Function;

    /// <summary>
    /// Selects an allowlisted I2C controller route.
    /// </summary>
    uint8_t Route;

    /// <summary>
    /// Selects an allowlisted I2C device address.
    /// </summary>
    uint8_t DeviceAddress;

    /// <summary>
    /// Selects an allowlisted I2C register address.
    /// </summary>
    uint8_t RegisterAddress;

    /// <summary>
    /// Receives the register value.
    /// </summary>
    uint8_t Value;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint8_t Reserved0;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint8_t Reserved1;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint8_t Reserved2;
};

static_assert(sizeof(NvidiaGpuI2CReadPacket) == 20, "Unexpected NVIDIA I2C packet layout.");
static_assert(offsetof(NvidiaGpuI2CReadPacket, Value) == 16, "Unexpected NVIDIA I2C value offset.");

/// <summary>
/// Carries the versioned AMD GPU memory-temperature table values.
/// </summary>
struct AmdGpuMemoryTemperaturePacket
{
    /// <summary>
    /// Specifies the caller's packet capacity in bytes.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Identifies the packet contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Identifies the adapter's PCI segment.
    /// </summary>
    uint16_t Segment;

    /// <summary>
    /// Identifies the adapter's PCI bus.
    /// </summary>
    uint8_t Bus;

    /// <summary>
    /// Identifies the adapter's PCI device.
    /// </summary>
    uint8_t Device;

    /// <summary>
    /// Identifies the adapter's PCI function.
    /// </summary>
    uint8_t Function;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint8_t Reserved0;

    /// <summary>
    /// Remains zero in the current contract.
    /// </summary>
    uint16_t Reserved1;

    /// <summary>
    /// Reports the firmware telemetry table version.
    /// </summary>
    uint32_t TableVersion;

    /// <summary>
    /// Reports the validated telemetry layout family.
    /// </summary>
    uint32_t Family;

    /// <summary>
    /// Reports the number of copied temperature fields.
    /// </summary>
    uint32_t SensorCount;

    /// <summary>
    /// Receives the unmodified temperature fields.
    /// </summary>
    uint32_t TemperatureRawValues[AmdGpuMemoryTemperature::SensorCount];
};

static_assert(sizeof(AmdGpuMemoryTemperaturePacket) == 124, "Unexpected AMD memory-temperature packet layout.");
static_assert(offsetof(AmdGpuMemoryTemperaturePacket, TemperatureRawValues) == 28, "Unexpected AMD temperature offset.");

/// <summary>
/// Identifies valid measurements in a Cedar telemetry response.
/// </summary>
enum AmdCedarGpuTelemetryFields : uint32_t
{
    /// <summary>
    /// Indicates that no measurements are valid.
    /// </summary>
    AmdCedarGpuTelemetryNone = 0,

    /// <summary>
    /// Indicates a valid display-I/O sensor reading.
    /// </summary>
    AmdCedarGpuTelemetryDispIOTemperature = 1u << 0,

    /// <summary>
    /// Indicates a valid thermal-diode reading.
    /// </summary>
    AmdCedarGpuTelemetryThermalDiodeTemperature = 1u << 1,

    /// <summary>
    /// Indicates a valid engine clock frequency.
    /// </summary>
    AmdCedarGpuTelemetryEngineClock = 1u << 2,

    /// <summary>
    /// Indicates a valid memory clock frequency.
    /// </summary>
    AmdCedarGpuTelemetryMemoryClock = 1u << 3,

    /// <summary>
    /// Indicates a valid fan PWM duty percentage.
    /// </summary>
    AmdCedarGpuTelemetryFanPWM = 1u << 4,
};

/// <summary>
/// Carries a Cedar GPU telemetry request and its independently available readings.
/// </summary>
struct AmdCedarGpuTelemetryPacket
{
    /// <summary>
    /// Specifies the caller's packet capacity in bytes.
    /// </summary>
    uint32_t Size;

    /// <summary>
    /// Identifies the packet contract version.
    /// </summary>
    uint32_t Version;

    /// <summary>
    /// Identifies the PCI segment.
    /// </summary>
    uint16_t Segment;

    /// <summary>
    /// Identifies the PCI bus.
    /// </summary>
    uint8_t Bus;

    /// <summary>
    /// Identifies the PCI device on the bus.
    /// </summary>
    uint8_t Device;

    /// <summary>
    /// Identifies the PCI function on the device.
    /// </summary>
    uint8_t Function;

    /// <summary>
    /// Reserves one byte; callers set it to zero.
    /// </summary>
    uint8_t Reserved0;

    /// <summary>
    /// Reserves two bytes; callers set them to zero.
    /// </summary>
    uint16_t Reserved1;

    /// <summary>
    /// Identifies the measurements present in the response.
    /// </summary>
    uint32_t Fields;

    /// <summary>
    /// Contains the signed display-I/O temperature in half-degrees Celsius.
    /// </summary>
    int32_t DispIOHalfDegreesCelsius;

    /// <summary>
    /// Contains the signed thermal-diode temperature in degrees Celsius.
    /// </summary>
    int32_t ThermalDiodeDegreesCelsius;

    /// <summary>
    /// Contains the engine frequency in kilohertz.
    /// </summary>
    uint32_t EngineClockKilohertz;

    /// <summary>
    /// Contains the memory frequency in kilohertz.
    /// </summary>
    uint32_t MemoryClockKilohertz;

    /// <summary>
    /// Contains the fan PWM duty cycle in hundredths of a percentage point.
    /// </summary>
    uint32_t FanPWMBasisPoints;
};

static_assert(sizeof(AmdCedarGpuTelemetryPacket) == 40, "Unexpected AMD Cedar telemetry packet size.");
static_assert(offsetof(AmdCedarGpuTelemetryPacket, Fields) == 16, "Unexpected AMD Cedar telemetry flags offset.");

#pragma pack(pop)
