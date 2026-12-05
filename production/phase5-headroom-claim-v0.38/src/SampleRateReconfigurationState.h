#pragma once

#include <cstdint>

namespace InlineEqSampleRate
{
inline constexpr double kRateToleranceHz = 0.01;

enum class State
{
    Unprepared,
    Prepared,
    ReconfigurationRequired
};

struct Snapshot
{
    State state = State::Unprepared;
    double preparedRate = 0.0;
    double observedRate = 0.0;
    std::uint64_t prepareEpoch = 0;
    std::uint64_t invalidationCount = 0;
};

struct ChangeDecision
{
    bool validNotification = false;
    bool processingAllowed = false;
    bool reconfigurationRequired = false;
    bool newlyInvalidated = false;
};

bool isValidRate(double sampleRate) noexcept;
bool sameRate(double lhs, double rhs) noexcept;

class Model
{
public:
    bool prepare(double sampleRate) noexcept;
    void dispose() noexcept;

    ChangeDecision observeSampleRateDidChange(
        double sampleRate) noexcept;

    bool processingAllowed() const noexcept;
    Snapshot snapshot() const noexcept;

private:
    State state_ = State::Unprepared;
    double preparedRate_ = 0.0;
    double observedRate_ = 0.0;
    std::uint64_t prepareEpoch_ = 0;
    std::uint64_t invalidationCount_ = 0;
};
} // namespace InlineEqSampleRate
