#include "CallbackCompletionState.h"

namespace InlineEqCallbackCompletion
{
namespace
{
std::uint32_t raw(
    SlotState state)
{
    return static_cast<std::uint32_t>(
        state);
}

SlotState slotStateFromRaw(
    std::uint32_t value)
{
    return static_cast<SlotState>(
        value);
}
} // namespace

State::State()
{
    reset();
}

void State::reset()
{
    for (auto& slot :
         slots_)
    {
        slot.store(
            raw(
                SlotState::Idle),
            std::memory_order_relaxed);
    }

    callbackOwnerThread_.store(
        0,
        std::memory_order_relaxed);

    callbackStack_ =
        {{-1, -1}};
    callbackDepth_ =
        0;

    faultCode_.store(
        static_cast<std::uint32_t>(
            FaultCode::None),
        std::memory_order_relaxed);

    faultCount_.store(
        0,
        std::memory_order_relaxed);
}

bool State::validIndex(
    int bufferIndex) const
{
    return
        bufferIndex >= 0 &&
        bufferIndex <
            static_cast<int>(
                kSlotCount);
}

bool State::hasDeferredOrCompleting() const
{
    for (const auto& slot :
         slots_)
    {
        const SlotState state =
            slotStateFromRaw(
                slot.load(
                    std::memory_order_acquire));

        if (state ==
                SlotState::Deferred ||
            state ==
                SlotState::Completing)
        {
            return true;
        }
    }

    return false;
}

void State::setFault(
    FaultCode code)
{
    if (code ==
        FaultCode::None)
    {
        return;
    }

    std::uint32_t expected =
        static_cast<std::uint32_t>(
            FaultCode::None);

    faultCode_.compare_exchange_strong(
        expected,
        static_cast<std::uint32_t>(
            code),
        std::memory_order_acq_rel,
        std::memory_order_relaxed);

    faultCount_.fetch_add(
        1,
        std::memory_order_relaxed);
}

void State::forceFault(
    FaultCode code)
{
    setFault(
        code);
}

bool State::beginCallback(
    int bufferIndex,
    std::uint32_t threadToken)
{
    if (!validIndex(
            bufferIndex))
    {
        setFault(
            FaultCode::InvalidBufferIndex);
        return false;
    }

    if (threadToken == 0)
    {
        setFault(
            FaultCode::InvalidThreadToken);
        return false;
    }

    if (faulted())
        return false;

    std::uint32_t owner =
        callbackOwnerThread_.load(
            std::memory_order_acquire);

    if (owner == 0)
    {
        std::uint32_t expected = 0;

        if (!callbackOwnerThread_.compare_exchange_strong(
                expected,
                threadToken,
                std::memory_order_acq_rel,
                std::memory_order_acquire))
        {
            owner =
                expected;
        }
        else
        {
            owner =
                threadToken;
        }
    }

    if (owner !=
        threadToken)
    {
        setFault(
            FaultCode::CrossThreadCallbackOverlap);
        return false;
    }

    if (hasDeferredOrCompleting())
    {
        setFault(
            FaultCode::DeferredOverlap);
        releaseOwnerIfOutermost(
            threadToken);
        return false;
    }

    if (callbackDepth_ >=
        kMaxCallbackDepth)
    {
        setFault(
            FaultCode::CallbackDepthOverflow);
        releaseOwnerIfOutermost(
            threadToken);
        return false;
    }

    if (callbackDepth_ > 0)
    {
        const int olderIndex =
            callbackStack_[
                callbackDepth_ - 1];

        if (!validIndex(
                olderIndex) ||
            slotState(
                olderIndex) !=
                SlotState::ActiveCommitted)
        {
            setFault(
                FaultCode::ReentrantBeforeCompletion);
            releaseOwnerIfOutermost(
                threadToken);
            return false;
        }
    }

    std::uint32_t expectedState =
        raw(
            SlotState::Idle);

    if (!slots_[
            static_cast<std::size_t>(
                bufferIndex)]
             .compare_exchange_strong(
                 expectedState,
                 raw(
                     SlotState::Active),
                 std::memory_order_acq_rel,
                 std::memory_order_acquire))
    {
        setFault(
            FaultCode::SlotBusy);
        releaseOwnerIfOutermost(
            threadToken);
        return false;
    }

    callbackStack_[
        callbackDepth_++] =
        bufferIndex;

    return true;
}

CallbackReturnDecision
State::hostCallbackReturned(
    int bufferIndex,
    bool directProcess,
    std::uint32_t threadToken)
{
    CallbackReturnDecision result;
    result.bufferIndex =
        bufferIndex;

    if (!validIndex(
            bufferIndex) ||
        threadToken == 0)
    {
        setFault(
            !validIndex(bufferIndex)
                ? FaultCode::InvalidBufferIndex
                : FaultCode::InvalidThreadToken);
        return result;
    }

    const std::uint32_t owner =
        callbackOwnerThread_.load(
            std::memory_order_acquire);

    if (owner !=
            threadToken ||
        callbackDepth_ == 0 ||
        callbackStack_[
            callbackDepth_ - 1] !=
            bufferIndex)
    {
        setFault(
            FaultCode::CallbackStackCorrupt);

        slots_[
            static_cast<std::size_t>(
                bufferIndex)]
            .store(
                raw(
                    SlotState::Idle),
                std::memory_order_release);

        if (owner ==
            threadToken)
        {
            callbackDepth_ = 0;
            callbackStack_ =
                {{-1, -1}};
            callbackOwnerThread_.store(
                0,
                std::memory_order_release);
        }

        return result;
    }

    --callbackDepth_;
    callbackStack_[
        callbackDepth_] =
        -1;

    if (faulted())
    {
        slots_[
            static_cast<std::size_t>(
                bufferIndex)]
            .store(
                raw(
                    SlotState::Idle),
                std::memory_order_release);

        releaseOwnerIfOutermost(
            threadToken);
        return result;
    }

    const SlotState state =
        slotState(
            bufferIndex);

    if (state ==
        SlotState::ActiveCommitted)
    {
        slots_[
            static_cast<std::size_t>(
                bufferIndex)]
            .store(
                raw(
                    SlotState::Idle),
                std::memory_order_release);

        releaseOwnerIfOutermost(
            threadToken);

        result.action =
            CallbackReturnAction::AlreadyCommitted;
        return result;
    }

    if (state !=
        SlotState::Active)
    {
        setFault(
            FaultCode::InvalidSlotState);

        slots_[
            static_cast<std::size_t>(
                bufferIndex)]
            .store(
                raw(
                    SlotState::Idle),
                std::memory_order_release);

        releaseOwnerIfOutermost(
            threadToken);
        return result;
    }

    if (directProcess)
    {
        slots_[
            static_cast<std::size_t>(
                bufferIndex)]
            .store(
                raw(
                    SlotState::Completing),
                std::memory_order_release);

        result.action =
            CallbackReturnAction::CommitNow;
        return result;
    }

    slots_[
        static_cast<std::size_t>(
            bufferIndex)]
        .store(
            raw(
                SlotState::Deferred),
            std::memory_order_release);

    releaseOwnerIfOutermost(
        threadToken);

    result.action =
        CallbackReturnAction::Deferred;
    return result;
}

void State::synchronousCommitFinished(
    int bufferIndex,
    std::uint32_t threadToken)
{
    if (!validIndex(
            bufferIndex) ||
        threadToken == 0)
    {
        setFault(
            FaultCode::InvalidSlotState);
        return;
    }

    if (callbackOwnerThread_.load(
            std::memory_order_acquire) !=
        threadToken)
    {
        setFault(
            FaultCode::CallbackStackCorrupt);
        return;
    }

    std::uint32_t expected =
        raw(
            SlotState::Completing);

    if (!slots_[
            static_cast<std::size_t>(
                bufferIndex)]
             .compare_exchange_strong(
                 expected,
                 raw(
                     SlotState::Idle),
                 std::memory_order_acq_rel,
                 std::memory_order_acquire))
    {
        setFault(
            FaultCode::InvalidSlotState);
    }

    releaseOwnerIfOutermost(
        threadToken);
}

OutputReadyDecision
State::beginOutputReady(
    std::uint32_t threadToken)
{
    OutputReadyDecision result;

    if (threadToken == 0)
    {
        setFault(
            FaultCode::InvalidThreadToken);
        return result;
    }

    if (faulted())
        return result;

    const std::uint32_t owner =
        callbackOwnerThread_.load(
            std::memory_order_acquire);

    if (owner != 0)
    {
        if (owner !=
            threadToken)
        {
            setFault(
                FaultCode::CrossThreadReadyWhileCallbackActive);
            return result;
        }

        if (callbackDepth_ == 0)
        {
            setFault(
                FaultCode::CallbackStackCorrupt);
            return result;
        }

        const int bufferIndex =
            callbackStack_[
                callbackDepth_ - 1];

        if (!validIndex(
                bufferIndex))
        {
            setFault(
                FaultCode::CallbackStackCorrupt);
            return result;
        }

        std::uint32_t expected =
            raw(
                SlotState::Active);

        if (!slots_[
                static_cast<std::size_t>(
                    bufferIndex)]
             .compare_exchange_strong(
                 expected,
                 raw(
                     SlotState::ActiveCommitted),
                 std::memory_order_acq_rel,
                 std::memory_order_acquire))
        {
            setFault(
                expected ==
                    raw(
                        SlotState::ActiveCommitted)
                    ? FaultCode::DuplicateOutputReady
                    : FaultCode::InvalidSlotState);
            return result;
        }

        result.action =
            OutputReadyAction::CommitAndNotify;
        result.bufferIndex =
            bufferIndex;
        return result;
    }

    int deferredIndex = -1;
    int deferredCount = 0;
    int nonIdleCount = 0;

    for (std::size_t i = 0;
         i < slots_.size();
         ++i)
    {
        const SlotState state =
            slotStateFromRaw(
                slots_[i].load(
                    std::memory_order_acquire));

        if (state !=
            SlotState::Idle)
        {
            ++nonIdleCount;
        }

        if (state ==
            SlotState::Deferred)
        {
            deferredIndex =
                static_cast<int>(
                    i);
            ++deferredCount;
        }
    }

    if (deferredCount == 0 &&
        nonIdleCount == 0)
    {
        result.action =
            OutputReadyAction::ForwardDirect;
        return result;
    }

    if (deferredCount != 1 ||
        nonIdleCount != 1)
    {
        setFault(
            deferredCount > 1
                ? FaultCode::AmbiguousDeferredReady
                : FaultCode::InvalidSlotState);
        return result;
    }

    std::uint32_t expected =
        raw(
            SlotState::Deferred);

    if (!slots_[
            static_cast<std::size_t>(
                deferredIndex)]
             .compare_exchange_strong(
                 expected,
                 raw(
                     SlotState::Completing),
                 std::memory_order_acq_rel,
                 std::memory_order_acquire))
    {
        setFault(
            FaultCode::InvalidSlotState);
        return result;
    }

    result.action =
        OutputReadyAction::CommitAndNotify;
    result.bufferIndex =
        deferredIndex;
    return result;
}

void State::deferredCommitFinished(
    int bufferIndex)
{
    if (!validIndex(
            bufferIndex))
    {
        setFault(
            FaultCode::InvalidBufferIndex);
        return;
    }

    std::uint32_t expected =
        raw(
            SlotState::Completing);

    if (!slots_[
            static_cast<std::size_t>(
                bufferIndex)]
             .compare_exchange_strong(
                 expected,
                 raw(
                     SlotState::Idle),
                 std::memory_order_acq_rel,
                 std::memory_order_acquire))
    {
        setFault(
            FaultCode::InvalidSlotState);

        slots_[
            static_cast<std::size_t>(
                bufferIndex)]
            .store(
                raw(
                    SlotState::Idle),
                std::memory_order_release);
    }
}

void State::releaseOwnerIfOutermost(
    std::uint32_t threadToken)
{
    if (callbackDepth_ != 0)
        return;

    std::uint32_t expected =
        threadToken;

    callbackOwnerThread_.compare_exchange_strong(
        expected,
        0,
        std::memory_order_acq_rel,
        std::memory_order_acquire);
}

bool State::faulted() const
{
    return
        faultCode() !=
        FaultCode::None;
}

FaultCode State::faultCode() const
{
    return static_cast<FaultCode>(
        faultCode_.load(
            std::memory_order_acquire));
}

std::uint64_t State::faultCount() const
{
    return faultCount_.load(
        std::memory_order_relaxed);
}

SlotState State::slotState(
    int bufferIndex) const
{
    if (!validIndex(
            bufferIndex))
    {
        return SlotState::Idle;
    }

    return slotStateFromRaw(
        slots_[
            static_cast<std::size_t>(
                bufferIndex)]
            .load(
                std::memory_order_acquire));
}

std::uint32_t State::callbackOwnerThread() const
{
    return callbackOwnerThread_.load(
        std::memory_order_acquire);
}
} // namespace InlineEqCallbackCompletion
