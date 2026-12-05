#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace InlineEqCallbackCompletion
{
enum class SlotState : std::uint32_t
{
    Idle = 0,
    Active = 1,
    ActiveCommitted = 2,
    Deferred = 3,
    Completing = 4
};

enum class FaultCode : std::uint32_t
{
    None = 0,
    InvalidBufferIndex = 1,
    InvalidThreadToken = 2,
    CrossThreadCallbackOverlap = 3,
    DeferredOverlap = 4,
    ReentrantBeforeCompletion = 5,
    CallbackDepthOverflow = 6,
    SlotBusy = 7,
    CallbackStackCorrupt = 8,
    CrossThreadReadyWhileCallbackActive = 9,
    DuplicateOutputReady = 10,
    AmbiguousDeferredReady = 11,
    InvalidSlotState = 12,
    CommitFailure = 13
};

enum class CallbackReturnAction
{
    Fault,
    AlreadyCommitted,
    CommitNow,
    Deferred
};

struct CallbackReturnDecision
{
    CallbackReturnAction action =
        CallbackReturnAction::Fault;
    int bufferIndex = -1;
};

enum class OutputReadyAction
{
    Fault,
    CommitAndNotify,
    ForwardDirect
};

struct OutputReadyDecision
{
    OutputReadyAction action =
        OutputReadyAction::Fault;
    int bufferIndex = -1;
};

class State
{
public:
    static constexpr std::size_t kSlotCount = 2;
    static constexpr std::size_t kMaxCallbackDepth = 2;

    State();

    void reset();

    bool beginCallback(
        int bufferIndex,
        std::uint32_t threadToken);

    CallbackReturnDecision hostCallbackReturned(
        int bufferIndex,
        bool directProcess,
        std::uint32_t threadToken);

    void synchronousCommitFinished(
        int bufferIndex,
        std::uint32_t threadToken);

    OutputReadyDecision beginOutputReady(
        std::uint32_t threadToken);

    void deferredCommitFinished(
        int bufferIndex);

    void forceFault(
        FaultCode code);

    bool faulted() const;
    FaultCode faultCode() const;
    std::uint64_t faultCount() const;
    SlotState slotState(int bufferIndex) const;
    std::uint32_t callbackOwnerThread() const;

private:
    bool validIndex(int bufferIndex) const;
    bool hasDeferredOrCompleting() const;
    void releaseOwnerIfOutermost(
        std::uint32_t threadToken);
    void setFault(FaultCode code);

    std::array<std::atomic<std::uint32_t>, kSlotCount>
        slots_{};

    std::atomic<std::uint32_t>
        callbackOwnerThread_{0};

    std::array<int, kMaxCallbackDepth>
        callbackStack_{{-1, -1}};

    std::size_t callbackDepth_ = 0;

    std::atomic<std::uint32_t>
        faultCode_{
            static_cast<std::uint32_t>(
                FaultCode::None)};

    std::atomic<std::uint64_t>
        faultCount_{0};
};

static_assert(
    std::atomic<std::uint32_t>::is_always_lock_free,
    "v0.34 callback completion state requires lock-free 32-bit atomics");

static_assert(
    std::atomic<std::uint64_t>::is_always_lock_free,
    "v0.34 callback completion diagnostics require lock-free 64-bit atomics");
} // namespace InlineEqCallbackCompletion
