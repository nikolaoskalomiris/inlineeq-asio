// Offline only. Exercise the exported factory with synthetic SDK connection structures.
#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace
{
#define REQUIRE(expr) do { if (!(expr)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); return false; } } while (false)

// The SDK media-type implementation pulls in ATL. Use an owned descriptor fixture
// instead, including malformed headers that real factories might normalize away.
class TestMedia final : public IAudioMediaType
{
public:
    WAVEFORMATEXTENSIBLE wave{};
    BOOL compressed = FALSE;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override
    {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != __uuidof(IUnknown) && iid != __uuidof(IAudioMediaType)) return E_NOINTERFACE;
        *result = static_cast<IAudioMediaType*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const auto count = --refs_;
        if (!count) delete this;
        return count;
    }
    HRESULT STDMETHODCALLTYPE IsCompressedFormat(BOOL* result) override
    {
        if (!result) return E_POINTER;
        *result = compressed;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE IsEqual(IAudioMediaType*, DWORD*) override { return E_NOTIMPL; }
    const WAVEFORMATEX* STDMETHODCALLTYPE GetAudioFormat() override { return &wave.Format; }
    HRESULT STDMETHODCALLTYPE GetUncompressedAudioFormat(UNCOMPRESSEDAUDIOFORMAT*) override
    { return E_NOTIMPL; }
private:
    ULONG refs_ = 1;
};

struct Encoding { WORD tag, containerBits, validBits; };
constexpr Encoding f32{WAVE_FORMAT_IEEE_FLOAT, 32, 32};

ComPtr<TestMedia> Media(Encoding encoding, DWORD rate, WORD channels,
                            DWORD mask, bool legacy = false)
{
    WAVEFORMATEXTENSIBLE x{};
    auto& w = x.Format;
    w.wFormatTag = legacy ? encoding.tag : WAVE_FORMAT_EXTENSIBLE;
    w.nChannels = channels;
    w.nSamplesPerSec = rate;
    w.wBitsPerSample = encoding.containerBits;
    w.nBlockAlign = static_cast<WORD>(channels * (w.wBitsPerSample / 8));
    w.nAvgBytesPerSec = rate * w.nBlockAlign;
    w.cbSize = legacy ? 0 : sizeof(x) - sizeof(w);
    x.Samples.wValidBitsPerSample = encoding.validBits;
    x.dwChannelMask = mask;
    x.SubFormat = {encoding.tag, 0, 0x10, {0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
    ComPtr<TestMedia> type;
    type.Attach(new TestMedia());
    type->wave = x;
    return type;
}

APO_CONNECTION_DESCRIPTOR Descriptor(IAudioMediaType* type, UINT32 maxFrames)
{
    return {APO_CONNECTION_BUFFER_TYPE_ALLOCATED, 0, maxFrames, type,
            APO_CONNECTION_DESCRIPTOR_SIGNATURE};
}

struct Fixture
{
    ComPtr<IAudioProcessingObject> apo;
    ComPtr<IAudioProcessingObjectRT> rt;
    ComPtr<IAudioProcessingObjectConfiguration> config;

    bool Run(IAudioMediaType* type, UINT32 stride, UINT32 capacity) const
    {
        REQUIRE(type);
        ComPtr<IAudioMediaType> supported;
        REQUIRE(apo->IsInputFormatSupported(nullptr, type, &supported) == S_OK);
        REQUIRE(supported.Get() == type);
        REQUIRE(apo->IsOutputFormatSupported(type, type, nullptr) == S_OK);
        auto in = Descriptor(type, capacity), out = Descriptor(type, capacity);
        auto* pi = &in;
        auto* po = &out;
        REQUIRE(config->LockForProcess(1, &pi, 1, &po) == S_OK);
        REQUIRE(config->LockForProcess(1, &pi, 1, &po) == APOERR_APO_LOCKED);
        UINT32 channels = 0;
        REQUIRE(apo->GetInputChannelCount(&channels) == S_OK);
        REQUIRE(channels == type->GetAudioFormat()->nChannels);
        REQUIRE(apo->Reset() == S_OK);

        // Deliberately include arbitrary bit patterns (padding bits, NaNs, signed zero).
        const size_t bytes = size_t(stride) * capacity;
        std::vector<BYTE> source(bytes + 16);
        for (size_t i = 0; i < bytes; ++i) source[i] = static_cast<BYTE>(i * 197 + i / 7);
        const BYTE edge[] = {0,0,0,0x80, 1,0,0xc0,0x7f, 0xff,0xff,0xff,0xff, 1,0,0,0};
        std::memcpy(source.data(), edge, (std::min)(bytes, sizeof(edge)));
        const auto original = source;
        std::vector<BYTE> dest(source.size(), 0xcd);
        APO_CONNECTION_PROPERTY input{reinterpret_cast<UINT_PTR>(source.data()), 0,
            BUFFER_VALID, APO_CONNECTION_PROPERTY_SIGNATURE};
        APO_CONNECTION_PROPERTY output{reinterpret_cast<UINT_PTR>(dest.data()), 0,
            BUFFER_INVALID, APO_CONNECTION_PROPERTY_SIGNATURE};
        auto* src = &input;
        auto* dst = &output;
        const auto target = output.pBuffer;
        for (const UINT32 frames : {0u, 1u, 63u, 64u, 128u, capacity})
        {
            input.u32ValidFrameCount = frames;
            output.pBuffer = target;
            output.u32BufferFlags = BUFFER_INVALID;
            output.u32ValidFrameCount = 0;
            std::fill(dest.begin(), dest.end(), BYTE{0xcd});
            rt->APOProcess(1, &src, 1, &dst);
            REQUIRE(output.u32BufferFlags == BUFFER_VALID && output.u32ValidFrameCount == frames);
            REQUIRE(output.pBuffer == target && dst == &output);
            const size_t valid = size_t(frames) * stride;
            REQUIRE(std::memcmp(dest.data(), original.data(), valid) == 0);
            REQUIRE(std::all_of(dest.begin() + valid, dest.end(), [](BYTE b) { return b == 0xcd; }));

            output.pBuffer = input.pBuffer;
            output.u32BufferFlags = BUFFER_INVALID;
            output.u32ValidFrameCount = 0;
            rt->APOProcess(1, &src, 1, &dst);
            REQUIRE(output.u32BufferFlags == BUFFER_VALID && output.u32ValidFrameCount == frames);
            REQUIRE(source == original);
        }
        rt->APOProcess(1, &src, 1, &src);
        REQUIRE(input.u32ValidFrameCount == capacity && input.u32BufferFlags == BUFFER_VALID);
        output.pBuffer = target;
        input.u32BufferFlags = BUFFER_SILENT;
        std::fill(dest.begin(), dest.end(), BYTE{0xcd});
        rt->APOProcess(1, &src, 1, &dst);
        REQUIRE(output.u32BufferFlags == BUFFER_SILENT && output.u32ValidFrameCount == capacity);
        REQUIRE(std::all_of(dest.begin(), dest.end(), [](BYTE b) { return b == 0xcd; }));
        // Logical silence has no readable sample requirement. A subsequent
        // nonempty VALID block with no samples must not inherit stale metadata.
        const auto originalBuffer = input.pBuffer;
        input.pBuffer = 0;
        rt->APOProcess(1, &src, 1, &dst);
        REQUIRE(output.u32BufferFlags == BUFFER_SILENT && output.u32ValidFrameCount == capacity);
        input.u32BufferFlags = BUFFER_VALID;
        rt->APOProcess(1, &src, 1, &dst);
        REQUIRE(output.u32BufferFlags == BUFFER_INVALID && !output.u32ValidFrameCount);
        input.pBuffer = originalBuffer;
        input.u32BufferFlags = BUFFER_INVALID;
        rt->APOProcess(1, &src, 1, &dst);
        REQUIRE(output.u32BufferFlags == BUFFER_INVALID && output.u32ValidFrameCount == 0);
        input.u32BufferFlags = BUFFER_VALID;
        input.u32ValidFrameCount = capacity + 1;
        rt->APOProcess(1, &src, 1, &dst);
        REQUIRE(output.u32BufferFlags == BUFFER_INVALID && output.u32ValidFrameCount == 0);
        REQUIRE(dest[0] == 0xcd && source == original);
        REQUIRE(config->UnlockForProcess() == S_OK);
        input.u32ValidFrameCount = 1;
        rt->APOProcess(1, &src, 1, &dst);
        REQUIRE(output.u32BufferFlags == BUFFER_INVALID && output.u32ValidFrameCount == 0);
        REQUIRE(config->UnlockForProcess() == APOERR_ALREADY_UNLOCKED);
        return true;
    }
};
}

namespace
{
// An engine-style outer COM object owns the inner unknown, not the public
// interfaces. Keep the fixture on the stack so we can inspect reference balance.
struct Outer final : IUnknown
{
    ComPtr<IUnknown> inner;
    ULONG refs = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override
    {
        if (!out) return E_POINTER;
        if (iid != __uuidof(IUnknown)) return inner->QueryInterface(iid, out);
        *out = static_cast<IUnknown*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }
};

bool CheckAggregation(IClassFactory* factory)
{
    Outer outer;
    REQUIRE(factory->CreateInstance(&outer, IID_PPV_ARGS(&outer.inner)) == S_OK);
    REQUIRE(outer.inner && outer.inner.Get() != &outer && outer.refs == 1);
    ComPtr<IUnknown> privateId;
    REQUIRE(outer.inner.As(&privateId) == S_OK && privateId.Get() == outer.inner.Get());
    REQUIRE(outer.refs == 1);
    ComPtr<IAudioProcessingObject> invalid;
    REQUIRE(factory->CreateInstance(&outer, IID_PPV_ARGS(&invalid)) == E_NOINTERFACE && !invalid);
    {
        ComPtr<IAudioProcessingObject> base;
        ComPtr<IAudioProcessingObjectRT> rt;
        ComPtr<IAudioProcessingObjectConfiguration> cfg;
        ComPtr<IAudioSystemEffects2> effects;
        REQUIRE(outer.inner.As(&base) == S_OK && outer.refs == 2);
        REQUIRE(base.As(&rt) == S_OK && rt.As(&cfg) == S_OK && cfg.As(&effects) == S_OK);
        REQUIRE(outer.refs == 5 && rt->CalcOutputFrames(257) == 257);
        ComPtr<IUnknown> publicId;
        REQUIRE(effects.As(&publicId) == S_OK && publicId.Get() == &outer && outer.refs == 6);
    }
    REQUIRE(outer.refs == 1);
    privateId.Reset();
    outer.inner.Reset();
    REQUIRE(outer.refs == 1);
    std::puts("APO_COM_AGGREGATION=PASS");
    return true;
}
}

bool CheckNeutralProcessing(IClassFactory* factory, REFCLSID clsid)
{
    REQUIRE(CheckAggregation(factory));
    Fixture f;
    REQUIRE(factory->CreateInstance(nullptr, IID_PPV_ARGS(&f.apo)) == S_OK);
    REQUIRE(f.apo.As(&f.rt) == S_OK);
    REQUIRE(f.apo.As(&f.config) == S_OK);
    ComPtr<IAudioSystemEffects> fx;
    ComPtr<IAudioSystemEffects2> fx2;
    REQUIRE(f.apo.As(&fx) == S_OK && f.apo.As(&fx2) == S_OK);
    ComPtr<IUnknown> id, other;
    REQUIRE(f.apo.As(&id) == S_OK && fx.As(&other) == S_OK && id.Get() == other.Get());
    APO_REG_PROPERTIES *a = nullptr, *b = nullptr;
    REQUIRE(f.apo->GetRegistrationProperties(&a) == S_OK && a);
    REQUIRE(f.apo->GetRegistrationProperties(&b) == S_OK && b && a != b);
    REQUIRE(a->clsid == clsid && b->u32NumAPOInterfaces == 1 && b->Flags == 13);
    REQUIRE(b->iidAPOInterfaceList[0] == __uuidof(IAudioProcessingObject));
    REQUIRE(a->u32MinInputConnections == 1 && a->u32MaxInputConnections == 1 &&
            a->u32MinOutputConnections == 1 && a->u32MaxOutputConnections == 1);
    CoTaskMemFree(a);
    CoTaskMemFree(b);
    std::puts("REQUIRED_INTERFACES_AND_REGISTRATION_OWNERSHIP=PASS");

    auto normal = Media(f32, 48000, 2, 3);
    REQUIRE(normal);
    auto in = Descriptor(normal.Get(), 128), out = in;
    auto* pi = &in;
    auto* po = &out;
    REQUIRE(f.config->LockForProcess(1, &pi, 1, &po) == APOERR_NOT_INITIALIZED);
    APOInitSystemEffects2 init{};
    init.APOInit.cbSize = sizeof(init);
    auto* raw = reinterpret_cast<BYTE*>(&init);
    REQUIRE(FAILED(f.apo->Initialize(sizeof(init), raw)));
    init.APOInit.clsid = clsid;
    REQUIRE(FAILED(f.apo->Initialize(sizeof(init) - 1, raw)));
    init.AudioProcessingMode = {0xc18e2f7e,0x933d,0x4965,{0xb7,0xd1,0x1e,0xef,0x22,0x8d,0x2a,0xf3}};
    init.InitializeForDiscoveryOnly = TRUE;
    ComPtr<IAudioProcessingObject> discovery;
    REQUIRE(factory->CreateInstance(nullptr, IID_PPV_ARGS(&discovery)) == S_OK);
    REQUIRE(discovery->Initialize(sizeof(init), raw) == S_OK);
    ComPtr<IAudioProcessingObjectConfiguration> dc;
    REQUIRE(discovery.As(&dc) == S_OK && FAILED(dc->LockForProcess(1, &pi, 1, &po)));
    init.InitializeForDiscoveryOnly = FALSE;
    REQUIRE(f.apo->Initialize(sizeof(init), raw) == S_OK);
    REQUIRE(f.apo->Initialize(sizeof(init), raw) == APOERR_ALREADY_INITIALIZED);
    UINT count = 1;
    GUID* effects = nullptr;
    REQUIRE(fx2->GetEffectsList(&effects, &count, nullptr) == S_OK && !effects && !count);
    APOInitSystemEffects legacy{};
    legacy.APOInit = {sizeof(legacy), clsid};
    ComPtr<IAudioProcessingObject> v1;
    REQUIRE(factory->CreateInstance(nullptr, IID_PPV_ARGS(&v1)) == S_OK);
    REQUIRE(v1->Initialize(sizeof(legacy), reinterpret_cast<BYTE*>(&legacy)) == S_OK);
    REQUIRE(FAILED(f.config->LockForProcess(0, nullptr, 1, &po)));
    out.u32Signature = 0;
    REQUIRE(FAILED(f.config->LockForProcess(1, &pi, 1, &po)));
    out = in;
    alignas(16) BYTE scratch[128 * 8 + 16]{};
    in.pBuffer = reinterpret_cast<UINT_PTR>(scratch);
    out.pBuffer = in.pBuffer + 16;
    REQUIRE(f.config->LockForProcess(1, &pi, 1, &po) == APOERR_BUFFERS_OVERLAP);
    in.pBuffer = out.pBuffer = 0;
    out.u32MaxFrameCount = 127;
    REQUIRE(FAILED(f.config->LockForProcess(1, &pi, 1, &po)));
    out = in;
    REQUIRE(FAILED(f.apo->IsInputFormatSupported(nullptr, nullptr, nullptr)));
    for (const auto& otherType : {Media(f32,44100,2,3), Media(f32,48000,1,4),
              Media(f32,48000,2,0x30), Media({WAVE_FORMAT_PCM,32,32},48000,2,3),
              Media({WAVE_FORMAT_PCM,32,24},48000,2,3)})
    {
        REQUIRE(otherType);
        ComPtr<IAudioMediaType> alternative;
        REQUIRE(f.apo->IsOutputFormatSupported(normal.Get(), otherType.Get(), &alternative) == S_FALSE);
        REQUIRE(alternative.Get() == normal.Get());
        out.pFormat = otherType.Get();
        REQUIRE(FAILED(f.config->LockForProcess(1, &pi, 1, &po)));
    }
    auto invalid = Media(f32, 48000, 2, 3);
    auto rejects = [&]() {
        out.pFormat = invalid.Get();
        // On unsupported format, the SDK requires the out parameter unchanged.
        IAudioMediaType* unchanged = normal.Get();
        return f.apo->IsInputFormatSupported(nullptr, invalid.Get(), &unchanged) == APOERR_FORMAT_NOT_SUPPORTED &&
               unchanged == normal.Get() && FAILED(f.config->LockForProcess(1, &pi, 1, &po));
    };
    invalid->compressed = TRUE;
    REQUIRE(rejects());
    invalid->compressed = FALSE;
    invalid->wave.Format.cbSize = 1;
    REQUIRE(rejects());
    invalid->wave = normal->wave;
    invalid->wave.Format.nBlockAlign = 4;
    REQUIRE(rejects());
    invalid->wave = normal->wave;
    invalid->wave.Samples.wValidBitsPerSample = 24;
    REQUIRE(rejects());
    invalid->wave = normal->wave;
    invalid->wave.dwChannelMask = 7;
    REQUIRE(rejects());
    invalid->wave = normal->wave;
    invalid->wave.SubFormat.Data1 = 0x92; // IEC61937 AC-3, not linear PCM
    REQUIRE(rejects());
    invalid->wave = normal->wave;
    invalid->wave.Format.nAvgBytesPerSec -= 1;
    REQUIRE(rejects());
    for (const auto& malformed : {Media({1,24,0},48000,2,3), Media({1,24,25},48000,2,3),
              Media({1,20,20},48000,2,3), Media({3,16,16},48000,2,3),
              Media(f32,0,2,3), Media(f32,48000,0,0), Media(f32,384001,2,3),
              Media({3,64,64},384000,4096,0)}) // nAvgBytesPerSec cannot fit in DWORD
    {
        invalid = malformed;
        REQUIRE(rejects());
    }
    std::puts("INITIALIZATION_AND_NEGOTIATION_GUARDS=PASS");

    // Keep an independent legacy-initialized stream locked across the entire
    // v2 matrix. Neither reconfiguration nor Reset on one may affect the other.
    ComPtr<IAudioProcessingObjectConfiguration> legacyConfig;
    ComPtr<IAudioProcessingObjectRT> legacyRt;
    REQUIRE(v1.As(&legacyConfig) == S_OK && v1.As(&legacyRt) == S_OK);
    auto legacyType = Media({1,24,24}, 44100, 1, 0, true);
    auto legacyDescriptor = Descriptor(legacyType.Get(), 1);
    auto* ld = &legacyDescriptor;
    auto legacyOutput = legacyDescriptor;
    auto* lo = &legacyOutput;
    REQUIRE(legacyConfig->LockForProcess(1, &ld, 1, &lo) == S_OK);

    constexpr Encoding encodings[] = {{1,8,8},{1,16,12},{1,16,16},{1,24,18},{1,24,20},{1,24,24},
        {1,32,16},{1,32,18},{1,32,20},{1,32,24},{1,32,32},f32,{3,64,64}};
    constexpr struct {WORD channels; DWORD mask;} layouts[] = {
        {1,4},{2,3},{3,7},{4,0x33},{6,0x3f},{6,0x60f},{8,0x63f},{12,0},{16,0},{32,0}};
    unsigned cases = 0;
    for (const auto& format : encodings)
    for (const auto& layout : layouts)
    for (const DWORD rate : {8000u,11025u,16000u,22050u,24000u,32000u,44100u,
                             48000u,88200u,96000u,176400u,192000u,352800u,384000u})
    {
        auto type = Media(format, rate, layout.channels, layout.mask);
        if (!f.Run(type.Get(), layout.channels * (format.containerBits / 8u), 257))
        {
            std::printf("Case: tag=%u valid=%u container=%u channels=%u mask=%lx rate=%lu\n",
                format.tag, format.validBits, format.containerBits, layout.channels, layout.mask, rate);
            return false;
        }
        ++cases;
    }
    for (const auto& format : {Encoding{1,16,16}, f32})
    {
        auto type = Media(format, 48000, 2, 0, true);
        REQUIRE(f.Run(type.Get(), format.containerBits / 4u, 4096));
    }
    alignas(16) BYTE mono[16]{0x11, 0x22, 0x33, 0xff};
    alignas(16) BYTE monoOut[16]{};
    APO_CONNECTION_PROPERTY input{reinterpret_cast<UINT_PTR>(mono), 1, BUFFER_VALID, APO_CONNECTION_PROPERTY_SIGNATURE};
    APO_CONNECTION_PROPERTY output{reinterpret_cast<UINT_PTR>(monoOut), 0, BUFFER_INVALID, APO_CONNECTION_PROPERTY_SIGNATURE};
    auto* src = &input;
    auto* dst = &output;
    legacyRt->APOProcess(1, &src, 1, &dst);
    REQUIRE(output.u32ValidFrameCount == 1 && output.u32BufferFlags == BUFFER_VALID);
    REQUIRE(std::memcmp(mono, monoOut, 3) == 0 && monoOut[3] == 0);
    REQUIRE(legacyConfig->UnlockForProcess() == S_OK);
    std::puts("INDEPENDENT_STREAM_STATE=PASS");
    std::printf("NEUTRAL_BIT_EXACT=PASS (%u extensible + 2 legacy matrix cases; aliased, separate, silence, bounds, re-lock)\n", cases);
    return true;
}

#ifdef INLINEEQ_APO_C2_OFFLINE
ComPtr<IAudioMediaType> C2TestFormat(DWORD rate, WORD channels, bool pcm16)
{
    constexpr Encoding pcm{WAVE_FORMAT_PCM, 16, 16};
    return Media(pcm16 ? pcm : f32, rate, channels, channels == 1 ? 4u : 3u);
}
#endif

#ifdef INLINEEQ_APO_C1
#include "C1Observation.h"
#include <evntrace.h>
// Host shim for a previously validated WAVEFORMATEX. This is not the engine's
// own IAudioMediaType, and the host does not claim an engine-assigned mode.
HRESULT WrapLiveMix(const WAVEFORMATEX* mix, IAudioMediaType** out)
{
    auto* media = new (std::nothrow) TestMedia();
    if (!media) return E_OUTOFMEMORY;
    if (mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE)
        std::memcpy(&media->wave, mix, sizeof(media->wave));
    else media->wave.Format = *mix;
    *out = media;
    return S_OK;
}

// Deliberately separate from CTest: starts a temporary ETW session. The reader
// verifies the actual provider payloads, not an accessor into test state.
bool CheckC1Counters(IClassFactory* factory, REFCLSID clsid, UINT64 session)
{
    ComPtr<IAudioProcessingObject> discovery;
    APOInitSystemEffects2 init{};
    init.APOInit = {sizeof(init), clsid};
    init.InitializeForDiscoveryOnly = TRUE;
    auto* raw = reinterpret_cast<BYTE*>(&init);
    REQUIRE(factory->CreateInstance(nullptr, IID_PPV_ARGS(&discovery)) == S_OK);
    REQUIRE(discovery->Initialize(sizeof(init), raw) == S_OK);
    init.InitializeForDiscoveryOnly = FALSE;
    init.AudioProcessingMode = {0xc18e2f7e,0x933d,0x4965,{0xb7,0xd1,0x1e,0xef,0x22,0x8d,0x2a,0xf3}};
    auto type = Media(f32, 48000, 2, 3);
    auto in = Descriptor(type.Get(), 32), out = in;
    auto* pi = &in;
    auto* po = &out;
    Fixture a, b;
    for (auto* object : {&a, &b})
    {
        REQUIRE(factory->CreateInstance(nullptr, IID_PPV_ARGS(&object->apo)) == S_OK);
        REQUIRE(object->apo.As(&object->config) == S_OK && object->apo.As(&object->rt) == S_OK);
        REQUIRE(object->apo->Initialize(sizeof(init), raw) == S_OK);
        REQUIRE(object->config->LockForProcess(1, &pi, 1, &po) == S_OK);
    }
    alignas(16) float samples[64]{};
    auto process = [&](Fixture& f, UINT32 frames, APO_BUFFER_FLAGS flags) {
        APO_CONNECTION_PROPERTY input{reinterpret_cast<UINT_PTR>(samples), frames, flags,
                                      APO_CONNECTION_PROPERTY_SIGNATURE};
        auto* src = &input;
        f.rt->APOProcess(1, &src, 1, &src);
    };
    // A negative sample in the final channel of the final valid frame.
    samples[33] = -0.000011f;
    process(a, 17, BUFFER_VALID);
    process(b, 32, BUFFER_SILENT);
    process(a, 9, BUFFER_SILENT);
    REQUIRE(EnableTraceEx2(session, &InlineEqApo::C1::ProviderId, EVENT_CONTROL_CODE_CAPTURE_STATE,
                           4, 1, 0, 2000, nullptr) == ERROR_SUCCESS);
    process(a, 33, BUFFER_VALID); // rejected: count the attempt but never the frames
    REQUIRE(a.config->UnlockForProcess() == S_OK);
    REQUIRE(a.config->LockForProcess(1, &pi, 1, &po) == S_OK);
    // The earlier signal is outside both short packets. A valid zero block,
    // the threshold itself, NaNs and infinities must not count as signal.
    process(a, 5, BUFFER_VALID);
    samples[0] = 0.00001f;
    samples[1] = -0.00001f;
    const UINT32 nonFinite[] = {0x7f800000u, 0xff800000u, 0x7fc00000u, 0x7f800001u};
    std::memcpy(samples + 2, nonFinite, sizeof(nonFinite));
    process(a, 5, BUFFER_VALID);
    REQUIRE(a.config->UnlockForProcess() == S_OK);
    REQUIRE(b.config->UnlockForProcess() == S_OK);
    return true;
}
#endif
