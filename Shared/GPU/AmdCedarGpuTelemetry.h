// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include "GpuIoctlPackets.h"

/// <summary>
/// Defines the Cedar GPU telemetry register layout and decoding.
/// </summary>
namespace AmdCedarGpuTelemetry
{
    /// <summary>
    /// Identifies the Cedar Radeon HD 5450 PCI device supported by this reader.
    /// </summary>
    constexpr uint16_t CedarDeviceID = 0x68F9;

    /// <summary>
    /// Locates PCI BAR2, which contains the Cedar MMIO registers.
    /// </summary>
    constexpr uint32_t RegisterBarOffset = 0x18;

    /// <summary>
    /// Locates the engine PLL mode, reference divider and post divider.
    /// </summary>
    constexpr uint32_t EnginePLLControlRegister = 0x600;

    /// <summary>
    /// Locates the engine PLL feedback divider.
    /// </summary>
    constexpr uint32_t EnginePLLFeedbackRegister = 0x608;

    /// <summary>
    /// Locates the memory PLL clock-ratio mode.
    /// </summary>
    constexpr uint32_t MemoryPLLModeRegister = 0x61C;

    /// <summary>
    /// Locates the memory PLL divider fields.
    /// </summary>
    constexpr uint32_t MemoryPLLControlRegister = 0x624;

    /// <summary>
    /// Locates the thermal-diode temperature and the fan PWM on-time.
    /// </summary>
    constexpr uint32_t ThermalDiodeAndFanRegister = 0x730;

    /// <summary>
    /// Locates the ASIC temperature and its reference ADC reading.
    /// </summary>
    constexpr uint32_t ReferenceRegister = 0x740;

    /// <summary>
    /// Locates the display-I/O thermal sensor's ADC status.
    /// </summary>
    constexpr uint32_t DispIORegister = 0x760;

    /// <summary>
    /// Locates the total fan PWM period.
    /// </summary>
    constexpr uint32_t FanPWMPeriodRegister = 0x770;

    /// <summary>
    /// Locates the first register in the mapped telemetry window.
    /// </summary>
    constexpr uint32_t RegisterWindowOffset = EnginePLLControlRegister;

    /// <summary>
    /// Covers the clocks, temperatures and fan PWM registers in one MMIO mapping.
    /// </summary>
    constexpr uint32_t RegisterWindowSize = FanPWMPeriodRegister - RegisterWindowOffset + sizeof(uint32_t);

    /// <summary>
    /// Extracts the first ten bits of an ADC reading.
    /// </summary>
    constexpr uint32_t AdcReadingMask = 0x3FF;

    /// <summary>
    /// Locates the ASIC temperature in the upper half of the reference register.
    /// </summary>
    constexpr uint32_t ReferenceTemperatureShift = 16;

    /// <summary>
    /// Identifies an all-ones register value.
    /// </summary>
    constexpr uint32_t UnavailableRegister = UINT32_MAX;

    /// <summary>
    /// Identifies the unavailable temperature of 127 degrees Celsius in half-degree units.
    /// </summary>
    constexpr int32_t UnavailableTemperature = 254;

    /// <summary>
    /// Defines the maximum accepted temperature magnitude of 400 half-degree units.
    /// </summary>
    constexpr int32_t MaximumAbsoluteTemperature = 400;

    /// <summary>
    /// Extracts a one-byte status field.
    /// </summary>
    constexpr uint32_t ByteMask = 0xFF;

    /// <summary>
    /// Identifies the diode temperature sign bit.
    /// </summary>
    constexpr uint32_t ThermalDiodeSignBit = 0x100;

    /// <summary>
    /// Extracts the signed nine-bit diode value.
    /// </summary>
    constexpr uint32_t ThermalDiodeMask = (ThermalDiodeSignBit << 1) - 1;

    /// <summary>
    /// Locates the fan PWM on-time in the shared temperature and fan register.
    /// </summary>
    constexpr uint32_t FanPWMOnTimeShift = 9;

    /// <summary>
    /// Represents one full PWM duty cycle in hundredths of a percentage point.
    /// </summary>
    constexpr uint32_t FullPWMBasisPoints = 10000;

    /// <summary>
    /// Specifies the nominal Cedar engine and memory PLL reference frequency in kilohertz.
    /// </summary>
    constexpr uint32_t ReferenceClockKilohertz = 27000;

    /// <summary>
    /// Defines the maximum accepted clock frequency of 4,096,000 kilohertz.
    /// </summary>
    constexpr uint32_t MaximumClockKilohertz = 4096000;

    /// <summary>
    /// Identifies reset, sleep, or bypass modes that do not output the programmed engine PLL frequency.
    /// </summary>
    constexpr uint32_t EnginePLLInactiveMask = (1u << 0) | (1u << 1) | (1u << 3);

    /// <summary>
    /// Locates the engine PLL reference divider.
    /// </summary>
    constexpr uint32_t EngineReferenceDividerShift = 4;

    /// <summary>
    /// Extracts the six-bit engine reference divider after shifting.
    /// </summary>
    constexpr uint32_t EngineReferenceDividerMask = 0x3F;

    /// <summary>
    /// Locates the engine PLL post divider.
    /// </summary>
    constexpr uint32_t EnginePostDividerShift = 20;

    /// <summary>
    /// Extracts the seven-bit engine post divider after shifting.
    /// </summary>
    constexpr uint32_t EnginePostDividerMask = 0x7F;

    /// <summary>
    /// Extracts the engine PLL fixed-point feedback divider.
    /// </summary>
    constexpr uint32_t EngineFeedbackDividerMask = 0x03FFFFFF;

    /// <summary>
    /// Converts the engine PLL feedback divider from units of 1/16384.
    /// </summary>
    constexpr uint32_t EngineFeedbackUnits = 16384;

    /// <summary>
    /// Locates the memory PLL reference-divider encoding.
    /// </summary>
    constexpr uint32_t MemoryReferenceDividerShift = 7;

    /// <summary>
    /// Locates the memory PLL fractional feedback field.
    /// </summary>
    constexpr uint32_t MemoryFractionShift = 12;

    /// <summary>
    /// Locates the memory PLL post-divider exponent.
    /// </summary>
    constexpr uint32_t MemoryPostDividerShift = 17;

    /// <summary>
    /// Extracts the memory reference or fractional feedback field after shifting.
    /// </summary>
    constexpr uint32_t MemoryReferenceAndFractionMask = 0x1F;

    /// <summary>
    /// Extracts the memory post-divider exponent after shifting.
    /// </summary>
    constexpr uint32_t MemoryPostDividerMask = 0x07;

    /// <summary>
    /// Extracts the whole memory PLL feedback divider.
    /// </summary>
    constexpr uint32_t MemoryWholeFeedbackMask = 0x7F;

    /// <summary>
    /// Converts the memory PLL feedback divider from units of 1/8.
    /// </summary>
    constexpr uint32_t MemoryFeedbackFractionBits = 3;

    /// <summary>
    /// Identifies a memory PLL held in reset.
    /// </summary>
    constexpr uint32_t MemoryPLLResetMask = 1u << 30;

    /// <summary>
    /// Selects the memory clock ratio of four instead of two.
    /// </summary>
    constexpr uint32_t MemoryClockRatioFourMask = 1u << 13;

    /// <summary>
    /// Converts a decoded PLL ratio to kilohertz.
    /// </summary>
    /// <param name="feedback">The fixed-point feedback divider numerator.</param>
    /// <param name="divisor">The combined reference, output, and fixed-point divisors.</param>
    /// <param name="kilohertz">Receives the rounded frequency, or zero if outside the accepted range.</param>
    /// <returns>Whether the computed frequency is positive and within range.</returns>
    inline bool TryComputeClock(uint32_t feedback, uint32_t divisor, uint32_t& kilohertz)
    {
        kilohertz = 0;

        if (divisor == 0)
        {
            return false;
        }

        const auto numerator = static_cast<uint64_t>(ReferenceClockKilohertz) * feedback;
        const auto clock     = (numerator + divisor / 2) / divisor;

        if (clock == 0 || clock > MaximumClockKilohertz)
        {
            return false;
        }

        kilohertz = static_cast<uint32_t>(clock);

        return true;
    }

    /// <summary>
    /// Decodes the engine PLL frequency.
    /// </summary>
    /// <param name="control">The engine PLL control and divider register.</param>
    /// <param name="feedback">The engine PLL feedback register.</param>
    /// <param name="kilohertz">Receives the engine frequency, or zero when unavailable.</param>
    /// <returns>Whether the registers encode an active engine PLL frequency.</returns>
    inline bool TryDecodeEngineClock(uint32_t control, uint32_t feedback, uint32_t& kilohertz)
    {
        kilohertz = 0;

        if (control == UnavailableRegister || feedback == UnavailableRegister
         || (control & EnginePLLInactiveMask) != 0)
        {
            return false;
        }

        const auto referenceDivider   = ((control >> EngineReferenceDividerShift) & EngineReferenceDividerMask) + 1;
        const auto encodedPostDivider = (control >> EnginePostDividerShift) & EnginePostDividerMask;
        const auto postDivider        = encodedPostDivider == 0 ? 1 : encodedPostDivider;

        return TryComputeClock(feedback & EngineFeedbackDividerMask,
            EngineFeedbackUnits * referenceDivider * postDivider, kilohertz);
    }

    /// <summary>
    /// Looks up the divider for a supported memory PLL reference-divider encoding.
    /// </summary>
    /// <param name="encoded">The reference-divider field.</param>
    /// <returns>The divider, or zero for an unrecognized encoding.</returns>
    inline uint32_t DecodeMemoryReferenceDivider(uint32_t encoded)
    {
        switch (encoded)
        {
            case 0:  return 1;
            case 16:
            case 18: return 2;
            case 17:
            case 19: return 3;
            case 20: return 4;
            case 21: return 5;
            default: return 0;
        }
    }

    /// <summary>
    /// Decodes the memory PLL frequency and applies its output clock ratio.
    /// </summary>
    /// <param name="control">The memory PLL divider register.</param>
    /// <param name="mode">The memory PLL clock-ratio register.</param>
    /// <param name="kilohertz">Receives the memory frequency, or zero when unavailable.</param>
    /// <returns>Whether the registers encode a supported memory PLL frequency.</returns>
    inline bool TryDecodeMemoryClock(uint32_t control, uint32_t mode, uint32_t& kilohertz)
    {
        kilohertz = 0;

        if (control == 0 || control == UnavailableRegister || mode == UnavailableRegister
         || (control & MemoryPLLResetMask) != 0)
        {
            return false;
        }

        const auto referenceDivider   = DecodeMemoryReferenceDivider((control >> MemoryReferenceDividerShift) & MemoryReferenceAndFractionMask);
        const auto encodedPostDivider = (control >> MemoryPostDividerShift) & MemoryPostDividerMask;

        if (referenceDivider == 0 || encodedPostDivider > 4)
        {
            return false;
        }

        const auto postDivider     = 1u << encodedPostDivider;
        const auto ratio           = (mode & MemoryClockRatioFourMask) != 0 ? 4u : 2u;
        const auto fraction        = (control >> MemoryFractionShift) & MemoryReferenceAndFractionMask;
        const auto rawWhole        = control & MemoryWholeFeedbackMask;
        const auto whole           = rawWhole < 2 ? rawWhole + 2 : rawWhole;
        const auto feedback        = (whole << MemoryFeedbackFractionBits) | fraction;
        const auto feedbackDivisor = 1u << MemoryFeedbackFractionBits;

        return TryComputeClock(feedback, feedbackDivisor * referenceDivider * postDivider * ratio, kilohertz);
    }

    /// <summary>
    /// Applies the ASIC temperature correction to the display-I/O ADC reading.
    /// </summary>
    /// <param name="reference">The ASIC temperature and reference ADC register.</param>
    /// <param name="dispIO">The display-I/O ADC register.</param>
    /// <param name="halfDegreesCelsius">Receives the corrected temperature in half-degree Celsius units, or zero on failure.</param>
    /// <returns>Whether the registers supply a supported temperature.</returns>
    inline bool TryDecodeDispIOTemperature(uint32_t reference, uint32_t dispIO, int32_t& halfDegreesCelsius)
    {
        halfDegreesCelsius = 0;

        if (reference == 0 || reference == UnavailableRegister
         || dispIO == 0 || dispIO == UnavailableRegister)
        {
            return false;
        }

        const auto referenceAdc         = reference & AdcReadingMask;
        const auto referenceTemperature = reference >> ReferenceTemperatureShift;

        if (referenceAdc < referenceTemperature)
        {
            return false;
        }

        const auto correction  = static_cast<int32_t>(referenceAdc - referenceTemperature);
        const auto temperature = static_cast<int32_t>(dispIO & AdcReadingMask) - correction;

        if (temperature == UnavailableTemperature
         || temperature < -MaximumAbsoluteTemperature
         || temperature > MaximumAbsoluteTemperature)
        {
            return false;
        }

        halfDegreesCelsius = temperature;

        return true;
    }

    /// <summary>
    /// Sign-extends the thermal-diode reading to degrees Celsius.
    /// </summary>
    /// <param name="raw">The packed thermal diode and fan PWM register value.</param>
    /// <param name="degreesCelsius">Receives the decoded temperature, or zero on failure.</param>
    /// <returns>Whether the register supplies a diode temperature.</returns>
    inline bool TryDecodeThermalDiodeTemperature(uint32_t raw, int32_t& degreesCelsius)
    {
        degreesCelsius = 0;

        if ((raw & ByteMask) == ByteMask)
        {
            return false;
        }

        const auto temperature = raw & ThermalDiodeMask;

        degreesCelsius = static_cast<int32_t>(temperature);

        if ((temperature & ThermalDiodeSignBit) != 0)
        {
            degreesCelsius -= static_cast<int32_t>(ThermalDiodeSignBit << 1);
        }

        return true;
    }

    /// <summary>
    /// Computes fan PWM duty from the on-time and total period.
    /// </summary>
    /// <param name="raw">The packed thermal diode and fan PWM register value.</param>
    /// <param name="rawPeriod">The fan PWM period register value.</param>
    /// <param name="basisPoints">Receives the duty in hundredths of a percentage point, or zero on failure.</param>
    /// <returns>Whether the registers encode a duty between zero and one hundred percent.</returns>
    inline bool TryDecodeFanPWM(uint32_t raw, uint32_t rawPeriod, uint32_t& basisPoints)
    {
        basisPoints = 0;

        if (raw == UnavailableRegister || rawPeriod == UnavailableRegister)
        {
            return false;
        }

        const auto onTime = (raw >> FanPWMOnTimeShift) & ByteMask;
        const auto period = rawPeriod & ByteMask;

        if (period == 0 || onTime > period)
        {
            return false;
        }

        basisPoints = (onTime * FullPWMBasisPoints + period / 2) / period;

        return true;
    }

    /// <summary>
    /// Reads Cedar telemetry registers and marks each measurement that decodes successfully.
    /// </summary>
    /// <typeparam name="ReadRegister">A callable taking one fixed Cedar register offset.</typeparam>
    /// <param name="readRegister">Reads a register from the mapped BAR2 window.</param>
    /// <param name="packet">Receives decoded measurements and their validity flags.</param>
    template <typename ReadRegister>
    void ReadTelemetry(ReadRegister readRegister, AmdCedarGpuTelemetryPacket& packet)
    {
        packet.Fields = AmdCedarGpuTelemetryNone;

        const auto engineControl  = readRegister(EnginePLLControlRegister);
        const auto engineFeedback = readRegister(EnginePLLFeedbackRegister);

        const auto memoryControl  = readRegister(MemoryPLLControlRegister);
        const auto memoryMode     = readRegister(MemoryPLLModeRegister);

        const auto diodeAndFan    = readRegister(ThermalDiodeAndFanRegister);
        const auto reference      = readRegister(ReferenceRegister);
        const auto dispIO         = readRegister(DispIORegister);
        const auto pwmPeriod      = readRegister(FanPWMPeriodRegister);

        if (TryDecodeEngineClock(engineControl, engineFeedback, packet.EngineClockKilohertz))
        {
            packet.Fields |= AmdCedarGpuTelemetryEngineClock;
        }

        if (TryDecodeMemoryClock(memoryControl, memoryMode, packet.MemoryClockKilohertz))
        {
            packet.Fields |= AmdCedarGpuTelemetryMemoryClock;
        }

        if (TryDecodeDispIOTemperature(reference, dispIO, packet.DispIOHalfDegreesCelsius))
        {
            packet.Fields |= AmdCedarGpuTelemetryDispIOTemperature;
        }

        if (TryDecodeThermalDiodeTemperature(diodeAndFan, packet.ThermalDiodeDegreesCelsius))
        {
            packet.Fields |= AmdCedarGpuTelemetryThermalDiodeTemperature;
        }

        if (TryDecodeFanPWM(diodeAndFan, pwmPeriod, packet.FanPWMBasisPoints))
        {
            packet.Fields |= AmdCedarGpuTelemetryFanPWM;
        }
    }
}
