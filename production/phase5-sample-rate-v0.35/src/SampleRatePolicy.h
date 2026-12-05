#pragma once

#include <array>
#include <cmath>

namespace InlineEqStreamConfig
{
inline constexpr std::array<long, 6> kTargetSampleRatesHz = {{
    44100,
    48000,
    88200,
    96000,
    176400,
    192000
}};

inline constexpr double kSampleRateToleranceHz = 0.01;

inline bool normalizeTargetSampleRate(
    double sampleRate,
    long& normalizedHz) noexcept
{
    normalizedHz = 0;

    if (!std::isfinite(sampleRate) ||
        !(sampleRate > 0.0))
    {
        return false;
    }

    for (const long candidate :
         kTargetSampleRatesHz)
    {
        if (std::fabs(
                sampleRate -
                static_cast<double>(
                    candidate)) <=
            kSampleRateToleranceHz)
        {
            normalizedHz =
                candidate;
            return true;
        }
    }

    return false;
}

inline bool isTargetSampleRate(
    double sampleRate) noexcept
{
    long ignored = 0;
    return normalizeTargetSampleRate(
        sampleRate,
        ignored);
}
} // namespace InlineEqStreamConfig
