#pragma once

// Research only. No samples, paths, pointers or stream contents in the payload.
#include "LinearAudioFormat.h"
#include <atomic>

namespace InlineEqApo::C1
{
inline constexpr GUID ProviderId{0xf4c5c2a1,0xb6bb,0x4790,{0x88,0x6a,0x75,0x42,0x41,0xe4,0xe5,0x59}};
inline constexpr UCHAR EventVersion = 2;
enum class Stage : UINT32 { Created, Initialized, Locked, Unlocked, Released, Snapshot };
struct Record
{
    GUID instance, endpoint, mode; // null GUID = unavailable, not DEFAULT
    UINT64 calls, validFrames, silentFrames, signalBlocks; // signalBlocks only defined for float32
    UINT32 generation, initVersion, discoveryOnly, locked;
    UINT32 tag, channels, rate, containerBits, validBits, mask;
};
static_assert(sizeof(Record) == 120);
static_assert(std::atomic<UINT64>::is_always_lock_free);

class Observation final
{
public:
    Observation() noexcept;
    ~Observation();
    void Initialize(IPropertyStore* endpoint, UINT32 version, const GUID& mode, bool discovery) noexcept;
    void Lock(const LinearAudioFormat& format) noexcept;
    void Unlock() noexcept;
    void Called() noexcept { calls_.fetch_add(1, std::memory_order_relaxed); }
    void Completed(const APO_CONNECTION_PROPERTY& output) noexcept;
    static void Capture() noexcept;
private:
    void Emit(Stage stage) const noexcept;
    Observation* next_ = nullptr;
    Record state_{};
    std::atomic<UINT64> calls_{0}, valid_{0}, silent_{0}, signal_{0};
};
} // namespace InlineEqApo::C1
