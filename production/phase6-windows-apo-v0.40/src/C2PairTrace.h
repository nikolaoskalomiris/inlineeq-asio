#pragma once
// C2.6 x64 private-host format. Never decode a native v2/v3 event as a pair.
#include "C2PairEvidence.h"
#include <type_traits>

namespace InlineEqApo::PairTrace
{
using namespace PairEvidence;
using C1::Stage;
inline constexpr GUID Provider{0x52950ce1,0x645f,0x4371,{0x90,0xac,0x36,0x93,0x81,0xdd,0xaf,0x26}};
inline constexpr GUID HostPlan{0x21716d00,0x5ded,0x4ab3,{0x98,0xba,0xfb,0x61,0xaf,0x7d,0x59,0x41}};
inline constexpr UCHAR Version = 4;
struct Wire
{
    GUID run;
    Sample sample;
};
static_assert(sizeof(Wire) == 272 && std::is_trivially_copyable_v<Wire>);
struct Entry { Stage stage; Wire wire; };
struct Batch
{
    // Each of three objects: create/init/lock, ten snapshots, unlock/release.
    std::array<Entry,45> events{};
    size_t count = 0;
    bool invalid = false;

    // Called only by the reader thread. Retain the first bad-event verdict,
    // even if exactly 45 otherwise acceptable records arrive later.
    void Receive(DWORD pid, UCHAR version, USHORT id, const void* data, size_t bytes) noexcept
    {
        if (version != Version || id < 1 || id > 6 || !data || bytes != sizeof(Wire) || count == events.size())
        {
            invalid = true;
            return;
        }
        auto& e = events[count++];
        e.stage = static_cast<Stage>(id - 1);
        std::memcpy(&e.wire, data, bytes);
        if (e.wire.sample.pid != pid) invalid = true;
    }
};

// Check the envelope and full lifecycle *before* scoring the stable intervals.
// This host controls all calls. No audio runs before capture 1 or after 10.
inline bool Verify(const Batch& batch, const Plan& plan, REFGUID run, bool clean, UINT64 lost)
{
    if (!clean || lost || batch.invalid || batch.count != batch.events.size() || run == GUID{}) return false;
    struct State
    {
        GUID id{}, wrapper{};
        Stage stage = Stage::Created;
        UINT32 snapshots = 0;
        Sample last{};
    };
    std::array<State,3> nodes{};
    size_t created = 0;
    Trace trace{clean,lost,{}};
    trace.samples.reserve(30);
    for (const auto& event : batch.events)
    {
        const auto& s = event.wire.sample;
        const auto& r = s.r;
        if (event.wire.run != run || s.pid != plan.pid || s.plan != plan.id || r.instance == GUID{} ||
            (event.stage != Stage::Snapshot && s.capture) || r.discoveryOnly || r.childErrors) return false;
        State* node = nullptr;
        for (auto& n : nodes) if (n.id == r.instance) node = &n;
        if (event.stage == Stage::Created)
        {
            // Construction precedes assigning the immutable factory role.
            if (node || created == nodes.size() || s.wrapper != GUID{} || r.locked || r.initVersion ||
                r.generation || r.calls || r.childFrames || r.childCalls || r.signalBlocks) return false;
            nodes[created++].id = r.instance;
            continue;
        }
        if (!node || r.endpoint != JBL || r.mode != DefaultMode || r.initVersion != 3 ||
            (s.wrapper != plan.sfx && s.wrapper != plan.mfx)) return false;
        if (event.stage == Stage::Initialized)
        {
            if (node->stage != Stage::Created || r.locked || r.generation || r.calls || r.childFrames ||
                r.childCalls || r.signalBlocks) return false;
            node->wrapper = s.wrapper;
        }
        else
        {
            const bool final = event.stage == Stage::Unlocked || event.stage == Stage::Released;
            if (s.wrapper != node->wrapper || r.locked != unsigned(!final)) return false;
            auto identity = s;
            identity.r.locked = 1; // Graph checks locked-format fields; lifecycle bit checked above.
            if (!Graph(identity,plan)) return false;
            if (event.stage == Stage::Locked)
            {
                if (node->stage != Stage::Initialized || r.calls || !Counters(s,{})) return false;
            }
            else
            {
                if (s.maxFrames != node->last.maxFrames || r.generation != node->last.r.generation ||
                    !Counters(s,node->last)) return false;
                if (event.stage == Stage::Snapshot)
                {
                    if ((node->stage != Stage::Locked && node->stage != Stage::Snapshot) ||
                        s.capture != ++node->snapshots || s.capture > 10 || (s.capture == 1 && r.calls)) return false;
                    trace.samples.push_back(s);
                }
                else
                {
                    if (!final || node->snapshots != 10 || trace.samples.size() != 30 ||
                        r.calls != node->last.r.calls || node->stage !=
                        (event.stage == Stage::Unlocked ? Stage::Snapshot : Stage::Unlocked)) return false;
                }
            }
        }
        node->last = s;
        node->stage = event.stage;
    }
    for (const auto& n : nodes) if (n.stage != Stage::Released) return false;
    return Check(plan,trace) == Result::Consistent;
}

#ifdef INLINEEQ_APO_C2_PAIR_TRACE
// Set once by the controller outside any APO lifetime. The callback never
// reads this value. This interface is only linked into the host EXE.
extern GUID RunId;
using Scenario = bool (*)(void*);
bool Collect(Scenario scenario, void* context);
#endif
} // namespace InlineEqApo::PairTrace
