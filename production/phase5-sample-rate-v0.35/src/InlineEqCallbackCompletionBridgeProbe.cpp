#include <array>
#include <cstdint>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
constexpr int kAseInvalidMode = -997;

struct Action
{
    std::string name;
    int buffer = -1;
};

struct Trace
{
    std::vector<Action> actions;

    void add(
        const std::string& name,
        int buffer = -1)
    {
        actions.push_back(
            {name, buffer});
    }

    int first(
        const std::string& name,
        int buffer = -1) const
    {
        for (std::size_t i = 0;
             i < actions.size();
             ++i)
        {
            if (actions[i].name == name &&
                (buffer < 0 ||
                 actions[i].buffer == buffer))
            {
                return static_cast<int>(i);
            }
        }

        return -1;
    }

    int count(
        const std::string& name,
        int buffer = -1) const
    {
        int result = 0;

        for (const auto& action :
             actions)
        {
            if (action.name == name &&
                (buffer < 0 ||
                 action.buffer == buffer))
            {
                ++result;
            }
        }

        return result;
    }
};

enum class SlotState
{
    Idle,
    Active,
    Deferred
};

struct Slot
{
    SlotState state =
        SlotState::Idle;
    bool committed = false;
    std::uint64_t sequence = 0;
};

class CompletionBridgeModel
{
public:
    explicit CompletionBridgeModel(
        Trace& trace,
        int backendOutputReadyResult = 0)
        : trace_(trace),
          backendOutputReadyResult_(
              backendOutputReadyResult)
    {
    }

    void setEqEnabled(
        bool enabled)
    {
        eqEnabled_ = enabled;
    }

    void start()
    {
        trace_.add(
            "initial-prefill-commit",
            1);

        if (eqEnabled_)
            trace_.add("eq", 1);
        else
            trace_.add("copy-raw", 1);

        trace_.add(
            "backend-start");
    }

    void bufferSwitch(
        int index,
        bool directProcess,
        const std::function<void()>& hostCallback)
    {
        requireBufferIndex(index);

        trace_.add(
            "callback-enter",
            index);

        clearDestination(
            index);

        if (faulted_)
        {
            trace_.add(
                "fault-silence",
                index);
            trace_.add(
                "callback-return",
                index);
            return;
        }

        if (hasDeferredFrame())
        {
            fault(
                "deferred-overlap",
                index);
            trace_.add(
                "callback-return",
                index);
            return;
        }

        if (!activeStack_.empty())
        {
            const int older =
                activeStack_.back();

            if (!slots_[
                    static_cast<std::size_t>(
                        older)]
                     .committed)
            {
                fault(
                    "reentrant-before-completion",
                    index);
                trace_.add(
                    "callback-return",
                    index);
                return;
            }
        }

        Slot& slot =
            slots_[
                static_cast<std::size_t>(
                    index)];

        if (slot.state !=
            SlotState::Idle)
        {
            fault(
                "slot-not-idle",
                index);
            trace_.add(
                "callback-return",
                index);
            return;
        }

        slot.state =
            SlotState::Active;
        slot.committed =
            false;
        slot.sequence =
            ++sequence_;

        activeStack_.push_back(
            index);

        hostCallback();

        if (activeStack_.empty() ||
            activeStack_.back() !=
                index)
        {
            fault(
                "callback-stack-corrupt",
                index);
        }
        else
        {
            activeStack_.pop_back();
        }

        if (!faulted_)
        {
            if (slot.committed)
            {
                slot.state =
                    SlotState::Idle;
            }
            else if (directProcess)
            {
                (void)commit(
                    index,
                    false);
                slot.state =
                    SlotState::Idle;
            }
            else
            {
                slot.state =
                    SlotState::Deferred;
                trace_.add(
                    "deferred",
                    index);
            }
        }

        trace_.add(
            "callback-return",
            index);
    }

    int outputReady()
    {
        trace_.add(
            "host-output-ready");

        if (faulted_)
            return kAseInvalidMode;

        if (!activeStack_.empty())
        {
            const int index =
                activeStack_.back();

            Slot& slot =
                slots_[
                    static_cast<std::size_t>(
                        index)];

            if (slot.state !=
                    SlotState::Active ||
                slot.committed)
            {
                fault(
                    "duplicate-output-ready",
                    index);
                return kAseInvalidMode;
            }

            slot.committed =
                true;

            return commit(
                index,
                true);
        }

        int deferredIndex = -1;
        int deferredCount = 0;

        for (std::size_t i = 0;
             i < slots_.size();
             ++i)
        {
            if (slots_[i].state ==
                SlotState::Deferred)
            {
                deferredIndex =
                    static_cast<int>(
                        i);
                ++deferredCount;
            }
        }

        if (deferredCount == 1)
        {
            Slot& slot =
                slots_[
                    static_cast<std::size_t>(
                        deferredIndex)];

            slot.committed =
                true;

            const int result =
                commit(
                    deferredIndex,
                    true);

            slot.state =
                SlotState::Idle;

            return result;
        }

        if (deferredCount > 1)
        {
            fault(
                "ambiguous-deferred-ready",
                -1);
            return kAseInvalidMode;
        }

        trace_.add(
            "backend-output-ready-capability");

        return backendOutputReadyResult_;
    }

    bool faulted() const
    {
        return faulted_;
    }

    std::size_t slotCount() const
    {
        return slots_.size();
    }

private:
    void requireBufferIndex(
        int index)
    {
        if (index < 0 ||
            index > 1)
        {
            throw std::runtime_error(
                "invalid test buffer index");
        }
    }

    bool hasDeferredFrame() const
    {
        for (const auto& slot :
             slots_)
        {
            if (slot.state ==
                SlotState::Deferred)
            {
                return true;
            }
        }

        return false;
    }

    void clearDestination(
        int index)
    {
        trace_.add(
            "clear-destination",
            index);
    }

    int commit(
        int index,
        bool callBackendOutputReady)
    {
        if (eqEnabled_)
            trace_.add("eq", index);
        else
            trace_.add("copy-raw", index);

        trace_.add(
            "commit",
            index);

        if (callBackendOutputReady)
        {
            trace_.add(
                "backend-output-ready",
                index);
            return backendOutputReadyResult_;
        }

        return 0;
    }

    void fault(
        const char* reason,
        int index)
    {
        faulted_ = true;
        trace_.add(
            std::string(
                "bridge-fault:") +
                reason,
            index);
    }

    Trace& trace_;
    int backendOutputReadyResult_ = 0;
    bool eqEnabled_ = true;
    bool faulted_ = false;
    std::uint64_t sequence_ = 0;
    std::array<Slot, 2> slots_{};
    std::vector<int> activeStack_;
};

void require(
    bool condition,
    const char* message)
{
    if (!condition)
        throw std::runtime_error(
            message);
}

void requireOrdered(
    const Trace& trace,
    const char* firstName,
    const char* secondName,
    int buffer,
    const char* message)
{
    const int first =
        trace.first(
            firstName,
            buffer);
    const int second =
        trace.first(
            secondName,
            buffer);

    require(
        first >= 0 &&
            second >= 0 &&
            first < second,
        message);
}

void testSyncInCallbackActualResult()
{
    Trace trace;
    constexpr int backendFailure =
        -1234;
    CompletionBridgeModel model(
        trace,
        backendFailure);

    int hostSeen = 0;

    model.bufferSwitch(
        0,
        true,
        [&]
        {
            trace.add(
                "host-write-end",
                0);
            hostSeen =
                model.outputReady();
        });

    require(
        hostSeen == backendFailure,
        "in-callback outputReady did not return backend result");

    requireOrdered(
        trace,
        "host-write-end",
        "eq",
        0,
        "EQ ran before host completion");

    requireOrdered(
        trace,
        "eq",
        "backend-output-ready",
        0,
        "backend outputReady ran before EQ");

    requireOrdered(
        trace,
        "backend-output-ready",
        "callback-return",
        0,
        "callback returned before backend outputReady");
}

void testSyncReturnCompletion()
{
    Trace trace;
    CompletionBridgeModel model(
        trace);

    model.bufferSwitch(
        0,
        true,
        [&]
        {
            trace.add(
                "host-write-end",
                0);
        });

    requireOrdered(
        trace,
        "host-write-end",
        "eq",
        0,
        "directProcess=true return did not complete after host write");

    require(
        trace.count(
            "backend-output-ready",
            0) == 0,
        "backend outputReady fabricated when host did not call it");
}

void testDeferredFalseCompletion()
{
    Trace trace;
    constexpr int backendResult =
        77;
    CompletionBridgeModel model(
        trace,
        backendResult);

    model.bufferSwitch(
        0,
        false,
        [&]
        {
            trace.add(
                "host-defers",
                0);
        });

    require(
        trace.first(
            "commit",
            0) < 0,
        "directProcess=false committed at callback return");

    trace.add(
        "host-write-end",
        0);

    const int hostSeen =
        model.outputReady();

    require(
        hostSeen == backendResult,
        "deferred outputReady did not return backend result");

    requireOrdered(
        trace,
        "host-write-end",
        "eq",
        0,
        "deferred EQ ran before host completion");

    requireOrdered(
        trace,
        "eq",
        "backend-output-ready",
        0,
        "deferred backend outputReady ran before EQ");
}

void testReentrantAfterOuterCompletion()
{
    Trace trace;
    CompletionBridgeModel model(
        trace);

    model.bufferSwitch(
        0,
        true,
        [&]
        {
            trace.add(
                "host-write-end",
                0);
            (void)model.outputReady();

            model.bufferSwitch(
                1,
                true,
                [&]
                {
                    trace.add(
                        "host-write-end",
                        1);
                });
        });

    require(
        !model.faulted(),
        "safe recursion after outer completion faulted");

    const int outerCommit =
        trace.first(
            "commit",
            0);
    const int innerEnter =
        trace.first(
            "callback-enter",
            1);

    require(
        outerCommit >= 0 &&
            innerEnter >= 0 &&
            outerCommit < innerEnter,
        "recursive callback entered before outer commit");

    require(
        trace.first(
            "commit",
            1) >= 0,
        "recursive inner buffer was not committed");
}

void testReentrantBeforeCompletionFailsClosed()
{
    Trace trace;
    CompletionBridgeModel model(
        trace);

    model.bufferSwitch(
        0,
        true,
        [&]
        {
            model.bufferSwitch(
                1,
                true,
                [&]
                {
                    trace.add(
                        "host-write-end",
                        1);
                });
        });

    require(
        model.faulted(),
        "unsafe recursion did not fail closed");

    require(
        trace.first(
            "bridge-fault:reentrant-before-completion",
            1) >= 0,
        "unsafe recursion fault classification missing");

    require(
        trace.first(
            "clear-destination",
            1) >= 0,
        "unsafe recursive destination was not cleared");

    require(
        trace.first(
            "commit",
            1) < 0,
        "unsafe recursive buffer was committed");
}

void testDeferredOverlapFailsClosed()
{
    Trace trace;
    CompletionBridgeModel model(
        trace);

    model.bufferSwitch(
        0,
        false,
        []
        {
        });

    model.bufferSwitch(
        1,
        false,
        []
        {
        });

    require(
        model.faulted(),
        "second callback with unresolved deferred frame did not fault");

    require(
        trace.first(
            "bridge-fault:deferred-overlap",
            1) >= 0,
        "deferred-overlap classification missing");

    require(
        trace.first(
            "commit",
            0) < 0 &&
        trace.first(
            "commit",
            1) < 0,
        "ambiguous deferred buffer was committed");
}

void testDuplicateReadyFailsClosed()
{
    Trace trace;
    CompletionBridgeModel model(
        trace);

    model.bufferSwitch(
        0,
        true,
        [&]
        {
            (void)model.outputReady();
            const int second =
                model.outputReady();

            require(
                second ==
                    kAseInvalidMode,
                "duplicate outputReady did not return invalid mode");
        });

    require(
        model.faulted(),
        "duplicate outputReady did not fault");

    require(
        trace.count(
            "backend-output-ready",
            0) == 1,
        "duplicate outputReady reached backend more than once");
}

void testCapabilityForward()
{
    Trace trace;
    constexpr int backendResult =
        -1000;
    CompletionBridgeModel model(
        trace,
        backendResult);

    const int result =
        model.outputReady();

    require(
        result == backendResult,
        "capability outputReady result was not forwarded");

    require(
        trace.count(
            "backend-output-ready-capability") == 1,
        "capability outputReady was not classified");
}

void testInitialPrefillB()
{
    Trace trace;
    CompletionBridgeModel model(
        trace);

    model.start();

    requireOrdered(
        trace,
        "initial-prefill-commit",
        "eq",
        1,
        "initial buffer B was not committed before EQ");

    const int eq =
        trace.first(
            "eq",
            1);
    const int start =
        trace.first(
            "backend-start");

    require(
        eq >= 0 &&
            start >= 0 &&
            eq < start,
        "backend started before prefilled buffer B was processed");
}

void testBypassCopiesRaw()
{
    Trace trace;
    CompletionBridgeModel model(
        trace);

    model.setEqEnabled(
        false);

    model.bufferSwitch(
        0,
        true,
        [&]
        {
            trace.add(
                "host-write-end",
                0);
        });

    require(
        trace.first(
            "copy-raw",
            0) >= 0,
        "bypass did not copy shadow samples");

    require(
        trace.first(
            "eq",
            0) < 0,
        "bypass unexpectedly applied EQ");
}
} // namespace

int main()
{
    try
    {
        testSyncInCallbackActualResult();
        std::cout
            << "BRIDGE_SYNC_INCALL_RESULT=PASS\n";

        testSyncReturnCompletion();
        std::cout
            << "BRIDGE_SYNC_RETURN_COMPLETION=PASS\n";

        testDeferredFalseCompletion();
        std::cout
            << "BRIDGE_DEFERRED_FALSE_COMPLETION=PASS\n";

        testReentrantAfterOuterCompletion();
        std::cout
            << "BRIDGE_REENTRANT_AFTER_COMPLETION=PASS\n";

        testReentrantBeforeCompletionFailsClosed();
        std::cout
            << "BRIDGE_REENTRANT_BEFORE_COMPLETION_FAIL_CLOSED=PASS\n";

        testDeferredOverlapFailsClosed();
        std::cout
            << "BRIDGE_DEFERRED_OVERLAP_FAIL_CLOSED=PASS\n";

        testDuplicateReadyFailsClosed();
        std::cout
            << "BRIDGE_DUPLICATE_READY_FAIL_CLOSED=PASS\n";

        testCapabilityForward();
        std::cout
            << "BRIDGE_CAPABILITY_FORWARD=PASS\n";

        testInitialPrefillB();
        std::cout
            << "BRIDGE_INITIAL_PREFILL_B=PASS\n";

        testBypassCopiesRaw();
        std::cout
            << "BRIDGE_BYPASS_COPY=PASS\n";

        Trace trace;
        CompletionBridgeModel fixedSlots(
            trace);
        require(
            fixedSlots.slotCount() == 2,
            "bridge model is not fixed to two ASIO halves");

        std::cout
            << "BRIDGE_FIXED_TWO_SLOT_MODEL=PASS\n";
        std::cout
            << "CALLBACK_COMPLETION_BRIDGE_MODEL=PASS\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "CALLBACK_COMPLETION_BRIDGE_MODEL=FAIL: "
            << error.what()
            << "\n";
        return 2;
    }
}
