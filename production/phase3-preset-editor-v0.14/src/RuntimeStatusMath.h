#pragma once

#include <cstdint>

namespace InlineEqRuntimeStatus
{
struct DerivedTelemetry
{
    double averageUs = 0.0;
    double maximumUs = 0.0;
    double maximumLoadPercent = 0.0;
};

DerivedTelemetry deriveTelemetry(
    std::uint64_t callbackCount,
    std::uint64_t callbackTotalTicks,
    std::uint64_t callbackMaxTicks,
    std::uint64_t qpcFrequency,
    double deadlineUs);
} // namespace InlineEqRuntimeStatus
