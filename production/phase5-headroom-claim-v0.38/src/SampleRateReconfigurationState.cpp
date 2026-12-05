#include "SampleRateReconfigurationState.h"

#include <cmath>

namespace InlineEqSampleRate
{
bool isValidRate(
    double sampleRate) noexcept
{
    return std::isfinite(sampleRate) &&
           sampleRate > 0.0;
}

bool sameRate(
    double lhs,
    double rhs) noexcept
{
    return isValidRate(lhs) &&
           isValidRate(rhs) &&
           std::fabs(lhs - rhs) <=
               kRateToleranceHz;
}

bool Model::prepare(
    double sampleRate) noexcept
{
    if (!isValidRate(sampleRate))
        return false;

    state_ = State::Prepared;
    preparedRate_ = sampleRate;
    observedRate_ = sampleRate;
    ++prepareEpoch_;
    return true;
}

void Model::dispose() noexcept
{
    state_ = State::Unprepared;
    preparedRate_ = 0.0;
    observedRate_ = 0.0;
}

ChangeDecision Model::observeSampleRateDidChange(
    double sampleRate) noexcept
{
    ChangeDecision decision;
    decision.validNotification =
        isValidRate(sampleRate);

    if (!decision.validNotification)
    {
        if (state_ == State::Prepared)
        {
            state_ =
                State::ReconfigurationRequired;
            ++invalidationCount_;
            decision.newlyInvalidated =
                true;
        }

        decision.processingAllowed =
            false;
        decision.reconfigurationRequired =
            state_ ==
            State::ReconfigurationRequired;
        return decision;
    }

    observedRate_ =
        sampleRate;

    if (state_ == State::Unprepared)
    {
        decision.processingAllowed =
            false;
        return decision;
    }

    if (state_ == State::Prepared &&
        sameRate(
            preparedRate_,
            sampleRate))
    {
        decision.processingAllowed =
            true;
        return decision;
    }

    if (state_ == State::Prepared)
    {
        state_ =
            State::ReconfigurationRequired;
        ++invalidationCount_;
        decision.newlyInvalidated =
            true;
    }

    decision.processingAllowed =
        false;
    decision.reconfigurationRequired =
        true;
    return decision;
}

bool Model::processingAllowed() const noexcept
{
    return state_ ==
           State::Prepared;
}

Snapshot Model::snapshot() const noexcept
{
    Snapshot result;
    result.state =
        state_;
    result.preparedRate =
        preparedRate_;
    result.observedRate =
        observedRate_;
    result.prepareEpoch =
        prepareEpoch_;
    result.invalidationCount =
        invalidationCount_;
    return result;
}
} // namespace InlineEqSampleRate
