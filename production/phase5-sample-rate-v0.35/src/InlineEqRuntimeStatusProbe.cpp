#include "RuntimeStatusMath.h"

#include <cmath>
#include <cstdio>

namespace
{
bool near(double a, double b, double tolerance)
{
    return std::fabs(a - b) <= tolerance;
}
}

int main()
{
    {
        const auto d =
            InlineEqRuntimeStatus::deriveTelemetry(
                100,
                1000000,
                2500,
                10000000,
                666.6666666667);

        if (!near(d.averageUs, 1000.0, 1e-9) ||
            !near(d.maximumUs, 250.0, 1e-9) ||
            !near(d.maximumLoadPercent, 37.5, 1e-6))
        {
            std::fprintf(stderr, "runtime status telemetry derivation failed\n");
            return 10;
        }
    }

    {
        const auto d =
            InlineEqRuntimeStatus::deriveTelemetry(
                0,
                0,
                0,
                10000000,
                666.6666666667);

        if (d.averageUs != 0.0 ||
            d.maximumUs != 0.0 ||
            d.maximumLoadPercent != 0.0)
        {
            std::fprintf(stderr, "runtime status zero telemetry failed\n");
            return 11;
        }
    }

    {
        const auto d =
            InlineEqRuntimeStatus::deriveTelemetry(
                100,
                1000000,
                2500,
                0,
                666.6666666667);

        if (d.averageUs != 0.0 ||
            d.maximumUs != 0.0 ||
            d.maximumLoadPercent != 0.0)
        {
            std::fprintf(stderr, "runtime status invalid QPC gate failed\n");
            return 12;
        }
    }

    std::printf("RUNTIME_STATUS_MATH_TESTS=PASS\n");
    return 0;
}
