// SPDX-License-Identifier: MPL-2.0

#include <cstdio>

#include "Shared/GPU/AmdCedarGpuTelemetry.h"

namespace
{
    using namespace AmdCedarGpuTelemetry;

    /// <summary>
    /// Combines an ASIC temperature and its ADC reading into a reference status register.
    /// </summary>
    /// <param name="temperature">The unshifted ASIC temperature field.</param>
    /// <param name="adc">The unshifted ADC field.</param>
    /// <returns>The combined reference register.</returns>
    constexpr uint32_t reference_register(uint32_t temperature, uint32_t adc)
    {
        return (temperature << ReferenceTemperatureShift) | adc;
    }

    /// <summary>
    /// Checks one synthetic pair of Cedar thermal registers.
    /// </summary>
    /// <param name="reference">The reference register input.</param>
    /// <param name="dispIO">The display-I/O register input.</param>
    /// <param name="expectedSuccess">Whether the values encode a usable reading.</param>
    /// <param name="expectedTemperature">The expected signed result in half degrees Celsius.</param>
    /// <returns>Whether the decoder returned the expected status and temperature.</returns>
    bool expect_decode(uint32_t reference, uint32_t dispIO, bool expectedSuccess, int32_t expectedTemperature)
    {
        // Arrange
        int32_t temperature = 1;

        // Act
        const auto success = TryDecodeDispIOTemperature(reference, dispIO, temperature);

        // Assert
        if (success != expectedSuccess || temperature != expectedTemperature)
        {
            std::fprintf(stderr, "reference=%08x, DispIO=%08x, success=%d, temperature=%d\n",
                reference, dispIO, success, temperature);

            return false;
        }

        return true;
    }

    /// <summary>
    /// Checks both Cedar PLL ratios, including the memory post-divider and fixed-point fields.
    /// </summary>
    /// <returns>True if valid clock ratios produce the expected frequencies and invalid inputs are rejected.</returns>
    bool test_clocks()
    {
        // Arrange
        constexpr uint32_t engineControl  = (1u << 4) | (4u << 20);
        constexpr uint32_t engineFeedback = 192u << 14;
        constexpr uint32_t memoryControl  = 60u | (6u << 12) | (1u << 17);

        uint32_t frequency = 0;

        // Act and assert
        return TryDecodeEngineClock(engineControl, engineFeedback, frequency) && frequency == 648000
            && !TryDecodeEngineClock(engineControl | 1u, engineFeedback, frequency) && frequency == 0
            && !TryDecodeEngineClock(engineControl, UINT32_MAX, frequency) && frequency == 0
            && TryDecodeMemoryClock(memoryControl, 0, frequency) && frequency == 410063
            && TryDecodeMemoryClock(61u | (8u << 12) | (1u << 17), 0, frequency) && frequency == 411750
            && TryDecodeMemoryClock(64u | (4u << 17), 0, frequency) && frequency == 54000
            && TryDecodeMemoryClock(60u | (16u << 7), 1u << 13, frequency) && frequency == 202500
            && !TryDecodeMemoryClock(60u | (15u << 7), 0, frequency) && frequency == 0
            && !TryDecodeMemoryClock(60u | (7u << 17), 0, frequency) && frequency == 0;
    }

    /// <summary>
    /// Checks signed diode temperatures and fan PWM decoding against valid or invalid register inputs.
    /// </summary>
    /// <returns>Whether the thermal-diode and PWM fields decode correctly.</returns>
    bool test_diode_and_pwm()
    {
        // Arrange
        constexpr uint32_t diodeAndFan = (45u << 9) | (512u - 12u);
        int32_t temperature = 0;
        uint32_t duty       = 0;

        // Act and assert
        return TryDecodeThermalDiodeTemperature(diodeAndFan, temperature) && temperature == -12
            && TryDecodeFanPWM(diodeAndFan, 90, duty) && duty == 5000
            && !TryDecodeThermalDiodeTemperature((3u << 9) | 0xFFu, temperature) && temperature == 0
            && TryDecodeFanPWM((3u << 9) | 0xFFu, 9, duty) && duty == 3333
            && TryDecodeFanPWM(34u, 90, duty) && duty == 0
            && !TryDecodeFanPWM(diodeAndFan, 44, duty) && duty == 0
            && !TryDecodeFanPWM(diodeAndFan, 0, duty) && duty == 0
            && !TryDecodeFanPWM(diodeAndFan, UINT32_MAX, duty) && duty == 0;
    }

    /// <summary>
    /// Verifies that an unavailable display-I/O sensor leaves other successful readings present.
    /// </summary>
    /// <returns>Whether the packet contains only the four valid synthetic readings.</returns>
    bool test_independent_measurements()
    {
        // Arrange
        AmdCedarGpuTelemetryPacket packet {};

        // Act
        ReadTelemetry([](uint32_t offset) -> uint32_t
        {
            switch (offset)
            {
                case EnginePLLControlRegister:
                {
                    return (1u << 4) | (4u << 20);
                }
                case EnginePLLFeedbackRegister:
                {
                    return 192u << 14;
                }
                case MemoryPLLControlRegister:
                {
                    return 60u | (1u << 17);
                }
                case MemoryPLLModeRegister:
                {
                    return 0;
                }
                case ThermalDiodeAndFanRegister:
                {
                    return (64u << 9) | 46u;
                }
                case FanPWMPeriodRegister:
                {
                    return 128;
                }
                default:
                {
                    return UINT32_MAX;
                }
            }
        }, packet);

        // Assert
        return packet.Fields == (AmdCedarGpuTelemetryEngineClock | AmdCedarGpuTelemetryMemoryClock
                              | AmdCedarGpuTelemetryThermalDiodeTemperature | AmdCedarGpuTelemetryFanPWM)
            && packet.DispIOHalfDegreesCelsius == 0
            && packet.ThermalDiodeDegreesCelsius == 46
            && packet.EngineClockKilohertz == 648000
            && packet.MemoryClockKilohertz == 405000
            && packet.FanPWMBasisPoints == 5000;
    }
}

/// <summary>
/// Verifies all Cedar decoders and the packet's measurement flags.
/// </summary>
/// <returns>Zero when all register pairs decode as expected.</returns>
int main()
{
    // Arrange
    const auto reference = reference_register(100, 300);
    const auto highCorrection = reference_register(10, 500);

    // Act and assert
    return test_clocks()
        && test_diode_and_pwm()
        && test_independent_measurements()
        && expect_decode(reference, 0x00F0012Du, true, 101)
        && expect_decode(reference, 199, true, -1)
        && expect_decode(reference, 200, true, 0)
        && expect_decode(reference, 454, false, 0)
        && expect_decode(reference, 0, false, 0)
        && expect_decode(reference, UINT32_MAX, false, 0)
        && expect_decode(0, 300, false, 0)
        && expect_decode(UINT32_MAX, 300, false, 0)
        && expect_decode(reference_register(350, 300), 300, false, 0)
        && expect_decode(reference_register(0x0400, 300), 300, false, 0)
        && expect_decode(reference, 600, true, 400)
        && expect_decode(reference, 601, false, 0)
        && expect_decode(highCorrection, 90, true, -400)
        && expect_decode(highCorrection, 89, false, 0)
        ? 0 : 1;
}
