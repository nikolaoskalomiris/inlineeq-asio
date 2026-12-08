#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <vector>

#include <windows.h>

namespace
{
constexpr std::size_t kWarmupIterations = 10000;
constexpr std::size_t kMeasuredIterations = 250000;

double ticksToUs(
    std::uint64_t ticks,
    std::uint64_t frequency)
{
    return frequency != 0u
        ? (static_cast<double>(ticks) * 1000000.0) /
              static_cast<double>(frequency)
        : 0.0;
}

std::uint64_t percentile(
    const std::vector<std::uint64_t>& sorted,
    double fraction)
{
    if (sorted.empty())
        return 0u;

    const double position =
        fraction *
        static_cast<double>(
            sorted.size() - 1u);

    const std::size_t index =
        static_cast<std::size_t>(
            position + 0.5);

    const std::size_t boundedIndex =
        index < sorted.size()
            ? index
            : sorted.size() - 1u;

    return sorted[boundedIndex];
}
} // namespace

int main()
{
    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) ||
        frequency.QuadPart <= 0)
    {
        std::cerr
            << "QPC_OBSERVER_PROBE=FAIL\n"
            << "QPC_OBSERVER_ERROR=QueryPerformanceFrequency failed\n";
        return EXIT_FAILURE;
    }

    LARGE_INTEGER discard{};

    for (std::size_t i = 0;
         i < kWarmupIterations;
         ++i)
    {
        if (!QueryPerformanceCounter(&discard))
        {
            std::cerr
                << "QPC_OBSERVER_PROBE=FAIL\n"
                << "QPC_OBSERVER_ERROR=warmup QueryPerformanceCounter failed\n";
            return EXIT_FAILURE;
        }
    }

    std::vector<std::uint64_t> intervals;
    intervals.reserve(kMeasuredIterations);

    std::uint64_t nonMonotonic = 0u;

    for (std::size_t i = 0;
         i < kMeasuredIterations;
         ++i)
    {
        LARGE_INTEGER start{};
        LARGE_INTEGER end{};

        if (!QueryPerformanceCounter(&start) ||
            !QueryPerformanceCounter(&end))
        {
            std::cerr
                << "QPC_OBSERVER_PROBE=FAIL\n"
                << "QPC_OBSERVER_ERROR=measured QueryPerformanceCounter failed\n";
            return EXIT_FAILURE;
        }

        if (end.QuadPart < start.QuadPart)
        {
            ++nonMonotonic;
            continue;
        }

        intervals.push_back(
            static_cast<std::uint64_t>(
                end.QuadPart -
                start.QuadPart));
    }

    if (intervals.empty() ||
        nonMonotonic != 0u)
    {
        std::cerr
            << "QPC_OBSERVER_PROBE=FAIL\n"
            << "QPC_OBSERVER_NON_MONOTONIC="
            << nonMonotonic
            << "\n";
        return EXIT_FAILURE;
    }

    std::sort(
        intervals.begin(),
        intervals.end());

    const long double total =
        std::accumulate(
            intervals.begin(),
            intervals.end(),
            static_cast<long double>(0.0L));

    const double averageTicks =
        static_cast<double>(
            total /
            static_cast<long double>(
                intervals.size()));

    const std::uint64_t minimum =
        intervals.front();
    const std::uint64_t median =
        percentile(
            intervals,
            0.50);
    const std::uint64_t p95 =
        percentile(
            intervals,
            0.95);
    const std::uint64_t p99 =
        percentile(
            intervals,
            0.99);
    const std::uint64_t maximum =
        intervals.back();

    const std::uint64_t frequencyValue =
        static_cast<std::uint64_t>(
            frequency.QuadPart);

    std::cout
        << std::fixed
        << std::setprecision(6);

    std::cout
        << "QPC_OBSERVER_FREQUENCY="
        << frequencyValue
        << "\n"
        << "QPC_OBSERVER_ITERATIONS="
        << intervals.size()
        << "\n"
        << "QPC_OBSERVER_NON_MONOTONIC="
        << nonMonotonic
        << "\n"
        << "QPC_OBSERVER_MIN_US="
        << ticksToUs(
               minimum,
               frequencyValue)
        << "\n"
        << "QPC_OBSERVER_MEDIAN_US="
        << ticksToUs(
               median,
               frequencyValue)
        << "\n"
        << "QPC_OBSERVER_P95_US="
        << ticksToUs(
               p95,
               frequencyValue)
        << "\n"
        << "QPC_OBSERVER_P99_US="
        << ticksToUs(
               p99,
               frequencyValue)
        << "\n"
        << "QPC_OBSERVER_AVERAGE_US="
        << ticksToUs(
               static_cast<std::uint64_t>(
                   averageTicks + 0.5),
               frequencyValue)
        << "\n"
        << "QPC_OBSERVER_MAX_US="
        << ticksToUs(
               maximum,
               frequencyValue)
        << "\n"
        << "QPC_OBSERVER_ESTIMATED_4_EXTRA_READS_MEDIAN_US="
        << 4.0 *
               ticksToUs(
                   median,
                   frequencyValue)
        << "\n"
        << "QPC_OBSERVER_ESTIMATED_4_EXTRA_READS_P99_US="
        << 4.0 *
               ticksToUs(
                   p99,
                   frequencyValue)
        << "\n"
        << "QPC_OBSERVER_PROBE=PASS\n";

    return EXIT_SUCCESS;
}
