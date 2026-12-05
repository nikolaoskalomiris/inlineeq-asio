#pragma once

#include <array>
#include <cmath>

namespace InlineEqStreamConfig
{
// Qualification/reference points only. Runtime capability is backend-driven.
inline constexpr std::array<long, 6> kQualificationSampleRatesHz = {{
    44100,
    48000,
    88200,
    96000,
    176400,
    192000
}};

inline constexpr double kSampleRateToleranceHz = 0.01;

inline bool isUsableSampleRate(
    double sampleRate) noexcept
{
    return std::isfinite(sampleRate) &&
           sampleRate > 0.0;
}

inline bool sameSampleRate(
    double lhs,
    double rhs) noexcept
{
    return isUsableSampleRate(lhs) &&
           isUsableSampleRate(rhs) &&
           std::fabs(lhs - rhs) <=
               kSampleRateToleranceHz;
}

inline bool isQualificationSampleRate(
    double sampleRate) noexcept
{
    if (!isUsableSampleRate(sampleRate))
        return false;

    for (const long candidate :
         kQualificationSampleRatesHz)
    {
        if (sameSampleRate(
                sampleRate,
                static_cast<double>(
                    candidate)))
        {
            return true;
        }
    }

    return false;
}
} // namespace InlineEqStreamConfig
