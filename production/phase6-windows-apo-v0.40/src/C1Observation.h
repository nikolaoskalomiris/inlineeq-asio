#pragma once

// Research only. No samples, paths, pointers or stream contents in the payload.
#include "LinearAudioFormat.h"
#include <atomic>
#if defined(INLINEEQ_APO_C2_PAIR_TRACE) && !defined(INLINEEQ_APO_C2_PAIR_HOST)
#error Pair observations must not enter the DLL
#endif
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
#include "C2Snapshot.h"
#endif

namespace InlineEqApo::C1
{
inline constexpr GUID ProviderId{0xf4c5c2a1,0xb6bb,0x4790,{0x88,0x6a,0x75,0x42,0x41,0xe4,0xe5,0x59}};
#ifdef INLINEEQ_APO_C2_JBL
inline constexpr UCHAR EventVersion = 3;
GUID EndpointId(IPropertyStore* properties) noexcept;
#else
inline constexpr UCHAR EventVersion = 2;
#endif
enum class Stage : UINT32 { Created, Initialized, Locked, Unlocked, Released, Snapshot };
struct Record
{
    GUID instance, endpoint, mode; // null GUID = unavailable, not DEFAULT
    UINT64 calls, validFrames, silentFrames, signalBlocks; // signalBlocks only defined for float32
    UINT32 generation, initVersion, discoveryOnly, locked;
    UINT32 tag, channels, rate, containerBits, validBits, mask;
#ifdef INLINEEQ_APO_C2_JBL
    GUID childClass, childMetadata;
    INT64 childLatency;
    UINT64 childCalls, childFrames, childErrors;
#endif
};
#ifdef INLINEEQ_APO_C2_JBL
static_assert(sizeof(Record) == 184);
#else
static_assert(sizeof(Record) == 120);
#endif
static_assert(std::atomic<UINT64>::is_always_lock_free);

class Observation final
{
public:
    Observation() noexcept;
    ~Observation();
    void Initialize(IPropertyStore* endpoint, UINT32 version, const GUID& mode, bool discovery) noexcept;
#ifdef INLINEEQ_APO_C2_JBL
    void ChildIdentity(REFCLSID factory, REFCLSID metadata, HNSTIME latency) noexcept;
    void ChildCalled() noexcept { childCalls_.fetch_add(1, std::memory_order_relaxed); }
    void ChildFrames(UINT32 n) noexcept { childFrames_.fetch_add(n, std::memory_order_relaxed); }
    void ChildError() noexcept { childErrors_.fetch_add(1, std::memory_order_relaxed); }
#endif
    void Lock(const LinearAudioFormat& format) noexcept;
    void Unlock() noexcept;
    void Called() noexcept { calls_.fetch_add(1, std::memory_order_relaxed); }
    void Completed(const APO_CONNECTION_PROPERTY& output) noexcept;
    static void Capture() noexcept;
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
    void HostRole(REFCLSID role) noexcept;
    void HostCapacity(UINT32 frames) noexcept;
    static bool CaptureGroup(UINT32 capture) noexcept;
    PairTrace::SnapshotClock::Processing Processing() noexcept
    {
        return PairTrace::SnapshotClock::Processing(clock_);
    }
#endif
#ifdef INLINEEQ_APO_C2_PAIR_HOST
    // Only the synchronous test host may sample its own quiescent instances.
    Record HostRecord() const noexcept { return Sample(); }
#endif
private:
    Record Sample() const noexcept;
    void Emit(Stage stage, UINT32 capture = 0) const noexcept;
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
    PairTrace::SnapshotClock clock_;
    GUID wrapper_{};
    UINT32 maxFrames_ = 0;
    std::atomic<UINT64> left_{0}, right_{0}, both_{0};
#endif
    Observation* next_ = nullptr;
    Record state_{};
#ifdef INLINEEQ_APO_C2_JBL
    std::atomic<UINT64> childCalls_{0}, childFrames_{0}, childErrors_{0};
#endif
    std::atomic<UINT64> calls_{0}, valid_{0}, silent_{0}, signal_{0};
};
} // namespace InlineEqApo::C1
