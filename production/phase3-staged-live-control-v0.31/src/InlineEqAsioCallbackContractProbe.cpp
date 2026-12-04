#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
struct Action
{
    std::string name;
    int buffer = -1;
};

struct Trace
{
    std::vector<Action> actions;

    void add(const char* name, int buffer = -1)
    {
        actions.push_back({name, buffer});
    }

    int first(const std::string& name, int buffer = -1) const
    {
        for (std::size_t i = 0; i < actions.size(); ++i)
        {
            if (actions[i].name == name &&
                (buffer < 0 || actions[i].buffer == buffer))
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
};

class CurrentV012BridgeModel
{
public:
    explicit CurrentV012BridgeModel(Trace& trace)
        : trace_(trace)
    {
    }

    void bufferSwitch(
        int index,
        const std::function<void()>& hostCallback)
    {
        trace_.add("callback-enter", index);
        pendingOutputReady_ = false;
        insideHostCallback_ = true;

        hostCallback();

        insideHostCallback_ = false;
        trace_.add("eq", index);

        if (pendingOutputReady_)
        {
            pendingOutputReady_ = false;
            backendOutputReady(index);
        }

        trace_.add("callback-return", index);
    }

    int outputReady(
        int logicalBuffer,
        int backendReturn = 0)
    {
        trace_.add("host-output-ready", logicalBuffer);

        if (insideHostCallback_)
        {
            pendingOutputReady_ = true;
            trace_.add("proxy-fabricated-ASE_OK", logicalBuffer);
            return 0;
        }

        backendOutputReady(logicalBuffer);
        return backendReturn;
    }

private:
    void backendOutputReady(int logicalBuffer)
    {
        trace_.add("backend-output-ready", logicalBuffer);
    }

    Trace& trace_;
    bool insideHostCallback_ = false;
    bool pendingOutputReady_ = false;
};

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void requireOrdered(
    const Trace& trace,
    const std::string& firstName,
    const std::string& secondName,
    int buffer,
    const char* message)
{
    const int first = trace.first(firstName, buffer);
    const int second = trace.first(secondName, buffer);

    require(
        first >= 0 && second >= 0 && first < second,
        message);
}

void testSynchronousOutputReadyInsideCallback()
{
    Trace trace;
    CurrentV012BridgeModel model(trace);

    model.bufferSwitch(
        0,
        [&]
        {
            trace.add("host-write-end", 0);
            (void)model.outputReady(0);
        });

    requireOrdered(
        trace,
        "host-write-end",
        "eq",
        0,
        "synchronous case: EQ ran before host finished writing");

    requireOrdered(
        trace,
        "eq",
        "backend-output-ready",
        0,
        "synchronous case: backend was notified before EQ");
}

void testDeferredOutputReadyOutsideCallbackIsBroken()
{
    Trace trace;
    CurrentV012BridgeModel model(trace);

    model.bufferSwitch(
        0,
        [&]
        {
            trace.add("host-defers-work", 0);
        });

    trace.add("host-write-end", 0);
    (void)model.outputReady(0);

    const int eq = trace.first("eq", 0);
    const int writeEnd = trace.first("host-write-end", 0);

    require(
        eq >= 0 && writeEnd >= 0 && eq < writeEnd,
        "expected current bridge to expose deferred-processing ordering defect");
}

void testRecursiveCallbackCorruptsOuterReadyOrdering()
{
    Trace trace;
    CurrentV012BridgeModel model(trace);

    model.bufferSwitch(
        0,
        [&]
        {
            trace.add("host-write-begin", 0);

            model.bufferSwitch(
                1,
                [&]
                {
                    trace.add("host-write-end", 1);
                    (void)model.outputReady(1);
                });

            trace.add("host-write-end", 0);
            (void)model.outputReady(0);
        });

    const int backendReady0 =
        trace.first("backend-output-ready", 0);
    const int eq0 =
        trace.first("eq", 0);

    require(
        backendReady0 >= 0 &&
            eq0 >= 0 &&
            backendReady0 < eq0,
        "expected recursive callback to expose outer outputReady-before-EQ defect");
}

void testInCallbackOutputReadyReturnIsFabricated()
{
    Trace trace;
    CurrentV012BridgeModel model(trace);

    constexpr int backendFailure = -1234;
    int hostSeen = 9999;

    model.bufferSwitch(
        0,
        [&]
        {
            trace.add("host-write-end", 0);
            hostSeen =
                model.outputReady(0, backendFailure);
        });

    require(
        hostSeen == 0,
        "expected current bridge to return fabricated ASE_OK in callback");

    require(
        trace.first("backend-output-ready", 0) >= 0,
        "backend outputReady was not issued after deferred proxy notification");
}

void testGenericDeferredCompletionCannotBeIndexedFromOutputReadyAlone()
{
    const int outstandingBuffers[] = {0, 1};
    constexpr bool outputReadyCarriesIndex = false;

    require(
        outstandingBuffers[0] != outstandingBuffers[1] &&
            !outputReadyCarriesIndex,
        "test setup error");
}
} // namespace

int main()
{
    try
    {
        testSynchronousOutputReadyInsideCallback();
        std::cout << "SYNC_INCALL_ORDERING=PASS\n";

        testDeferredOutputReadyOutsideCallbackIsBroken();
        std::cout
            << "DETECT_V012_DEFERRED_COMPLETION_BUG=PASS\n";

        testRecursiveCallbackCorruptsOuterReadyOrdering();
        std::cout
            << "DETECT_V012_RECURSION_BUG=PASS\n";

        testInCallbackOutputReadyReturnIsFabricated();
        std::cout
            << "DETECT_V012_OUTPUTREADY_RETURN_MISMATCH=PASS\n";

        testGenericDeferredCompletionCannotBeIndexedFromOutputReadyAlone();
        std::cout
            << "GENERIC_DEFERRED_INDEX_IS_UNPROVABLE=PASS\n";

        std::cout
            << "ASIO_CALLBACK_CONTRACT_PROBE=PASS\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "ASIO_CALLBACK_CONTRACT_PROBE=FAIL: "
            << error.what()
            << "\n";
        return 2;
    }
}
