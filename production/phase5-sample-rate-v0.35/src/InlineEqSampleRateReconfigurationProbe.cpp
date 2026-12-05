#include "SampleRateReconfigurationState.h"
#include "SampleRatePolicy.h"
#include "RealtimeSampleRateGate.h"

#include <cstdlib>
#include <iostream>

namespace
{
void require(
    bool condition,
    const char* message)
{
    if (!condition)
    {
        std::cerr
            << "FAIL="
            << message
            << "\n";
        std::exit(2);
    }
}
} // namespace

int main()
{
    using namespace InlineEqSampleRate;

    for (const long rate :
         InlineEqStreamConfig::kQualificationSampleRatesHz)
    {
        require(
            InlineEqStreamConfig::isUsableSampleRate(
                static_cast<double>(rate)) &&
            InlineEqStreamConfig::isQualificationSampleRate(
                static_cast<double>(rate)),
            "declared qualification sample rate rejected");
    }

    require(
        InlineEqStreamConfig::sameSampleRate(
            96000.0,
            96000.005),
        "sample-rate tolerance comparison failed");

    for (const double extension :
         {32000.0, 50000.0, 47952.0, 48048.0, 384000.0})
    {
        require(
            InlineEqStreamConfig::isUsableSampleRate(
                extension),
            "positive finite backend-driven sample rate rejected");
    }

    require(
        !InlineEqStreamConfig::isUsableSampleRate(0.0) &&
        !InlineEqStreamConfig::isUsableSampleRate(-1.0),
        "non-positive sample rate accepted");

    std::cout
        << "SAMPLE_RATE_BACKEND_DRIVEN_POLICY=PASS\n";

    RealtimeGate gate;
    std::uint64_t token = 0;

    require(
        !gate.beginProcessing(token) &&
        !gate.valid(),
        "realtime rate gate must start closed");

    require(
        gate.publishPrepared(96000.0) &&
        gate.valid() &&
        gate.preparedRateHz() == 96000.0 &&
        gate.beginProcessing(token) &&
        gate.processingTokenStillValid(token),
        "realtime rate gate prepare failed");

    require(
        gate.observeSampleRateDidChange(96000.0) &&
        gate.processingTokenStillValid(token),
        "same-rate notification invalidated realtime gate");

    require(
        !gate.observeSampleRateDidChange(48000.0) &&
        !gate.valid() &&
        !gate.processingTokenStillValid(token) &&
        gate.invalidationCount() == 1u,
        "changed-rate notification did not invalidate realtime gate");

    require(
        gate.publishPrepared(48000.0) &&
        gate.valid() &&
        gate.preparedRateHz() == 48000.0 &&
        gate.beginProcessing(token) &&
        gate.processingTokenStillValid(token),
        "realtime rate gate reprepare failed");

    require(
        gate.publishPrepared(47952.0) &&
        gate.valid() &&
        gate.preparedRateHz() == 47952.0 &&
        gate.beginProcessing(token) &&
        gate.processingTokenStillValid(token) &&
        gate.observeSampleRateDidChange(47952.005),
        "backend-driven pull-rate gate prepare failed");

    gate.invalidate();
    require(
        !gate.valid() &&
        !gate.processingTokenStillValid(token) &&
        gate.invalidationCount() == 2u,
        "explicit realtime gate invalidation failed");

    std::cout
        << "SAMPLE_RATE_REALTIME_GATE=PASS\n";

    Model model;

    require(
        !model.processingAllowed(),
        "initial state must fail closed");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_INITIAL_CLOSED=PASS\n";

    require(
        model.prepare(96000.0),
        "96 kHz prepare failed");
    auto snapshot =
        model.snapshot();
    require(
        snapshot.state ==
            State::Prepared &&
        snapshot.prepareEpoch == 1 &&
        sameRate(
            snapshot.preparedRate,
            96000.0),
        "prepared state mismatch");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_PREPARE=PASS\n";

    auto decision =
        model.observeSampleRateDidChange(
            96000.005);
    require(
        decision.validNotification &&
        decision.processingAllowed &&
        !decision.reconfigurationRequired &&
        model.processingAllowed(),
        "same-rate notification invalidated prepared state");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_SAME_RATE_STABLE=PASS\n";

    decision =
        model.observeSampleRateDidChange(
            48000.0);
    snapshot =
        model.snapshot();
    require(
        decision.validNotification &&
        decision.newlyInvalidated &&
        decision.reconfigurationRequired &&
        !decision.processingAllowed &&
        snapshot.state ==
            State::ReconfigurationRequired &&
        snapshot.invalidationCount == 1 &&
        sameRate(
            snapshot.observedRate,
            48000.0),
        "rate change did not invalidate stale preparation");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_CHANGE_INVALIDATES=PASS\n";

    decision =
        model.observeSampleRateDidChange(
            48000.0);
    snapshot =
        model.snapshot();
    require(
        !decision.newlyInvalidated &&
        decision.reconfigurationRequired &&
        snapshot.invalidationCount == 1,
        "repeated pending notification created duplicate invalidation");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_PENDING_STABLE=PASS\n";

    require(
        model.prepare(48000.0),
        "48 kHz reprepare failed");
    snapshot =
        model.snapshot();
    require(
        model.processingAllowed() &&
        snapshot.prepareEpoch == 2 &&
        sameRate(
            snapshot.preparedRate,
            48000.0),
        "reprepare did not restore processing");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_REPREPARE=PASS\n";

    decision =
        model.observeSampleRateDidChange(
            0.0);
    snapshot =
        model.snapshot();
    require(
        !decision.validNotification &&
        decision.newlyInvalidated &&
        decision.reconfigurationRequired &&
        !model.processingAllowed() &&
        snapshot.invalidationCount == 2,
        "invalid sample-rate notification did not fail closed");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_INVALID_NOTIFICATION_CLOSED=PASS\n";

    model.dispose();
    snapshot =
        model.snapshot();
    require(
        snapshot.state ==
            State::Unprepared &&
        !model.processingAllowed() &&
        snapshot.prepareEpoch == 2,
        "dispose state mismatch");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_DISPOSE=PASS\n";

    require(
        !model.prepare(-1.0),
        "negative sample rate was accepted");
    require(
        !model.prepare(0.0),
        "zero sample rate was accepted");
    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_INVALID_PREPARE_REJECTED=PASS\n";

    std::cout
        << "SAMPLE_RATE_RECONFIGURATION_MODEL=PASS\n";
    return 0;
}
