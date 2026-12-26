#pragma once
#if !defined(INLINEEQ_APO_C2_PAIR_TRACE) && !defined(INLINEEQ_C26_READER_TEST)
#error Only for the private observer and its offline tests
#endif
#include <atomic>
#include <cstdint>

namespace InlineEqApo::PairTrace
{
// One writer per locked instance. Payload counters themselves remain atomic;
// lifecycle fields are protected by the existing non-RT observer list gate.
// A reader gets exactly one attempt. Do not retry, spin or block the writer.
class SnapshotClock final
{
    using Stamp = std::uint64_t;
    static_assert(std::atomic<Stamp>::is_always_lock_free);
    std::atomic<Stamp> stamp_{0};
public:
    class Processing final
    {
        SnapshotClock& clock_;
        Stamp start_;
    public:
        explicit Processing(SnapshotClock& clock) noexcept
            : clock_(clock), start_(clock.stamp_.load(std::memory_order_relaxed))
        {
            clock_.stamp_.store(start_ + 1, std::memory_order_relaxed);
            // Pair with the reader fence if it sees any new relaxed counter.
            std::atomic_thread_fence(std::memory_order_release);
        }
        Processing(const Processing&) = delete;
        Processing& operator=(const Processing&) = delete;
        ~Processing() { clock_.stamp_.store(start_ + 2, std::memory_order_release); }
    };
    Stamp Begin() const noexcept { return stamp_.load(std::memory_order_acquire); }
    bool Stable(Stamp before) const noexcept
    {
        std::atomic_thread_fence(std::memory_order_acquire);
        return !(before & 1) && before == stamp_.load(std::memory_order_relaxed);
    }
};
} // namespace InlineEqApo::PairTrace
