#pragma once

#include "SampleRatePolicy.h"

#include <atomic>
#include <cstdint>

namespace InlineEqSampleRate
{
class RealtimeGate
{
public:
    bool publishPrepared(
        double sampleRate) noexcept
    {
        long normalized = 0;
        if (!InlineEqStreamConfig::normalizeTargetSampleRate(
                sampleRate,
                normalized))
        {
            clear();
            return false;
        }

        valid_.store(
            0u,
            std::memory_order_release);

        preparedRateHz_.store(
            static_cast<std::uint32_t>(
                normalized),
            std::memory_order_relaxed);

        epoch_.fetch_add(
            1u,
            std::memory_order_acq_rel);

        valid_.store(
            1u,
            std::memory_order_release);

        return true;
    }

    void clear() noexcept
    {
        valid_.store(
            0u,
            std::memory_order_release);

        preparedRateHz_.store(
            0u,
            std::memory_order_relaxed);

        epoch_.fetch_add(
            1u,
            std::memory_order_acq_rel);
    }

    void resetForStream() noexcept
    {
        clear();
        invalidationCount_.store(
            0u,
            std::memory_order_relaxed);
    }

    void invalidate() noexcept
    {
        const std::uint32_t wasValid =
            valid_.exchange(
                0u,
                std::memory_order_acq_rel);

        epoch_.fetch_add(
            1u,
            std::memory_order_acq_rel);

        if (wasValid != 0u)
        {
            invalidationCount_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }
    }

    bool observeSampleRateDidChange(
        double sampleRate) noexcept
    {
        long normalized = 0;
        const bool recognized =
            InlineEqStreamConfig::normalizeTargetSampleRate(
                sampleRate,
                normalized);

        const std::uint32_t prepared =
            preparedRateHz_.load(
                std::memory_order_acquire);

        if (!recognized ||
            prepared == 0u ||
            prepared !=
                static_cast<std::uint32_t>(
                    normalized))
        {
            invalidate();
            return false;
        }

        return valid_.load(
                   std::memory_order_acquire) !=
               0u;
    }

    bool beginProcessing(
        std::uint64_t& token) const noexcept
    {
        token =
            epoch_.load(
                std::memory_order_acquire);

        if (valid_.load(
                std::memory_order_acquire) ==
            0u)
        {
            return false;
        }

        return token ==
               epoch_.load(
                   std::memory_order_acquire);
    }

    bool processingTokenStillValid(
        std::uint64_t token) const noexcept
    {
        return valid_.load(
                   std::memory_order_acquire) !=
                   0u &&
               epoch_.load(
                   std::memory_order_acquire) ==
                   token;
    }

    std::uint32_t preparedRateHz() const noexcept
    {
        return preparedRateHz_.load(
            std::memory_order_acquire);
    }

    bool valid() const noexcept
    {
        return valid_.load(
                   std::memory_order_acquire) !=
               0u;
    }

    std::uint64_t invalidationCount() const noexcept
    {
        return invalidationCount_.load(
            std::memory_order_relaxed);
    }

private:
    std::atomic<std::uint32_t> preparedRateHz_{0};
    std::atomic<std::uint32_t> valid_{0};
    std::atomic<std::uint64_t> epoch_{0};
    std::atomic<std::uint64_t> invalidationCount_{0};
};

static_assert(
    std::atomic<std::uint32_t>::is_always_lock_free,
    "InlineEQ x64 sample-rate gate requires lock-free 32-bit atomics");

static_assert(
    std::atomic<std::uint64_t>::is_always_lock_free,
    "InlineEQ x64 sample-rate gate requires lock-free 64-bit atomics");
} // namespace InlineEqSampleRate
