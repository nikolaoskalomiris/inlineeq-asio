#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace InlineEqPreviewLatency
{
constexpr unsigned kDefaultIntervalMs = 34u;
constexpr std::array<unsigned, 3> kSupportedIntervalsMs{{10u, 16u, 34u}};

constexpr bool isSupported(unsigned intervalMs) noexcept
{
    for (const unsigned candidate : kSupportedIntervalsMs)
    {
        if (candidate == intervalMs)
            return true;
    }

    return false;
}

constexpr unsigned normalize(unsigned intervalMs) noexcept
{
    return isSupported(intervalMs)
        ? intervalMs
        : kDefaultIntervalMs;
}

constexpr std::size_t optionIndexForInterval(unsigned intervalMs) noexcept
{
    const unsigned normalized =
        normalize(intervalMs);

    for (std::size_t index = 0;
         index < kSupportedIntervalsMs.size();
         ++index)
    {
        if (kSupportedIntervalsMs[index] == normalized)
            return index;
    }

    return kSupportedIntervalsMs.size() - 1u;
}

constexpr unsigned intervalForOptionIndex(std::size_t optionIndex) noexcept
{
    return optionIndex < kSupportedIntervalsMs.size()
        ? kSupportedIntervalsMs[optionIndex]
        : kDefaultIntervalMs;
}

constexpr bool submissionDue(
    std::uint64_t nowTick,
    std::uint64_t lastSubmitTick,
    unsigned intervalMs) noexcept
{
    const std::uint64_t interval =
        static_cast<std::uint64_t>(
            normalize(intervalMs));

    return lastSubmitTick == 0u ||
           nowTick < lastSubmitTick ||
           nowTick - lastSubmitTick >= interval;
}

struct SelectionChange
{
    unsigned intervalMs = kDefaultIntervalMs;
    bool rearmTimer = false;
};

constexpr SelectionChange evaluateSelectionChange(
    unsigned currentIntervalMs,
    unsigned requestedIntervalMs,
    bool listenEnabled) noexcept
{
    const unsigned current =
        normalize(currentIntervalMs);

    const unsigned requested =
        normalize(requestedIntervalMs);

    return {
        requested,
        listenEnabled &&
            requested != current
    };
}
} // namespace InlineEqPreviewLatency
