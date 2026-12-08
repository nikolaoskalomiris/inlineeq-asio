#pragma once

#include <cmath>
#include <cstdint>
#include <limits>

namespace InlineEqRealtimePcm
{
constexpr double kInt32ToDouble =
    1.0 /
    2147483648.0;

inline double decodeInt32(
    std::int32_t sample) noexcept
{
    return
        static_cast<double>(
            sample) *
        kInt32ToDouble;
}

inline std::int32_t encodeInt32(
    double sample) noexcept
{
    constexpr std::int32_t kMaximum =
        std::numeric_limits<std::int32_t>::max();

    constexpr std::int32_t kMinimum =
        std::numeric_limits<std::int32_t>::min();

    if (!std::isfinite(sample))
        return 0;

    if (sample >= 1.0)
        return kMaximum;

    if (sample <= -1.0)
        return kMinimum;

    const double scaled =
        sample *
        2147483648.0;

    const double rounded =
        scaled >= 0.0
            ? scaled + 0.5
            : scaled - 0.5;

    const long long value =
        static_cast<long long>(
            rounded);

    if (value >
        static_cast<long long>(
            kMaximum))
    {
        return kMaximum;
    }

    if (value <
        static_cast<long long>(
            kMinimum))
    {
        return kMinimum;
    }

    return
        static_cast<std::int32_t>(
            value);
}
} // namespace InlineEqRealtimePcm
