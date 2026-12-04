#include "CallbackCompletionState.h"

#include <iostream>
#include <stdexcept>

namespace
{
using InlineEqCallbackCompletion::CallbackReturnAction;
using InlineEqCallbackCompletion::FaultCode;
using InlineEqCallbackCompletion::OutputReadyAction;
using InlineEqCallbackCompletion::SlotState;
using InlineEqCallbackCompletion::State;

void require(
    bool condition,
    const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void testSyncInCallback()
{
    State state;
    constexpr std::uint32_t tid = 10;

    require(
        state.beginCallback(0, tid),
        "sync incall begin failed");

    const auto ready =
        state.beginOutputReady(tid);

    require(
        ready.action ==
            OutputReadyAction::CommitAndNotify &&
        ready.bufferIndex == 0,
        "sync incall ready classification failed");

    require(
        state.slotState(0) ==
            SlotState::ActiveCommitted,
        "sync incall slot was not committed before backend notify");

    const auto returned =
        state.hostCallbackReturned(
            0,
            true,
            tid);

    require(
        returned.action ==
            CallbackReturnAction::AlreadyCommitted,
        "sync incall callback return classification failed");

    require(
        state.slotState(0) ==
            SlotState::Idle &&
        state.callbackOwnerThread() == 0 &&
        !state.faulted(),
        "sync incall state did not return idle");
}

void testSyncReturn()
{
    State state;
    constexpr std::uint32_t tid = 11;

    require(
        state.beginCallback(0, tid),
        "sync return begin failed");

    const auto returned =
        state.hostCallbackReturned(
            0,
            true,
            tid);

    require(
        returned.action ==
            CallbackReturnAction::CommitNow,
        "sync return did not request commit");

    require(
        state.callbackOwnerThread() ==
            tid,
        "owner released before synchronous commit finished");

    state.synchronousCommitFinished(
        0,
        tid);

    require(
        state.slotState(0) ==
            SlotState::Idle &&
        state.callbackOwnerThread() == 0 &&
        !state.faulted(),
        "sync return did not release after commit");
}

void testDeferredCompletion()
{
    State state;
    constexpr std::uint32_t callbackTid = 12;
    constexpr std::uint32_t workerTid = 13;

    require(
        state.beginCallback(
            0,
            callbackTid),
        "deferred begin failed");

    const auto returned =
        state.hostCallbackReturned(
            0,
            false,
            callbackTid);

    require(
        returned.action ==
            CallbackReturnAction::Deferred &&
        state.slotState(0) ==
            SlotState::Deferred &&
        state.callbackOwnerThread() == 0,
        "deferred return state failed");

    const auto ready =
        state.beginOutputReady(
            workerTid);

    require(
        ready.action ==
            OutputReadyAction::CommitAndNotify &&
        ready.bufferIndex == 0 &&
        state.slotState(0) ==
            SlotState::Completing,
        "deferred outputReady classification failed");

    state.deferredCommitFinished(
        0);

    require(
        state.slotState(0) ==
            SlotState::Idle &&
        !state.faulted(),
        "deferred completion did not return idle");
}

void testBackendReadyRecursion()
{
    State state;
    constexpr std::uint32_t tid = 20;

    require(
        state.beginCallback(0, tid),
        "outer begin failed");

    const auto outerReady =
        state.beginOutputReady(tid);

    require(
        outerReady.action ==
            OutputReadyAction::CommitAndNotify,
        "outer ready failed");

    // Model a backend outputReady() that recursively enters the next callback
    // before backend outputReady() returns to the proxy.
    require(
        state.beginCallback(1, tid),
        "same-thread recursion after outer commit was rejected");

    const auto innerReturn =
        state.hostCallbackReturned(
            1,
            true,
            tid);

    require(
        innerReturn.action ==
            CallbackReturnAction::CommitNow,
        "inner recursive frame did not request commit");

    state.synchronousCommitFinished(
        1,
        tid);

    const auto outerReturn =
        state.hostCallbackReturned(
            0,
            true,
            tid);

    require(
        outerReturn.action ==
            CallbackReturnAction::AlreadyCommitted &&
        !state.faulted(),
        "outer recursive frame did not close cleanly");
}

void testUnsafeRecursionFailsClosed()
{
    State state;
    constexpr std::uint32_t tid = 30;

    require(
        state.beginCallback(0, tid),
        "unsafe recursion outer begin failed");

    require(
        !state.beginCallback(1, tid),
        "unsafe recursion was accepted");

    require(
        state.faulted() &&
        state.faultCode() ==
            FaultCode::ReentrantBeforeCompletion,
        "unsafe recursion fault classification wrong");

    (void)state.hostCallbackReturned(
        0,
        true,
        tid);

    require(
        state.callbackOwnerThread() == 0,
        "unsafe recursion did not release owner");
}

void testDeferredOverlapFailsClosed()
{
    State state;
    constexpr std::uint32_t tid = 40;

    require(
        state.beginCallback(0, tid),
        "deferred-overlap first begin failed");

    const auto firstReturn =
        state.hostCallbackReturned(
            0,
            false,
            tid);

    require(
        firstReturn.action ==
            CallbackReturnAction::Deferred,
        "deferred-overlap first frame did not defer");

    require(
        !state.beginCallback(1, tid),
        "second callback accepted with unresolved deferred frame");

    require(
        state.faultCode() ==
            FaultCode::DeferredOverlap,
        "deferred-overlap fault classification wrong");
}

void testDuplicateReadyFailsClosed()
{
    State state;
    constexpr std::uint32_t tid = 50;

    require(
        state.beginCallback(0, tid),
        "duplicate-ready begin failed");

    const auto first =
        state.beginOutputReady(tid);

    require(
        first.action ==
            OutputReadyAction::CommitAndNotify,
        "duplicate-ready first outputReady failed");

    const auto second =
        state.beginOutputReady(tid);

    require(
        second.action ==
            OutputReadyAction::Fault &&
        state.faultCode() ==
            FaultCode::DuplicateOutputReady,
        "duplicate outputReady did not fail closed");

    (void)state.hostCallbackReturned(
        0,
        true,
        tid);
}

void testCrossThreadOverlapFailsClosed()
{
    State state;

    require(
        state.beginCallback(0, 60),
        "cross-thread outer begin failed");

    require(
        !state.beginCallback(1, 61),
        "cross-thread callback overlap was accepted");

    require(
        state.faultCode() ==
            FaultCode::CrossThreadCallbackOverlap,
        "cross-thread callback fault classification wrong");

    (void)state.hostCallbackReturned(
        0,
        true,
        60);
}

void testCapabilityForward()
{
    State state;

    const auto ready =
        state.beginOutputReady(
            70);

    require(
        ready.action ==
            OutputReadyAction::ForwardDirect &&
        !state.faulted(),
        "idle outputReady was not classified as direct forward");
}
} // namespace

int main()
{
    try
    {
        testSyncInCallback();
        std::cout << "COMPLETION_STATE_SYNC_INCALL=PASS\n";

        testSyncReturn();
        std::cout << "COMPLETION_STATE_SYNC_RETURN=PASS\n";

        testDeferredCompletion();
        std::cout << "COMPLETION_STATE_DEFERRED=PASS\n";

        testBackendReadyRecursion();
        std::cout << "COMPLETION_STATE_BACKEND_READY_RECURSION=PASS\n";

        testUnsafeRecursionFailsClosed();
        std::cout << "COMPLETION_STATE_UNSAFE_RECURSION_FAIL_CLOSED=PASS\n";

        testDeferredOverlapFailsClosed();
        std::cout << "COMPLETION_STATE_DEFERRED_OVERLAP_FAIL_CLOSED=PASS\n";

        testDuplicateReadyFailsClosed();
        std::cout << "COMPLETION_STATE_DUPLICATE_READY_FAIL_CLOSED=PASS\n";

        testCrossThreadOverlapFailsClosed();
        std::cout << "COMPLETION_STATE_CROSS_THREAD_FAIL_CLOSED=PASS\n";

        testCapabilityForward();
        std::cout << "COMPLETION_STATE_CAPABILITY_FORWARD=PASS\n";

        std::cout << "CALLBACK_COMPLETION_STATE_TESTS=PASS\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "CALLBACK_COMPLETION_STATE_TESTS=FAIL: "
            << error.what()
            << "\n";
        return 2;
    }
}
