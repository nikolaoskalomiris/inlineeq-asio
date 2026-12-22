// C2.5. No COM initialization, ETW session, renderer, file or endpoint access.
#include "C2PairEvidence.h"
#include <algorithm>
#include <cstdio>
#include <limits>
#include <tuple>

namespace
{
using namespace InlineEqApo::PairEvidence;
constexpr GUID TestId(UINT32 n) { return {n,0,0,{}}; }
constexpr Plan plan{1234,TestId(1),TestId(2),TestId(3)};

Sample Start(unsigned node)
{
    Sample s{};
    s.pid = plan.pid;
    s.plan = plan.id;
    s.wrapper = node == 2 ? plan.mfx : plan.sfx;
    s.maxFrames = 441;
    auto& r = s.r;
    r.instance = TestId(10 + node);
    r.generation = 1 + node; // Lock generations are local, not the shared plan.
    r.endpoint = JBL;
    r.mode = DefaultMode;
    r.locked = 1;
    r.initVersion = 3;
    r.channels = 2;
    r.tag = WAVE_FORMAT_IEEE_FLOAT;
    r.validBits = r.containerBits = 32;
    r.mask = 3;
    r.rate = 44100;
    r.childClass = node == 2 ? Gfx : Lfx;
    r.childMetadata = node == 2 ? GfxMetadata : LfxMetadata;
    return s;
}

// Feed actual small stereo buffers to the proposed classifier. Quiet SFX A
// uses valid zeros, quiet B uses logical silence. Model 384 frames per window
// with three different block sizes; no arithmetic equality of call counts.
void Advance(Sample& s, unsigned node, float left, float right)
{
    constexpr UINT32 sizes[]{64,128,96};
    const auto frames = sizes[node];
    std::array<float,256> data{};
    data[0] = left;
    data[frames * 2 - 1] = right;
    const bool silent = node == 1 && right == 0.f;
    for (unsigned n = 0; n < 384 / frames; ++n)
    {
        auto& r = s.r;
        ++r.calls;
        ++r.childCalls;
        r.childFrames += frames;
        if (silent) r.silentFrames += frames;
        else r.validFrames += frames;
        if (left != 0.f || right != 0.f) ++r.signalBlocks;
        const auto mask = Activity(data.data(),frames,silent ? BUFFER_SILENT : BUFFER_VALID);
        if (mask == Left) ++s.leftOnly;
        if (mask == Right) ++s.rightOnly;
        if (mask == Both) ++s.both;
    }
}

enum class Fault { None, OnlyAInOverlap, Alternating, MissingB, Crossfeed, Dropout, Tail, SwapStreams };
Trace Fixture(Fault fault = Fault::None)
{
    Trace t{true,0,{}};
    Sample s[]{Start(0),Start(1),Start(2)};
    for (unsigned group = 1; group <= 10; ++group)
    {
        const unsigned window = (group - 1) / 2;
        const float a = window == 1 || window == 2 ? 0.125f : 0.f;
        const float b = window == 2 || window == 3 ? -0.0625f : 0.f;
        if (group % 2 == 0)
        {
            const bool swap = fault == Fault::SwapStreams && window == 3;
            Advance(s[0],0,a,swap ? b : 0.f);
            Advance(s[1],1,0.f,swap ? 0.f : b);
            const bool dropB = (fault == Fault::OnlyAInOverlap && window == 2) || fault == Fault::MissingB;
            const bool leak = fault == Fault::Crossfeed && window == 1;
            const bool tail = fault == Fault::Tail && window == 4;
            if (!(fault == Fault::Dropout && window == 4))
                Advance(s[2],2,tail ? 0.125f : a,dropB ? 0.f : (leak ? a : b));
            if (fault == Fault::Alternating && window == 2)
            {
                // Same signals in aggregate, but never in the same post block.
                s[2].both -= 4;
                s[2].leftOnly += 2;
                s[2].rightOnly += 2;
            }
        }
        for (auto& sample : s) sample.capture = group;
        // Deliberately change enumeration order at every snapshot.
        for (unsigned i = 0; i < 3; ++i) t.samples.push_back(s[(i + group) % 3]);
    }
    return t;
}

// Show the ambiguity of v3 on this fixture, not just rejection by the new
// fields. Compare every counter explicitly; no struct padding comparison.
bool SameV3Counters(const Trace& a, const Trace& b)
{
    const auto counters = [](const InlineEqApo::C1::Record& r) {
        return std::tie(r.calls, r.validFrames, r.silentFrames, r.signalBlocks,
                        r.childCalls, r.childFrames, r.childErrors);
    };
    if (a.samples.size() != b.samples.size()) return false;
    for (size_t i = 0; i < a.samples.size(); ++i)
    {
        const auto& x = a.samples[i];
        const auto& y = b.samples[i];
        if (x.capture != y.capture || x.r.instance != y.r.instance || counters(x.r) != counters(y.r))
            return false;
    }
    return true;
}

bool Classifier()
{
    const float boundary[]{-0.00001f,0.00001f,std::numeric_limits<float>::infinity(),
                           std::numeric_limits<float>::quiet_NaN()};
    const float activity[]{-0.2f,0.f,0.f,0.1f};
    return Activity(boundary,2,BUFFER_VALID) == Quiet && Activity(activity,1,BUFFER_VALID) == Left &&
           Activity(activity + 2,1,BUFFER_VALID) == Right && Activity(activity,2,BUFFER_VALID) == Both &&
           Activity(activity,2,BUFFER_SILENT) == Quiet && Activity(nullptr,2,BUFFER_SILENT) == Quiet &&
           Activity(nullptr,1,BUFFER_VALID) == Invalid && Activity(activity,1,BUFFER_INVALID) == Invalid &&
           Activity(activity,0,BUFFER_VALID) == Invalid;
}
} // namespace

int main()
{
    if (!Classifier()) { std::puts("STEREO_ACTIVITY=FAIL"); return 1; }
    const Trace reference = Fixture();
    unsigned checks = 0, failed = 0;
    auto expect = [&](const char* name, const Trace& t, Result expected, const Plan& p) {
        ++checks;
        const auto result = Check(p,t);
        if (result != expected)
        {
            ++failed;
            std::printf("%s expected=%u actual=%u\n",name,unsigned(expected),unsigned(result));
        }
    };
    expect("complete",reference,Result::Consistent,plan);
    auto mutation = [&](const char* name, Result expected, auto change) {
        auto t = reference;
        change(t);
        expect(name,t,expected,plan);
    };
    mutation("reverse order",Result::Consistent,[](Trace& t) {
        for (size_t i = 0; i < t.samples.size(); i += 3) std::swap(t.samples[i],t.samples[i + 2]);
    });
    mutation("guard signal",Result::Consistent,[](Trace& t) {
        // Unscored transition between captures 4 and 5, not a steady window.
        for (auto& s : t.samples) if (s.capture >= 5 && s.wrapper == plan.mfx)
            Advance(s,2,0.125f,0.f);
    });
    auto invalid = plan;
    invalid.mfx = plan.sfx;
    expect("one wrapper",reference,Result::BadPlan,invalid);
    invalid = plan;
    invalid.sfx = Lfx;
    expect("recursive role",reference,Result::BadPlan,invalid);
    mutation("lost",Result::Incomplete,[](Trace& t){ ++t.lost; });
    mutation("incomplete drain",Result::Incomplete,[](Trace& t){ t.observerClosedCleanly = false; });
    mutation("missing",Result::Incomplete,[](Trace& t){ t.samples.pop_back(); });
    mutation("extra",Result::Incomplete,[](Trace& t){ t.samples.push_back(t.samples.back()); });
    mutation("capture splice",Result::Incomplete,[](Trace& t){ ++t.samples[4].capture; });
    mutation("replay",Result::WrongGraph,[](Trace& t){ t.samples[1] = t.samples[2]; });
    mutation("two post",Result::WrongGraph,[](Trace& t){
        t.samples[0] = Start(2);
        t.samples[0].capture = 1;
        t.samples[0].r.instance = TestId(30);
    });
    mutation("post bound to pre child",Result::WrongGraph,[](Trace& t) {
        for (auto& s : t.samples) if (s.wrapper == plan.mfx)
        {
            s.r.childClass = Lfx;
            s.r.childMetadata = LfxMetadata;
        }
    });
    mutation("zero capacity",Result::WrongGraph,[](Trace& t){ t.samples[0].maxFrames = 0; });
    mutation("impossible gap delta",Result::BadCounters,[](Trace& t) {
        // Both totals fit from zero. The gap adds a frame without a call.
        for (auto& s : t.samples) if (s.capture >= 5 && s.wrapper == plan.mfx)
        {
            ++s.r.validFrames;
            ++s.r.childFrames;
        }
    });
    auto graph = [&](const char* name, auto change) {
        mutation(name, Result::WrongGraph,[&](Trace& t){ change(t.samples.back()); });
    };
    graph("PID",[](Sample& s){ ++s.pid; });
    graph("plan",[](Sample& s){ ++s.plan.Data1; });
    graph("unknown role",[](Sample& s){ s.wrapper = TestId(31); });
    graph("new instance",[](Sample& s){ s.r.instance = TestId(32); });
    graph("relock",[](Sample& s){ ++s.r.generation; });
    graph("capacity changed",[](Sample& s){ ++s.maxFrames; });
    graph("wrong child",[](Sample& s){ s.r.childClass = Gfx; });
    graph("wrong metadata",[](Sample& s){ s.r.childMetadata = GfxMetadata; });
    graph("wrong endpoint",[](Sample& s){ s.r.endpoint = GUID_NULL; });
    graph("wrong mode",[](Sample& s){ s.r.mode = GUID_NULL; });
    graph("v2",[](Sample& s){ --s.r.initVersion; });
    graph("unlocked",[](Sample& s){ s.r.locked = 0; });
    graph("discovery",[](Sample& s){ s.r.discoveryOnly = 1; });
    graph("format",[](Sample& s){ s.r.rate = 48000; });
    graph("latency",[](Sample& s){ ++s.r.childLatency; });
    auto counters = [&](const char* name, auto change) {
        mutation(name, Result::BadCounters,[&](Trace& t){ change(t.samples.back()); });
    };
    counters("missing child",[](Sample& s){ --s.r.childCalls; });
    counters("extra child",[](Sample& s){ ++s.r.childCalls; });
    counters("child error",[](Sample& s){ ++s.r.childErrors; });
    counters("frame mismatch",[](Sample& s){ --s.r.childFrames; });
    counters("impossible capacity",[](Sample& s){ s.r.childFrames += 3000; s.r.validFrames += 3000; });
    counters("impossible block count",[](Sample& s){ s.r.calls = s.r.childCalls = 5000; });
    counters("regression",[](Sample& s){ --s.leftOnly; --s.r.signalBlocks; });
    counters("bin overflow",[](Sample& s){ s.both = UINT64_MAX; });
    counters("torn signal",[](Sample& s){ ++s.r.signalBlocks; });
    expect("stalled post",Fixture(Fault::Dropout),Result::NoProgress,plan);
    const auto dropped = Fixture(Fault::OnlyAInOverlap);
    const auto alternating = Fixture(Fault::Alternating);
    if (!SameV3Counters(reference,dropped) || !SameV3Counters(reference,alternating))
    {
        std::puts("V3_COUNTER_AMBIGUITY=NOT_REPRODUCED");
        return 1;
    }
    std::puts("V3_COUNTER_AMBIGUITY=REPRODUCED captures=10 instances=3 alternatives=2");
    expect("A only in overlap",dropped,Result::WrongSignal,plan);
    expect("alternating channels",alternating,Result::WrongSignal,plan);
    expect("B absent",Fixture(Fault::MissingB),Result::WrongSignal,plan);
    expect("crossfeed",Fixture(Fault::Crossfeed),Result::WrongSignal,plan);
    expect("late signal",Fixture(Fault::Tail),Result::WrongSignal,plan);
    expect("relabel solo",Fixture(Fault::SwapStreams),Result::WrongSignal,plan);
    std::printf("C2_PAIR_EVIDENCE_MODEL=%s cases=%u failed=%u NATIVE_PAIR=NOT_TESTED\n",
                failed ? "FAIL" : "PASS",checks,failed);
    return failed ? 1 : 0;
}
