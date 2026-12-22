#pragma once
// C2.5 interval rules shared by the synthetic test and private C2.6 reader.
// The v3 Record stays intact, including in the original JBL diagnostic DLL.
#if !defined(INLINEEQ_C25_MODEL) && !defined(INLINEEQ_APO_C2_PAIR_TRACE)
#error Only the evidence tests and private host may include these rules
#endif
#include "C1Observation.h"
#include <array>
#include <cstring>
#include <vector>

namespace InlineEqApo::PairEvidence
{
// Independent expectations from the JBL driver baseline and C2.4 controls.
inline constexpr GUID JBL{0xa241e400,0xaaa6,0x4120,{0x8b,0xb8,0xd6,0x75,0x42,0x19,0x85,0x60}};
inline constexpr GUID DefaultMode{0xc18e2f7e,0x933d,0x4965,{0xb7,0xd1,0x1e,0xef,0x22,0x8d,0x2a,0xf3}};
inline constexpr CLSID Lfx{0xc9453e73,0x8c5c,0x4463,{0x99,0x84,0xaf,0x8b,0xab,0x2f,0x54,0x47}};
inline constexpr CLSID LfxMetadata{0x62dc1a93,0xae24,0x464c,{0xa4,0x3e,0x45,0x2f,0x82,0x4c,0x42,0x50}};
inline constexpr CLSID Gfx{0x13ab3ebd,0x137e,0x4903,{0x9d,0x89,0x60,0xbe,0x82,0x77,0xfd,0x17}};
inline constexpr CLSID GfxMetadata{0x637c490d,0xeee3,0x4c0a,{0x97,0x3f,0x37,0x19,0x58,0x80,0x2d,0xa2}};

// Model the stereo extension to C1's whole-block signal counter. Never
// inspect logically silent storage. Only use on validated stereo float32.
enum Mask : unsigned { Quiet = 0, Left = 1, Right = 2, Both = 3, Invalid = 4 };
inline Mask Activity(const float* stereo, UINT32 frames, APO_BUFFER_FLAGS flags) noexcept
{
    if (!frames) return Invalid;
    if (flags == BUFFER_SILENT) return Quiet;
    if (flags != BUFFER_VALID || !stereo) return Invalid;
    unsigned mask = 0;
    for (size_t i = 0; i < size_t(frames) * 2 && mask != Both; ++i)
    {
        UINT32 bits;
        std::memcpy(&bits, stereo + i, sizeof(bits));
        const auto magnitude = bits & 0x7fffffffu;
        if (magnitude > 0x3727c5acu && magnitude < 0x7f800000u) mask |= 1u << (i & 1);
    }
    return static_cast<Mask>(mask);
}

struct Plan
{
    DWORD pid;
    GUID id, sfx, mfx;
};
struct Sample
{
    C1::Record r;
    DWORD pid;
    GUID plan, wrapper;
    UINT32 capture, maxFrames;
    UINT64 leftOnly, rightOnly, both;
};
struct Trace
{
    bool observerClosedCleanly = false;
    UINT64 lost = 0; // includes real-time buffers
    std::vector<Sample> samples; // ordered captures, arbitrary order within each capture
};
enum class Result { Consistent, BadPlan, Incomplete, WrongGraph, BadCounters, NoProgress, WrongSignal };

inline bool Graph(const Sample& s, const Plan& p)
{
    const auto& r = s.r;
    const bool isPre = s.wrapper == p.sfx;
    return s.pid == p.pid && s.plan == p.id && (isPre || s.wrapper == p.mfx) &&
        s.maxFrames && r.instance != GUID{} && r.generation && r.locked == 1 &&
        r.initVersion == 3 && !r.discoveryOnly && r.endpoint == JBL && r.mode == DefaultMode &&
        r.channels == 2 && r.mask == 3 && r.rate == 44100 && r.tag == WAVE_FORMAT_IEEE_FLOAT &&
        r.validBits == 32 && r.containerBits == 32 && r.childLatency == 0 &&
        r.childClass == (isPre ? Lfx : Gfx) && r.childMetadata == (isPre ? LfxMetadata : GfxMetadata);
}

// Apply the same conservation checks from zero and across EVERY capture gap.
// Bounds are per lock, not a presumption of a 441-frame MFX quantum.
inline bool Counters(const Sample& s, const Sample& last)
{
    const auto& r = s.r;
    const auto& p = last.r;
    if (r.childErrors || r.calls != r.childCalls || r.calls > UINT32_MAX ||
        r.validFrames > r.childFrames || r.childFrames - r.validFrames != r.silentFrames ||
        r.calls < p.calls || r.validFrames < p.validFrames || r.silentFrames < p.silentFrames ||
        r.signalBlocks < p.signalBlocks || s.leftOnly < last.leftOnly ||
        s.rightOnly < last.rightOnly || s.both < last.both) return false;
    const auto calls = r.calls - p.calls, signal = r.signalBlocks - p.signalBlocks;
    const auto valid = r.validFrames - p.validFrames, silent = r.silentFrames - p.silentFrames;
    const auto left = s.leftOnly - last.leftOnly, right = s.rightOnly - last.rightOnly;
    if (signal > calls || signal > valid || left > signal || right > signal - left ||
        s.both - last.both != signal - left - right) return false;
    // Each nonempty block is valid OR silent. Check possible allocation of
    // frames between calls without adding potentially untrusted large counts.
    const auto minimum = [&](UINT64 frames) { return frames ? 1 + (frames - 1) / s.maxFrames : 0; };
    const auto silentCalls = minimum(silent);
    return r.childFrames - p.childFrames >= calls && silentCalls <= calls &&
        minimum(valid) <= calls - silentCalls && signal <= calls - silentCalls;
}

inline bool Follows(const Sample& start, const Sample& end, Mask expected)
{
    const auto calls = end.r.calls - start.r.calls;
    if (expected == Quiet) return end.r.signalBlocks == start.r.signalBlocks;
    if (expected == Left) return end.leftOnly - start.leftOnly == calls;
    if (expected == Right) return end.rightOnly - start.rightOnly == calls;
    return end.both - start.both == calls;
}

inline Result Check(const Plan& plan, const Trace& trace)
{
    if (!plan.pid || plan.id == GUID{} || plan.sfx == plan.mfx) return Result::BadPlan;
    for (const auto& role : {plan.sfx, plan.mfx})
        if (role == GUID{} || role == plan.id || role == Lfx || role == Gfx ||
            role == LfxMetadata || role == GfxMetadata) return Result::BadPlan;
    // Two possible assignments of the independently observed SFX instances.
    // A single assignment must explain all five windows; never relabel by window.
    constexpr Mask a[]{Quiet, Left, Left, Quiet, Quiet};
    constexpr Mask b[]{Quiet, Quiet, Right, Right, Quiet};
    constexpr Mask m[]{Quiet, Left, Both, Right, Quiet};
    constexpr size_t captures = 10;
    if (!trace.observerClosedCleanly || trace.lost || trace.samples.size() != captures * 3)
        return Result::Incomplete;
    std::array<Sample, 3> prev{};
    bool firstIsA = true, firstIsB = true;
    for (size_t group = 0; group < captures; ++group)
    {
        std::array<const Sample*, 3> current{};
        for (size_t i = 0; i < 3; ++i)
        {
            const auto& s = trace.samples[3 * group + i];
            if (s.capture != group + 1) return Result::Incomplete;
            if (!Graph(s, plan)) return Result::WrongGraph;
            size_t slot = 2;
            if (s.wrapper == plan.sfx)
                slot = group ? size_t(s.r.instance != prev[0].r.instance) : size_t(current[0] != nullptr);
            if (current[slot]) return Result::WrongGraph;
            for (const auto* other : current)
                if (other && other->r.instance == s.r.instance) return Result::WrongGraph;
            const auto& old = prev[slot];
            if (group && (old.r.instance != s.r.instance || old.r.generation != s.r.generation ||
                          old.maxFrames != s.maxFrames)) return Result::WrongGraph;
            if (!Counters(s, old)) return Result::BadCounters;
            current[slot] = &s;
        }
        if (group % 2)
        {
            for (size_t i = 0; i < 3; ++i)
                if (prev[i].r.calls == current[i]->r.calls) return Result::NoProgress;
            const size_t w = group / 2;
            firstIsA &= Follows(prev[0], *current[0], a[w]) && Follows(prev[1], *current[1], b[w]);
            firstIsB &= Follows(prev[0], *current[0], b[w]) && Follows(prev[1], *current[1], a[w]);
            if ((!firstIsA && !firstIsB) || !Follows(prev[2], *current[2], m[w])) return Result::WrongSignal;
        }
        for (size_t i = 0; i < 3; ++i) prev[i] = *current[i];
    }
    return Result::Consistent;
}
} // namespace InlineEqApo::PairEvidence
