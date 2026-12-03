#include "RuntimeStatusMath.h"

#include <cmath>

namespace InlineEqRuntimeStatus
{
DerivedTelemetry deriveTelemetry(
    std::uint64_t callbackCount,
    std::uint64_t callbackTotalTicks,
    std::uint64_t callbackMaxTicks,
    std::uint64_t qpcFrequency,
    double deadlineUs)
{
    DerivedTelemetry result;

    if (qpcFrequency == 0 ||
        !std::isfinite(deadlineUs) ||
        deadlineUs < 0.0)
    {
        return result;
    }

    const double tickToUs =
        1000000.0 / static_cast<double>(qpcFrequency);

    if (callbackCount != 0)
    {
        result.averageUs =
            (static_cast<double>(callbackTotalTicks) * tickToUs) /
            static_cast<double>(callbackCount);
    }

    result.maximumUs =
        static_cast<double>(callbackMaxTicks) * tickToUs;

    if (deadlineUs > 0.0)
    {
        result.maximumLoadPercent =
            result.maximumUs * 100.0 / deadlineUs;
    }

    return result;
}
} // namespace InlineEqRuntimeStatus
