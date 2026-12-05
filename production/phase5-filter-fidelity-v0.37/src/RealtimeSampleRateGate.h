#pragma once

#include "SampleRatePolicy.h"

#include <atomic>
#include <cstdint>
#include <cstring>

namespace InlineEqSampleRate
{
class RealtimeGate
{
public:
    bool publishPrepared(
        double sampleRate) noexcept
    {
        if (!InlineEqStreamConfig::isUsableSampleRate(
                sampleRate))
        {
            clear();
            return false;
        }

        valid_.store(
            0u,
            std::memory_order_release);

        preparedRateBits_.store(
            encodeRate(sampleRate),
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

        preparedRateBits_.store(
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
        const std::uint64_t preparedBits =
            preparedRateBits_.load(
                std::memory_order_acquire);

        const double prepared =
            decodeRate(
                preparedBits);

        if (!InlineEqStreamConfig::isUsableSampleRate(
                sampleRate) ||
            preparedBits == 0u ||
            !InlineEqStreamConfig::sameSampleRate(
                prepared,
                sampleRate))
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

    double preparedRateHz() const noexcept
    {
        return decodeRate(
            preparedRateBits_.load(
                std::memory_order_acquire));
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
    static std::uint64_t encodeRate(
        double sampleRate) noexcept
    {
        static_assert(
            sizeof(double) ==
                sizeof(std::uint64_t),
            "InlineEQ requires 64-bit double storage");

        std::uint64_t bits = 0u;
        std::memcpy(
            &bits,
            &sampleRate,
            sizeof(bits));
        return bits;
    }

    static double decodeRate(
        std::uint64_t bits) noexcept
    {
        double sampleRate = 0.0;
        std::memcpy(
            &sampleRate,
            &bits,
            sizeof(sampleRate));
        return sampleRate;
    }

    std::atomic<std::uint64_t> preparedRateBits_{0};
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
