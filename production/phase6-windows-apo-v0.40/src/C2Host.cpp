// Manual JBL host fixtures. No renderer. The v3 pair EXE has synthetic
// inputs unless the separate C2.6 trace option and live command are used.
#include "LinearAudioFormat.h"
#include "InlineEqApoIdentifiers.h"
#ifdef INLINEEQ_APO_C2_PAIR_HOST
#include "InlineEqNeutralApo.h"
#include "C2WmRoles.h"
#include <audioclient.h>
#else
#include "ChromeTap.h"
#endif
#include <propsys.h>
#ifdef INLINEEQ_APO_C2_JBL
#include <audioengineextensionapo.h>
#endif
#include <wrl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>

namespace
{
using namespace Microsoft::WRL;
using InlineEqApo::LinearAudioFormat;
using InlineEqApo::ParseLinearFormat;
constexpr wchar_t endpoint[] = L"{0.0.0.00000000}.{a241e400-aaa6-4120-8bb8-d67542198560}";
constexpr CLSID lfx{0xc9453e73,0x8c5c,0x4463,{0x99,0x84,0xaf,0x8b,0xab,0x2f,0x54,0x47}};
constexpr GUID defaultMode{0xc18e2f7e,0x933d,0x4965,{0xb7,0xd1,0x1e,0xef,0x22,0x8d,0x2a,0xf3}};
using Factory = HRESULT (WINAPI*)(REFCLSID, REFIID, void**);
// Independently measured from the direct WM control, not the injected instance.
constexpr CLSID lfxMetadata{0x62dc1a93,0xae24,0x464c,{0xa4,0x3e,0x45,0x2f,0x82,0x4c,0x42,0x50}};
using Inject = HRESULT (WINAPI*)(REFCLSID, REFCLSID, IAudioProcessingObject*, IAudioProcessingObject**);
#define CHECK(expr) do { const HRESULT code = (expr); if (code != S_OK) { \
    std::printf("C2_HOST_FAILED %s hr=0x%08lX\n", #expr, static_cast<unsigned long>(code)); return false; } } while (false)

// The C0 fixture intentionally lacks uncompressed-format support. This adapter
// is restricted to the exact float32 extensible mix checked by this host.
struct Media final : RuntimeClass<RuntimeClassFlags<ClassicCom>, IAudioMediaType>
{
    WAVEFORMATEXTENSIBLE wave{};
    HRESULT STDMETHODCALLTYPE IsCompressedFormat(BOOL* compressed) override
    { if (!compressed) return E_POINTER; *compressed = FALSE; return S_OK; }
    const WAVEFORMATEX* STDMETHODCALLTYPE GetAudioFormat() override { return &wave.Format; }
    HRESULT STDMETHODCALLTYPE GetUncompressedAudioFormat(UNCOMPRESSEDAUDIOFORMAT* out) override
    {
        if (!out) return E_POINTER;
        *out = {wave.SubFormat, 2, 4, 32, 44100.0f, wave.dwChannelMask};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE IsEqual(IAudioMediaType* other, DWORD* flags) override
    {
        if (!other || !flags) return E_POINTER;
        *flags = 0;
        LinearAudioFormat a{}, b{};
        if (!ParseLinearFormat(&wave.Format, a) || !ParseLinearFormat(other->GetAudioFormat(), b)) return S_FALSE;
        if (a.tag == b.tag) *flags |= AUDIOMEDIATYPE_EQUAL_FORMAT_TYPES;
        if (!(a == b)) return S_FALSE;
        *flags |= AUDIOMEDIATYPE_EQUAL_FORMAT_DATA | AUDIOMEDIATYPE_EQUAL_FORMAT_USER_DATA;
        return S_OK;
    }
};

#ifndef INLINEEQ_APO_C2_PAIR_HOST
// Instrument the exact WM RT dispatch in this process only. Neither QPC nor
// this forwarding object is part of the InlineEQ DLL or its native RT path.
struct MeasuredChild final : RuntimeClass<RuntimeClassFlags<ClassicCom>,
    IAudioProcessingObject, IAudioProcessingObjectConfiguration, IAudioProcessingObjectRT>
{
    ComPtr<IAudioProcessingObject> apo;
    ComPtr<IAudioProcessingObjectConfiguration> cfg;
    ComPtr<IAudioProcessingObjectRT> rt;
    unsigned calls = 0;
    UINT64 frames = 0;
    HRESULT STDMETHODCALLTYPE Initialize(UINT32 n, BYTE* bytes) override { return apo->Initialize(n, bytes); }
    HRESULT STDMETHODCALLTYPE Reset() override { return apo->Reset(); }
    HRESULT STDMETHODCALLTYPE GetRegistrationProperties(APO_REG_PROPERTIES** p) override
    { return apo->GetRegistrationProperties(p); }
    HRESULT STDMETHODCALLTYPE GetLatency(HNSTIME* time) override { return apo->GetLatency(time); }
    HRESULT STDMETHODCALLTYPE GetInputChannelCount(UINT32* n) override { return apo->GetInputChannelCount(n); }
    HRESULT STDMETHODCALLTYPE IsInputFormatSupported(IAudioMediaType* a, IAudioMediaType* b, IAudioMediaType** c) override
    { return apo->IsInputFormatSupported(a,b,c); }
    HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(IAudioMediaType* a, IAudioMediaType* b, IAudioMediaType** c) override
    { return apo->IsOutputFormatSupported(a,b,c); }
    HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 n, APO_CONNECTION_DESCRIPTOR** a,
        UINT32 m, APO_CONNECTION_DESCRIPTOR** b) override { return cfg->LockForProcess(n,a,m,b); }
    HRESULT STDMETHODCALLTYPE UnlockForProcess() override { return cfg->UnlockForProcess(); }
    UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 n) override { return rt->CalcInputFrames(n); }
    UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 n) override { return rt->CalcOutputFrames(n); }
    void STDMETHODCALLTYPE APOProcess(UINT32 n, APO_CONNECTION_PROPERTY** a,
        UINT32 m, APO_CONNECTION_PROPERTY** b) override
    {
        rt->APOProcess(n,a,m,b);
        ++calls;
        frames += (*b)->u32ValidFrameCount;
    }
};

#endif
constexpr UINT32 capacity = 441;
struct Path
{
    ComPtr<IAudioProcessingObject> apo;
    ComPtr<IAudioProcessingObjectConfiguration> cfg;
    ComPtr<IAudioProcessingObjectRT> rt;
    HNSTIME latency = -1;
    std::array<LONGLONG, 1024> ticks{};
    size_t measured = 0;
    void Report(const char* label)
    {
        if (!measured) return;
        LARGE_INTEGER freq{};
        QueryPerformanceFrequency(&freq);
        std::sort(ticks.begin(), ticks.begin() + measured);
        const auto us = [&](size_t i) { return 1e6 * ticks[i] / freq.QuadPart; };
        std::printf("%s 441_frame_calls=%zu host_us_p50=%.3f p99=%.3f max=%.3f\n", label, measured,
            us((measured-1)/2), us((measured*99-1)/100), us(measured-1));
    }
    bool locked = false;
    std::unique_ptr<float[]> samples = std::make_unique<float[]>(capacity * 2);
    ~Path() { if (locked) cfg->UnlockForProcess(); SecureZeroMemory(samples.get(), capacity * 2 * sizeof(float)); }
    template<typename Init>
    bool Start(Init init, IAudioMediaType* format)
    {
        CHECK(apo.As(&cfg));
        CHECK(apo.As(&rt));
        CHECK(apo->Initialize(sizeof(init), reinterpret_cast<BYTE*>(&init)));
        ComPtr<IAudioMediaType> supported;
        auto exact = [&] {
            LinearAudioFormat expected{}, actual{};
            return supported && ParseLinearFormat(format->GetAudioFormat(), expected) &&
                   ParseLinearFormat(supported->GetAudioFormat(), actual) && actual == expected;
        };
        CHECK(apo->IsInputFormatSupported(format, format, &supported));
        if (!exact()) return false;
        supported.Reset();
        CHECK(apo->IsOutputFormatSupported(format, format, &supported));
        if (!exact()) return false;
        APO_CONNECTION_DESCRIPTOR d{APO_CONNECTION_BUFFER_TYPE_ALLOCATED,
            reinterpret_cast<UINT_PTR>(samples.get()), capacity, format, APO_CONNECTION_DESCRIPTOR_SIGNATURE};
        auto o = d;
        auto* a = &d;
        auto* b = &o;
        CHECK(cfg->LockForProcess(1, &a, 1, &b));
        locked = true;
        CHECK(apo->GetLatency(&latency));
        std::printf("locked child/path reported_latency_100ns=%lld\n", latency);
        return latency >= 0;
    }
    bool Stop()
    {
        locked = false;
        CHECK(cfg->UnlockForProcess());
        return true;
    }
    bool Process(UINT32 frames, APO_BUFFER_FLAGS& flags)
    {
        APO_CONNECTION_PROPERTY input{reinterpret_cast<UINT_PTR>(samples.get()),frames,flags,APO_CONNECTION_PROPERTY_SIGNATURE};
        APO_CONNECTION_PROPERTY output{input.pBuffer,0,BUFFER_INVALID,APO_CONNECTION_PROPERTY_SIGNATURE};
        auto* pi = &input;
        auto* po = &output;
        LARGE_INTEGER begin{}, end{};
        QueryPerformanceCounter(&begin);
        rt->APOProcess(1,&pi,1,&po);
        QueryPerformanceCounter(&end);
        if (frames == capacity && measured < ticks.size()) ticks[measured++] = end.QuadPart - begin.QuadPart;
        flags = output.u32BufferFlags;
        return po == &output && output.u32Signature == APO_CONNECTION_PROPERTY_SIGNATURE &&
               output.pBuffer == reinterpret_cast<UINT_PTR>(samples.get()) &&
               output.u32ValidFrameCount == frames && (flags == BUFFER_SILENT || flags == BUFFER_VALID);
    }
};

#ifndef INLINEEQ_APO_C2_PAIR_HOST
struct Comparison
{
    ComPtr<MeasuredChild> child = Make<MeasuredChild>();
    Path control, wrapped;
    unsigned calls = 0, signal = 0, inputSignal = 0, changed = 0;
    UINT64 frames = 0;
    bool Block(const void* data, UINT32 count, bool silent)
    {
        if (!count || count > capacity || (!data && !silent)) return false;
        const size_t bytes = size_t(count) * 2 * sizeof(float);
        if (silent) std::memset(control.samples.get(), 0, bytes);
        else std::memcpy(control.samples.get(), data, bytes);
        std::memcpy(wrapped.samples.get(), control.samples.get(), bytes);
        APO_BUFFER_FLAGS a = silent ? BUFFER_SILENT : BUFFER_VALID, b = a;
        if (!silent && std::any_of(control.samples.get(), control.samples.get() + count * 2,
            [](float x) { return std::isfinite(x) && std::abs(x) > 0.00001f; })) ++inputSignal;
        // Alternate ordering so neither path systematically runs first.
        if (calls & 1u)
        {
            if (!wrapped.Process(count,b) || !control.Process(count,a)) return false;
        }
        else if (!control.Process(count,a) || !wrapped.Process(count,b)) return false;
        ++calls;
        frames += count;
        if (a != b) return false;
#ifndef INLINEEQ_APO_C2_JBL
        if (child->calls != calls || child->frames != frames) return false;
#endif
        if ((a == BUFFER_SILENT) != silent || (!silent && std::memcmp(data, control.samples.get(), bytes))) ++changed;
        if (a == BUFFER_VALID)
        {
            if (std::memcmp(control.samples.get(), wrapped.samples.get(), bytes)) return false;
            bool active = false;
            for (UINT32 i = 0; i < count * 2; ++i)
            {
                if (!std::isfinite(wrapped.samples[i])) return false;
                if (std::abs(wrapped.samples[i]) > 0.00001f) active = true;
            }
            if (active) ++signal;
        }
        return true;
    }
};

bool Packets(IAudioCaptureClient* capture, Comparison& test)
{
    const auto deadline = GetTickCount64() + 4500;
    constexpr UINT32 goal = 2 * 44100;
    unsigned packets = 0, gaps = 0;
    while (GetTickCount64() < deadline && test.frames < goal)
    {
        UINT32 pending = 0;
        CHECK(capture->GetNextPacketSize(&pending));
        if (!pending) { Sleep(2); continue; }
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        CHECK(capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr));
        const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
        if (packets && (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)) ++gaps;
        ++packets;
        bool ok = frames && frames <= 44100 && (silent || data);
        for (UINT32 pos = 0; ok && pos < frames && test.frames < goal; )
        {
            const UINT32 n = std::min({capacity, frames - pos, goal - static_cast<UINT32>(test.frames)});
            ok = test.Block(silent ? nullptr : data + pos * 2 * sizeof(float), n, silent);
            pos += n;
        }
        CHECK(capture->ReleaseBuffer(frames));
        if (!ok) { std::printf("HOST_COMPARE_FAILED packet=%u\n", packets); return false; }
    }
    std::printf("CHROME packets=%u midstream_gaps=%u\n", packets, gaps);
    return !gaps && test.frames == goal && test.inputSignal && test.signal;
}

bool Chrome(IMMDevice* device, const WAVEFORMATEX* mix, DWORD pid, Comparison& test)
{
    InlineEqApo::Diagnostic::ChromeTap tap;
    if (!tap.CheckChrome(pid) || !tap.OnlySession(device)) return false;
    CHECK(tap.Open(mix));
    CHECK(tap.Start());
    const bool match = Packets(tap.capture.Get(), test);
    const auto stop = tap.Stop();
    tap.Close();
    CHECK(stop);
    return tap.OnlySession(device) && match;
}

#endif

bool Describe(const char* label, IAudioProcessingObject* apo, REFCLSID expected)
{
    APO_REG_PROPERTIES* props = nullptr;
    const auto hr = apo->GetRegistrationProperties(&props);
    wchar_t text[40]{};
    if (hr == S_OK && props) StringFromGUID2(props->clsid, text, ARRAYSIZE(text));
    std::printf("%s registration=0x%08lX reported_clsid=%ls flags=%u\n", label,
        static_cast<unsigned long>(hr), text, props ? unsigned(props->Flags) : 0u);
    const bool matches = hr == S_OK && props && props->clsid == expected;
    CoTaskMemFree(props);
    return matches;
}

#ifdef INLINEEQ_APO_C2_JBL
// The host supplies no optional engine services, in particular no logging.
struct HostServices final : RuntimeClass<RuntimeClassFlags<ClassicCom>, IServiceProvider>
{
    HRESULT STDMETHODCALLTYPE QueryService(REFGUID service, REFIID, void** out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        wchar_t text[40]{};
        StringFromGUID2(service, text, ARRAYSIZE(text));
        std::printf("HOST_REQUEST service=%ls\n",text);
        return E_NOINTERFACE;
    }
};

// A minimal one-device test collection, not the real driver topology.
struct EndpointCollection final : RuntimeClass<RuntimeClassFlags<ClassicCom>, IMMDeviceCollection>
{
    ComPtr<IMMDevice> device;
    HRESULT STDMETHODCALLTYPE GetCount(UINT* count) override
    { if (!count) return E_POINTER; *count = 1; return S_OK; }
    HRESULT STDMETHODCALLTYPE Item(UINT index, IMMDevice** out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        return index == 0 ? device.CopyTo(out) : E_INVALIDARG;
    }
};

bool CompareLists(IAudioSystemEffects3* directFx, IAudioSystemEffects3* wrappedFx, HANDLE change)
{
    for (HANDLE event : {HANDLE{}, change})
    {
        GUID *a = nullptr, *b = nullptr;
        UINT n = 0, m = 0;
        const HRESULT direct = directFx->GetEffectsList(&a, &n, event);
        const HRESULT wrapped = wrappedFx->GetEffectsList(&b, &m, event);
        std::printf("EFFECTS event=%u direct=0x%08lX wrapped=0x%08lX counts=%u/%u\n",
            unsigned(event != nullptr), static_cast<unsigned long>(direct), static_cast<unsigned long>(wrapped), n, m);
        const bool same = direct == S_OK && wrapped == S_OK && n == m &&
            (n ? (a && b && !std::memcmp(a,b,n*sizeof(GUID))) : (!a && !b));
        CoTaskMemFree(a);
        CoTaskMemFree(b);
        if (!same) return false;
        AUDIO_SYSTEMEFFECT *x = nullptr, *y = nullptr;
        n = m = 0;
        const auto dx = directFx->GetControllableSystemEffectsList(&x, &n, event);
        const auto wy = wrappedFx->GetControllableSystemEffectsList(&y, &m, event);
        std::printf("CONTROLLABLE event=%u direct=0x%08lX wrapped=0x%08lX counts=%u/%u\n",
            unsigned(event != nullptr), static_cast<unsigned long>(dx), static_cast<unsigned long>(wy), n, m);
        bool equal = dx == S_OK && wy == S_OK && n == m && (n ? (x && y) : (!x && !y));
        for (UINT i = 0; equal && i < n; ++i)
            equal = x[i].id == y[i].id && x[i].canSetState == y[i].canSetState && x[i].state == y[i].state;
        CoTaskMemFree(x);
        CoTaskMemFree(y);
        if (!equal) return false;
    }
    return true;
}

#ifdef INLINEEQ_APO_C2_PAIR_HOST
namespace Roles = InlineEqApo::WmPair;
} // namespace
#include "C2PairFactory.h"
#include "C2PairHost.h"
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
#include "C2PairRun.h"
#endif
namespace
{
enum class Capture { None, Synchronous, Asynchronous };
bool Test(Factory getFactory, [[maybe_unused]] Capture trace, [[maybe_unused]] DWORD livePid)
#else
bool Test(Factory getFactory, Factory native, DWORD pid)
#endif
#else
bool Test(Factory getFactory, Inject inject, DWORD pid)
#endif
{
    ComPtr<IMMDeviceEnumerator> devices;
    CHECK(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&devices)));
    ComPtr<IMMDevice> device;
    CHECK(devices->GetDevice(endpoint, &device));
    DWORD state = 0;
    CHECK(device->GetState(&state));
    if (state != DEVICE_STATE_ACTIVE) return false;
    ComPtr<IAudioClient> query;
    CHECK(device->Activate(__uuidof(IAudioClient), CLSCTX_INPROC_SERVER, nullptr,
                           reinterpret_cast<void**>(query.GetAddressOf())));
    WAVEFORMATEX* raw = nullptr;
    CHECK(query->GetMixFormat(&raw));
    std::unique_ptr<WAVEFORMATEX, decltype(&CoTaskMemFree)> mix(raw, CoTaskMemFree);
    LinearAudioFormat f{};
    if (!ParseLinearFormat(raw,f) || raw->wFormatTag != WAVE_FORMAT_EXTENSIBLE ||
        raw->cbSize != sizeof(WAVEFORMATEXTENSIBLE)-sizeof(WAVEFORMATEX) ||
        f.tag != WAVE_FORMAT_IEEE_FLOAT || f.containerBits != 32 || f.channels != 2 || f.mask != 3 ||
        f.rate != 44100) { std::puts("Unexpected JBL format"); return false; }
    auto format = Make<Media>();
    if (!format) return false;
    std::memcpy(&format->wave, raw, sizeof(format->wave));
    ComPtr<IPropertyStore> properties;
    CHECK(device->OpenPropertyStore(STGM_READ, &properties));
#ifndef INLINEEQ_APO_C2_PAIR_HOST
    ComPtr<IPropertyStore> effects;
    CHECK(PSCreateMemoryPropertyStore(IID_PPV_ARGS(&effects)));
#endif
#ifdef INLINEEQ_APO_C2_JBL
    APOInitSystemEffects3 init{};
    auto services = Make<HostServices>();
    auto collection = Make<EndpointCollection>();
    if (!collection || !services) return false;
    collection->device = device;
    init.pDeviceCollection = collection.Get();
    init.pServiceProvider = services.Get();
    std::puts("JBL v3 host; read-only endpoint, synthetic device collection and services");
#else
    APOInitSystemEffects2 init{};
    init.pAPOSystemEffectsProperties = effects.Get();
    std::puts("JBL v2 host; read-only endpoint, private in-memory FX store");
#endif
    init.APOInit = {sizeof(init), lfx};
    init.AudioProcessingMode = defaultMode;
    init.pAPOEndpointProperties = properties.Get();
#ifdef INLINEEQ_APO_C2_PAIR_HOST
    query.Reset();
    if (!CheckPair(getFactory, init, format.Get())) return false;
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
    Inputs input{getFactory,init,format.Get(),trace == Capture::Asynchronous};
    if (trace != Capture::None) return InlineEqApo::PairTrace::Collect(RunWindows,&input);
    if (livePid) return LivePair(input,device.Get(),livePid);
#endif
    return true;
#else
#ifndef INLINEEQ_APO_C2_JBL
    // Independent identity control only; never initialize or process the post-mix class.
    constexpr CLSID gfx{0x13ab3ebd,0x137e,0x4903,{0x9d,0x89,0x60,0xbe,0x82,0x77,0xfd,0x17}};
    ComPtr<IClassFactory> check;
    ComPtr<IAudioProcessingObject> post;
    CHECK(getFactory(gfx, IID_PPV_ARGS(&check)));
    CHECK(check->CreateInstance(nullptr, IID_PPV_ARGS(&post)));
    constexpr CLSID gfxMetadata{0x637c490d,0xeee3,0x4c0a,{0x97,0x3f,0x37,0x19,0x58,0x80,0x2d,0xa2}};
    ComPtr<IAudioProcessingObject> rejected;
    if (!Describe("GFX_IDENTITY_ONLY", post.Get(), gfxMetadata) ||
        inject(lfx,lfxMetadata,post.Get(),&rejected) != APOERR_INVALID_APO_CLSID || rejected) return false;
#endif
    ComPtr<IClassFactory> factory;
    CHECK(getFactory(lfx, IID_PPV_ARGS(&factory)));
#ifdef INLINEEQ_APO_C2_JBL
    std::unique_ptr<void, decltype(&CloseHandle)> change(CreateEventW(nullptr, FALSE, FALSE, nullptr), CloseHandle);
    if (!change) return false;
#endif
    Comparison test;
    if (!test.child) return false;
    CHECK(factory->CreateInstance(nullptr, IID_PPV_ARGS(&test.control.apo)));
#ifdef INLINEEQ_APO_C2_JBL
    if (!Describe("direct", test.control.apo.Get(), lfxMetadata) || !test.control.Start(init, format.Get())) return false;
    CHECK(CLSIDFromString(INLINEEQ_APO_NEUTRAL_CLSID_STRING, &init.APOInit.clsid));
    ComPtr<IClassFactory> wrapper;
    CHECK(native(init.APOInit.clsid, IID_PPV_ARGS(&wrapper)));
    CHECK(wrapper->CreateInstance(nullptr, IID_PPV_ARGS(&test.wrapped.apo)));
    auto invalid = init;
    invalid.pAPOEndpointProperties = effects.Get(); // memory store with no endpoint GUID
    if (test.wrapped.apo->Initialize(sizeof(invalid), reinterpret_cast<BYTE*>(&invalid)) != E_INVALIDARG)
        return false;
    invalid = init;
    invalid.pServiceProvider = nullptr;
    if (test.wrapped.apo->Initialize(sizeof(invalid), reinterpret_cast<BYTE*>(&invalid)) != E_INVALIDARG)
        return false;
    invalid = init;
    invalid.pDeviceCollection = nullptr;
    if (test.wrapped.apo->Initialize(sizeof(invalid), reinterpret_cast<BYTE*>(&invalid)) != E_INVALIDARG)
        return false;
    APOInitSystemEffects2 old{};
    old.APOInit = {sizeof(old), init.APOInit.clsid};
    old.pAPOEndpointProperties = properties.Get();
    if (test.wrapped.apo->Initialize(sizeof(old), reinterpret_cast<BYTE*>(&old)) != E_INVALIDARG)
        return false;
    std::puts("JBL_REJECTS_MISSING_CONTEXT_AND_V2_DEVICE=PASS");
#else
    CHECK(factory->CreateInstance(nullptr, IID_PPV_ARGS(&test.child->apo)));
    if (test.control.apo.Get() == test.child->apo.Get()) return false;
    CHECK(test.child->apo.As(&test.child->rt));
    CHECK(test.child->apo.As(&test.child->cfg));
    std::puts("CONTROL=direct WM LFX");
    if (!Describe("control_before", test.control.apo.Get(), lfxMetadata) ||
        !test.control.Start(init, format.Get()) ||
        !Describe("control_after", test.control.apo.Get(), lfxMetadata) ||
        !Describe("child_before", test.child->apo.Get(), lfxMetadata)) return false;
    std::puts("TEST=InlineEQ wrapping independent WM LFX");
    CHECK(inject(lfx, lfxMetadata, test.child.Get(), &test.wrapped.apo));
    CHECK(CLSIDFromString(INLINEEQ_APO_NEUTRAL_CLSID_STRING, &init.APOInit.clsid));
#endif
    if (!test.wrapped.Start(init, format.Get()) || test.wrapped.latency != test.control.latency) return false;
#ifdef INLINEEQ_APO_C2_JBL
    // Discovery is a separate, never-locked instance in the native graph.
    ComPtr<IAudioProcessingObject> directDiscovery, wrappedDiscovery;
    CHECK(factory->CreateInstance(nullptr, IID_PPV_ARGS(&directDiscovery)));
    CHECK(wrapper->CreateInstance(nullptr, IID_PPV_ARGS(&wrappedDiscovery)));
    auto discovery = init;
    discovery.InitializeForDiscoveryOnly = TRUE;
    CHECK(wrappedDiscovery->Initialize(sizeof(discovery), reinterpret_cast<BYTE*>(&discovery)));
    if (discovery.APOInit.clsid != init.APOInit.clsid || discovery.pServiceProvider != services.Get()) return false;
    ComPtr<IAudioProcessingObjectConfiguration> discoveryConfig;
    CHECK(wrappedDiscovery.As(&discoveryConfig));
    APO_CONNECTION_DESCRIPTOR input{APO_CONNECTION_BUFFER_TYPE_ALLOCATED, 0, capacity,
                                    format.Get(), APO_CONNECTION_DESCRIPTOR_SIGNATURE};
    auto output = input;
    auto* pi = &input;
    auto* po = &output;
    if (SUCCEEDED(discoveryConfig->LockForProcess(1,&pi,1,&po))) return false;
    discovery.APOInit.clsid = lfx;
    CHECK(directDiscovery->Initialize(sizeof(discovery), reinterpret_cast<BYTE*>(&discovery)));
    ComPtr<IAudioSystemEffects3> directFx, wrappedFx;
    CHECK(directDiscovery.As(&directFx));
    CHECK(wrappedDiscovery.As(&wrappedFx));
    if (!CompareLists(directFx.Get(), wrappedFx.Get(), change.get())) return false;
    Sleep(1300);
#endif
    query.Reset();
    if (pid)
    {
        if (!Chrome(device.Get(), raw, pid, test)) return false;
        test.control.Report("DIRECT");
        test.wrapped.Report("WRAPPED");
    }
    else
    {
        alignas(16) float tone[capacity*2]{};
        for (UINT32 n = 0; n < capacity * 2; ++n) tone[n] = (int(n % 29) - 14) * 0.01f;
        for (UINT32 count : {64u, 128u, 256u, capacity})
            if (!test.Block(tone, count, false) || !test.Block(nullptr, count, true)) return false;
    }
#ifdef INLINEEQ_APO_C2_JBL
    std::printf("FACTORY_COMPARE calls=%u frames=%llu signal=%u; verify WM calls separately via ETW\n",
                test.calls, test.frames, test.signal);
    Sleep(1300);
#else
    std::printf("HOST_COMPARE calls=%u wm_child_calls=%u frames=%llu wm_child_frames=%llu "
                "input_signal=%u output_signal=%u direct_changed_blocks=%u\n",
        test.calls, test.child->calls, test.frames, test.child->frames, test.inputSignal, test.signal, test.changed);
#endif
    return test.signal && test.wrapped.Stop() && test.control.Stop();
#endif
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
#ifdef INLINEEQ_APO_C2_PAIR_HOST
    if (argc == 2 && !wcscmp(argv[1], L"--self-test")) return PairSelfTest() ? 0 : 1;
    if (argc == 2 && !wcscmp(argv[1], L"--factory-test"))
    {
        if (FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) return 1;
        const bool ok = FactoryContract() && OrdinaryControl();
        CoUninitialize();
        std::puts(ok ? "PAIR_FACTORY_ISOLATION=PASS" : "PAIR_FACTORY_ISOLATION=FAIL");
        return ok ? 0 : 1;
    }
    Capture trace = Capture::None;
    DWORD livePid = 0;
#ifdef INLINEEQ_APO_C2_PAIR_TRACE
    if (argc == 2 && !wcscmp(argv[1], L"--check-trace")) trace = Capture::Synchronous;
    if (argc == 2 && !wcscmp(argv[1], L"--check-async")) trace = Capture::Asynchronous;
    if (argc == 3 && !wcscmp(argv[1], L"--chrome-pair"))
    {
        if (!*argv[2] || wcsspn(argv[2], L"0123456789") != wcslen(argv[2])) return 2;
        const auto value = wcstoull(argv[2], nullptr, 10);
        if (!value || value > MAXDWORD) return 2;
        livePid = static_cast<DWORD>(value);
    }
#endif
    if (trace == Capture::None && !livePid && (argc != 2 || wcscmp(argv[1], L"--check-pair"))) return 2;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::puts(livePid ? "WM v3 host: Chrome input only; NATIVE_GRAPH=NOT_TESTED" :
                        "WM v3 pair: synthetic host only; NATIVE_GRAPH=NOT_TESTED");
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    const auto wm = LoadLibraryExW(L"WMALFXGFXDSP.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto factory = wm ? reinterpret_cast<Factory>(GetProcAddress(wm,"DllGetClassObject")) : nullptr;
    const bool match = factory && PairSelfTest() && Test(factory,trace,livePid);
    const bool released = InlineEqApo::DllCanUnloadNow() == S_OK;
    CoUninitialize();
    std::puts(match && released ? "C2_WM_PAIR_HOST=PASS" : "C2_WM_PAIR_HOST=FAIL");
    return match && released ? 0 : 1;
#else
    DWORD pid = 0;
    if (argc == 3 && !wcscmp(argv[1], L"--chrome"))
    {
        if (!*argv[2] || wcsspn(argv[2], L"0123456789") != wcslen(argv[2])) return 2;
        const auto value = wcstoull(argv[2], nullptr, 10);
        if (!value || value > MAXDWORD) return 2;
        pid = static_cast<DWORD>(value);
    }
    else if (argc != 2 || wcscmp(argv[1], L"--check")) return 2;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::puts("C2 host only; NATIVE_GRAPH=NOT_TESTED");
    wchar_t exe[32768]{};
    const auto len = GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    if (!len || len >= ARRAYSIZE(exe) || FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    const auto sibling = std::filesystem::path(exe).parent_path() / L"InlineEqApoV040.dll";
    const auto dll = LoadLibraryExW(sibling.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto wm = LoadLibraryExW(L"WMALFXGFXDSP.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto factory = wm ? reinterpret_cast<Factory>(GetProcAddress(wm,"DllGetClassObject")) : nullptr;
#ifdef INLINEEQ_APO_C2_JBL
    const auto create = dll ? reinterpret_cast<Factory>(GetProcAddress(dll,"DllGetClassObject")) : nullptr;
#else
    const auto create = dll ? reinterpret_cast<Inject>(GetProcAddress(dll,"C2CreateWithIdentityPair")) : nullptr;
#endif
    const auto unload = dll ? reinterpret_cast<HRESULT (WINAPI*)()>(GetProcAddress(dll,"DllCanUnloadNow")) : nullptr;
    const bool pass = factory && create && unload && Test(factory,create,pid) && unload() == S_OK;
    CoUninitialize();
    // Keep both modules resident until this short-lived process exits.
    std::puts(pass ? "C2_HOST=PASS" : "C2_HOST=FAIL");
    return pass ? 0 : 1;
#endif
}
