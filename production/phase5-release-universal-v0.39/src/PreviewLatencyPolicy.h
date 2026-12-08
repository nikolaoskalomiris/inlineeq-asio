#pragma once

#include <cstdint>

namespace InlineEqPreviewLatency
{
// v1.0.2 product cadence for Listen preview publication.
//
// This is not an ASIO buffer size and does not change createBuffers(),
// backend/hardware latency, or sample rate. It is the minimum control-path
// interval between successful asynchronous preview submissions while the EQ
// editor is changing.
//
// Owner qualification showed 16 ms is the practical knee of the measured
// control path: substantially more responsive than the legacy 34 ms cadence,
// while 10 ms produced only a modest additional delivered-update rate.
constexpr unsigned kProductIntervalMs = 16u;

constexpr bool submissionDue(
    std::uint64_t nowTick,
    std::uint64_t lastSubmitTick,
    unsigned intervalMs = kProductIntervalMs) noexcept
{
    const std::uint64_t interval =
        static_cast<std::uint64_t>(
            intervalMs == 0u
                ? kProductIntervalMs
                : intervalMs);

    return lastSubmitTick == 0u ||
           nowTick < lastSubmitTick ||
           nowTick - lastSubmitTick >= interval;
}
} // namespace InlineEqPreviewLatency
