// Instantiate the SDK PROPERTYKEY before audioenginebaseapo includes mmdeviceapi.
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include "C1Observation.h"
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
#include "C2PairTrace.h"
#endif
#include <evntprov.h>
#include <evntrace.h>
#include <propsys.h>
#include <cstring>

namespace InlineEqApo::C1
{
namespace
{
// Only lifecycle methods touch the list. Never register or unregister from
// DllMain. Capture requests skip a busy list rather than wait for a lifecycle
// change (including the final EventUnregister, which waits for callbacks).
SRWLOCK gate = SRWLOCK_INIT;
Observation* live = nullptr;
REGHANDLE provider = 0;
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
constexpr auto registeredProvider = PairTrace::Provider;
#else
constexpr auto registeredProvider = ProviderId;
#endif

void NTAPI Control(LPCGUID, ULONG code, UCHAR, ULONGLONG, ULONGLONG,
                   PEVENT_FILTER_DESCRIPTOR, PVOID)
{
    if (code == EVENT_CONTROL_CODE_CAPTURE_STATE) Observation::Capture();
}

} // namespace

GUID EndpointId(IPropertyStore* properties) noexcept
{
    GUID id{};
    if (!properties) return id;
    PROPVARIANT value{};
    if (properties->GetValue(PKEY_AudioEndpoint_GUID, &value) == S_OK)
    {
        if (value.vt == VT_LPWSTR && value.pwszVal && value.pwszVal[0] == L'{')
        {
            if (FAILED(CLSIDFromString(value.pwszVal, &id))) id = {};
        }
        else if (value.vt == VT_CLSID && value.puuid) id = *value.puuid;
    }
    PropVariantClear(&value);
    return id;
}

#ifdef INLINEEQ_APO_C2_JBL
void Observation::ChildIdentity(REFCLSID factory, REFCLSID metadata, HNSTIME latency) noexcept
{
    AcquireSRWLockExclusive(&gate);
    state_.childClass = factory;
    state_.childMetadata = metadata;
    state_.childLatency = latency;
    ReleaseSRWLockExclusive(&gate);
}
#endif

Record Observation::Sample() const noexcept
{
    Record data = state_;
    // Capture while locked samples independent monotone counters.
    // Unlock occurs after the engine has stopped processing and gives final totals.
#ifdef INLINEEQ_APO_C2_JBL
    data.childCalls = childCalls_.load(std::memory_order_relaxed);
    data.childFrames = childFrames_.load(std::memory_order_relaxed);
    data.childErrors = childErrors_.load(std::memory_order_relaxed);
#endif
    data.calls = calls_.load(std::memory_order_relaxed);
    data.validFrames = valid_.load(std::memory_order_relaxed);
    data.silentFrames = silent_.load(std::memory_order_relaxed);
    data.signalBlocks = signal_.load(std::memory_order_relaxed);
    return data;
}

void Observation::Emit(Stage stage, [[maybe_unused]] UINT32 capture) const noexcept
{
    if (!provider || !EventProviderEnabled(provider, 4, 1)) return;
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
    if (PairTrace::RunId == GUID{}) return;
    PairTrace::Wire data{};
    data.run = PairTrace::RunId;
    auto& s = data.sample;
    const auto before = clock_.Begin();
    s.r = Sample();
    s.pid = GetCurrentProcessId();
    s.plan = PairTrace::HostPlan;
    s.wrapper = wrapper_;
    s.capture = capture;
    s.maxFrames = maxFrames_;
    s.leftOnly = left_.load(std::memory_order_relaxed);
    s.rightOnly = right_.load(std::memory_order_relaxed);
    s.both = both_.load(std::memory_order_relaxed);
    // Zero is never a valid snapshot group. Preserve the event but reject
    // the whole interval if sampling overlapped an in-flight call.
    if (stage == Stage::Snapshot && !clock_.Stable(before)) s.capture = 0;
    constexpr auto version = PairTrace::Version;
#else
    const auto data = Sample();
    constexpr auto version = EventVersion;
#endif
    EVENT_DESCRIPTOR event{};
    event.Id = static_cast<USHORT>(1 + static_cast<UINT32>(stage));
    event.Level = 4;
    event.Version = version;
    event.Keyword = 1;
    EVENT_DATA_DESCRIPTOR payload{};
    EventDataDescCreate(&payload, &data, sizeof(data));
    EventWrite(provider, &event, 1, &payload);
}

#ifdef INLINEEQ_APO_C2_PAIR_TRACE
void Observation::HostRole(REFCLSID role) noexcept
{
    AcquireSRWLockExclusive(&gate);
    wrapper_ = role;
    ReleaseSRWLockExclusive(&gate);
}

void Observation::HostCapacity(UINT32 frames) noexcept
{
    AcquireSRWLockExclusive(&gate);
    maxFrames_ = frames;
    ReleaseSRWLockExclusive(&gate);
}

// Called by the host controller or sampler, never by APOProcess.
// A missing event cannot become a pass: the reader also checks membership.
bool Observation::CaptureGroup(UINT32 capture) noexcept
{
    if (!capture || !TryAcquireSRWLockShared(&gate)) return false;
    unsigned n = 0;
    for (auto* p = live; p; p = p->next_)
    {
        p->Emit(Stage::Snapshot, capture);
        ++n;
    }
    ReleaseSRWLockShared(&gate);
    return n == 3;
}
#endif

void Observation::Capture() noexcept
{
    if (!TryAcquireSRWLockShared(&gate)) return;
    for (auto* p = live; p; p = p->next_) p->Emit(Stage::Snapshot);
    ReleaseSRWLockShared(&gate);
}

Observation::Observation() noexcept
{
    CoCreateGuid(&state_.instance);
    AcquireSRWLockExclusive(&gate);
    if (!live && EventRegister(&registeredProvider, Control, nullptr, &provider) != ERROR_SUCCESS)
        provider = 0; // Observation failure must not change audio behavior.
    next_ = live;
    live = this;
    Emit(Stage::Created);
    ReleaseSRWLockExclusive(&gate);
}

Observation::~Observation()
{
    AcquireSRWLockExclusive(&gate);
    Emit(Stage::Released);
    auto** link = &live;
    while (*link && *link != this) link = &(*link)->next_;
    if (*link) *link = next_;
    if (!live && provider)
    {
        EventUnregister(provider);
        provider = 0;
    }
    ReleaseSRWLockExclusive(&gate);
}

void Observation::Initialize(IPropertyStore* endpoint, UINT32 version, const GUID& mode, bool discovery) noexcept
{
    const auto id = EndpointId(endpoint);
    AcquireSRWLockExclusive(&gate);
    state_.initVersion = version;
    state_.mode = mode;
    state_.discoveryOnly = discovery;
    state_.endpoint = id;
    Emit(Stage::Initialized);
    ReleaseSRWLockExclusive(&gate);
}

void Observation::Lock(const LinearAudioFormat& f) noexcept
{
    AcquireSRWLockExclusive(&gate);
    ++state_.generation;
    state_.locked = 1;
    state_.tag = f.tag;
    state_.channels = f.channels;
    state_.rate = f.rate;
    state_.containerBits = f.containerBits;
    state_.validBits = f.validBits;
    state_.mask = f.mask;
#ifdef INLINEEQ_APO_C2_JBL
    childCalls_.store(0, std::memory_order_relaxed);
    childFrames_.store(0, std::memory_order_relaxed);
    childErrors_.store(0, std::memory_order_relaxed);
#endif
    calls_.store(0, std::memory_order_relaxed);
    valid_.store(0, std::memory_order_relaxed);
    silent_.store(0, std::memory_order_relaxed);
    signal_.store(0, std::memory_order_relaxed);
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
    left_.store(0, std::memory_order_relaxed);
    right_.store(0, std::memory_order_relaxed);
    both_.store(0, std::memory_order_relaxed);
#endif
    Emit(Stage::Locked);
    ReleaseSRWLockExclusive(&gate);
}

// BUFFER_VALID can contain all zeros while Chrome is paused. Count a block
// once if any finite float32 sample exceeds -100 dBFS in absolute magnitude.
// Compare IEEE-754 magnitude bits (0.00001f = 0x3727c5ac) so even signaling
// NaNs are inert. No sample values leave the callback. Diagnostic build only.
void Observation::Completed(const APO_CONNECTION_PROPERTY& output) noexcept
{
    const auto frames = output.u32ValidFrameCount;
    if (output.u32BufferFlags == BUFFER_SILENT)
    {
        silent_.fetch_add(frames, std::memory_order_relaxed);
        return;
    }
    valid_.fetch_add(frames, std::memory_order_relaxed);
    if (state_.tag != WAVE_FORMAT_IEEE_FLOAT || state_.containerBits != 32) return;
    const auto* data = reinterpret_cast<const BYTE*>(output.pBuffer);
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
    if (state_.channels == 2)
    {
        const auto mask = PairEvidence::Activity(reinterpret_cast<const float*>(data), frames, BUFFER_VALID);
        if (mask == PairEvidence::Left) left_.fetch_add(1, std::memory_order_relaxed);
        if (mask == PairEvidence::Right) right_.fetch_add(1, std::memory_order_relaxed);
        if (mask == PairEvidence::Both) both_.fetch_add(1, std::memory_order_relaxed);
    }
#endif
    const auto count = size_t(frames) * state_.channels;
    for (size_t i = 0; i < count; ++i)
    {
        UINT32 bits;
        std::memcpy(&bits, data + i * sizeof(bits), sizeof(bits));
        const auto magnitude = bits & 0x7fffffffu;
        if (magnitude > 0x3727c5acu && magnitude < 0x7f800000u)
        {
            signal_.fetch_add(1, std::memory_order_relaxed);
            break;
        }
    }
}

void Observation::Unlock() noexcept
{
    AcquireSRWLockExclusive(&gate);
    state_.locked = 0;
    Emit(Stage::Unlocked);
    ReleaseSRWLockExclusive(&gate);
}
} // namespace InlineEqApo::C1
