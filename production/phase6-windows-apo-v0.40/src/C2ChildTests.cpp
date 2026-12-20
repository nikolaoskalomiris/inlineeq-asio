// C2 offline only: exercise the actual sibling DLL. No COM activation, device or ETW.
#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <wrl/client.h>
#include "InlineEqApoIdentifiers.h"
#include "C2TestGraph.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>

using Microsoft::WRL::ComPtr;
ComPtr<IAudioMediaType> C2TestFormat(DWORD rate, WORD channels = 2, bool pcm16 = false);

namespace
{
#define REQUIRE(expr) do { if (!(expr)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); return false; } } while (false)
using Create = HRESULT (WINAPI*)(REFCLSID, IAudioProcessingObject*, IAudioProcessingObject**);
constexpr CLSID original{0xbd783524,0x88af,0x4275,{0x95,0xc0,0x47,0xf6,0xc1,0x55,0xad,0x61}};
constexpr GUID mode{0xc18e2f7e,0x933d,0x4965,{0xb7,0xd1,0x1e,0xef,0x22,0x8d,0x2a,0xf3}};

enum class Result { Transform, Silent, Invalid, Short, Excess, Redirect };

// Stack-owned, with a retained reference so every failure path is inspectable.
struct Child final : IAudioProcessingObject, IAudioProcessingObjectConfiguration, IAudioProcessingObjectRT
{
    ULONG refs = 1;
    CLSID advertised = original, expectedInit = original;
    float bias = 0.0f;
    unsigned* releaseOrder = nullptr;
    unsigned position = 0;
    InlineEqApo::C2::RenderPlan* reviseDuringInit = nullptr;
    unsigned initializations = 0, locks = 0, unlocks = 0, resets = 0, calls = 0;
    bool noRT = false, noConfig = false, inPlace = true, locked = false, badCall = false;
    bool nonIdentity = false, discovery = false, checkFirstWrite = false;
    unsigned refOps = 0;
    UINT32 initSize = 0;
    HRESULT initHr = S_OK, inputHr = S_OK, outputHr = S_OK, lockHr = S_OK;
    HRESULT resetHr = S_OK, unlockHr = S_OK, latencyHr = S_OK;
    HNSTIME latency = 12345;
    Result result = Result::Transform;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IAudioProcessingObject))
            *out = static_cast<IAudioProcessingObject*>(this);
        else if (!noRT && iid == __uuidof(IAudioProcessingObjectRT))
            *out = static_cast<IAudioProcessingObjectRT*>(this);
        else if (!noConfig && iid == __uuidof(IAudioProcessingObjectConfiguration))
            *out = static_cast<IAudioProcessingObjectConfiguration*>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { ++refOps; return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { ++refOps; return --refs; }
    HRESULT STDMETHODCALLTYPE GetRegistrationProperties(APO_REG_PROPERTIES** out) override
    {
        *out = static_cast<APO_REG_PROPERTIES*>(CoTaskMemAlloc(sizeof(APO_REG_PROPERTIES)));
        if (!*out) return E_OUTOFMEMORY;
        auto& p = **out;
        p = {};
        p.clsid = advertised;
        p.Flags = inPlace ? APO_FLAG_INPLACE : APO_FLAG_NONE;
        p.u32MinInputConnections = p.u32MaxInputConnections = 1;
        p.u32MinOutputConnections = p.u32MaxOutputConnections = 1;
        p.u32NumAPOInterfaces = 1;
        p.iidAPOInterfaceList[0] = __uuidof(IAudioProcessingObject);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Initialize(UINT32 size, BYTE* bytes) override
    {
        ++initializations;
        if (reviseDuringInit) reviseDuringInit->owner = reviseDuringInit->pre.slot;
        initSize = size;
        APOInitSystemEffects2 data{};
        if (size != sizeof(data) && size != sizeof(APOInitSystemEffects)) return E_INVALIDARG;
        std::memcpy(&data, bytes, size);
        if (data.APOInit.cbSize != size || data.APOInit.clsid != expectedInit) return APOERR_INVALID_APO_CLSID;
        discovery = data.InitializeForDiscoveryOnly != FALSE;
        if (size == sizeof(data) && (data.AudioProcessingMode != mode || data.nSoftwareIoConnectorIndex != 7))
            return E_INVALIDARG;
        std::memset(bytes, 0, size); // must be a private copy
        return initHr;
    }
    HRESULT STDMETHODCALLTYPE GetLatency(HNSTIME* time) override
    {
        if (!locked) return APOERR_ALREADY_UNLOCKED;
        *time = latency;
        return latencyHr;
    }
    HRESULT STDMETHODCALLTYPE Reset() override { ++resets; return resetHr; }
    HRESULT STDMETHODCALLTYPE GetInputChannelCount(UINT32* n) override { *n = 2; return S_OK; }
    static HRESULT Format(HRESULT hr, IAudioMediaType* requested, IAudioMediaType** out)
    {
        if (SUCCEEDED(hr) && out) { requested->AddRef(); *out = requested; }
        return hr;
    }
    HRESULT STDMETHODCALLTYPE IsInputFormatSupported(IAudioMediaType*, IAudioMediaType* t, IAudioMediaType** out) override
    { return Format(inputHr, t, out); }
    HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(IAudioMediaType*, IAudioMediaType* t, IAudioMediaType** out) override
    { return Format(outputHr, t, out); }
    HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 n, APO_CONNECTION_DESCRIPTOR** in,
        UINT32 m, APO_CONNECTION_DESCRIPTOR** out) override
    {
        ++locks;
        if (locked || n != 1 || m != 1 || (*in)->pFormat != (*out)->pFormat ||
            (*in)->u32MaxFrameCount != 4 || (*out)->u32MaxFrameCount != 4) return E_UNEXPECTED;
        locked = lockHr == S_OK;
        return lockHr;
    }
    HRESULT STDMETHODCALLTYPE UnlockForProcess() override
    {
        ++unlocks;
        if (releaseOrder) *releaseOrder = *releaseOrder * 10 + position;
        if (!locked) return E_UNEXPECTED;
        locked = false;
        return unlockHr;
    }
    UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 frames) override { return frames; }
    UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 frames) override { return frames + (nonIdentity ? 1u : 0u); }
    void STDMETHODCALLTYPE APOProcess(UINT32 n, APO_CONNECTION_PROPERTY** in,
        UINT32 m, APO_CONNECTION_PROPERTY** out) override
    {
        ++calls;
        const auto& a = **in;
        auto& b = **out;
        if (!locked || n != 1 || m != 1 || a.u32ValidFrameCount > 4 ||
            (a.u32BufferFlags != BUFFER_VALID && a.u32BufferFlags != BUFFER_SILENT) ||
            b.u32BufferFlags != BUFFER_INVALID) { badCall = true; return; }
        if (checkFirstWrite && calls == 1 && *reinterpret_cast<const float*>(b.pBuffer) != 0.0f)
            badCall = true; // wrapper must not pre-copy the dry signal
        if (a.u32Signature == APO_CONNECTION_PROPERTY_V2_SIGNATURE)
        {
            if (b.u32Signature != APO_CONNECTION_PROPERTY_V2_SIGNATURE) { badCall = true; return; }
            reinterpret_cast<APO_CONNECTION_PROPERTY_V2&>(b).u64QPCTime =
                reinterpret_cast<const APO_CONNECTION_PROPERTY_V2&>(a).u64QPCTime + 1;
        }
        b.u32ValidFrameCount = a.u32ValidFrameCount;
        b.u32BufferFlags = BUFFER_VALID;
        switch (result)
        {
        case Result::Invalid: b.u32BufferFlags = BUFFER_INVALID; return;
        case Result::Short: --b.u32ValidFrameCount; return;
        case Result::Excess: ++b.u32ValidFrameCount; return;
        case Result::Redirect: b.pBuffer = 0; return;
        case Result::Silent: b.u32BufferFlags = BUFFER_SILENT; return;
        case Result::Transform: break;
        }
        const auto* src = reinterpret_cast<const float*>(a.pBuffer);
        auto* dst = reinterpret_cast<float*>(b.pBuffer);
        for (UINT32 i = 0; i < a.u32ValidFrameCount * 2; ++i)
            dst[i] = a.u32BufferFlags == BUFFER_SILENT ? 0.125f : src[i] * 0.5f + bias;
    }
};

struct Rig
{
    Child child;
    ComPtr<IAudioProcessingObject> apo;
    ComPtr<IAudioProcessingObjectConfiguration> cfg;
    ComPtr<IAudioProcessingObjectRT> rt;
    ComPtr<IAudioMediaType> format = C2TestFormat(44100);
    bool Open(Create create)
    {
        return create(original, &child, &apo) == S_OK && apo && apo.As(&cfg) == S_OK && apo.As(&rt) == S_OK;
    }
    HRESULT Init(REFCLSID clsid, BOOL discovery = FALSE)
    {
        APOInitSystemEffects2 data{};
        data.APOInit = {sizeof(data), clsid};
        data.AudioProcessingMode = mode;
        data.nSoftwareIoConnectorIndex = 7;
        data.InitializeForDiscoveryOnly = discovery;
        const auto hr = apo->Initialize(sizeof(data), reinterpret_cast<BYTE*>(&data));
        return data.APOInit.clsid == clsid && data.AudioProcessingMode == mode ? hr : E_UNEXPECTED;
    }
    HRESULT Lock()
    {
        APO_CONNECTION_DESCRIPTOR a{APO_CONNECTION_BUFFER_TYPE_ALLOCATED, 0, 4, format.Get(),
                                    APO_CONNECTION_DESCRIPTOR_SIGNATURE};
        auto b = a;
        auto* in = &a;
        auto* out = &b;
        return cfg->LockForProcess(1, &in, 1, &out);
    }
    bool RejectsProcessing()
    {
        const auto before = child.calls;
        alignas(16) float samples[8]{1};
        APO_CONNECTION_PROPERTY prop{reinterpret_cast<UINT_PTR>(samples), 1,
                                     BUFFER_VALID, APO_CONNECTION_PROPERTY_SIGNATURE};
        auto* p = &prop;
        rt->APOProcess(1, &p, 1, &p);
        return prop.u32BufferFlags == BUFFER_INVALID && !prop.u32ValidFrameCount &&
               child.calls == before && samples[0] == 1;
    }
    bool Close()
    {
        rt.Reset(); cfg.Reset(); apo.Reset();
        return child.refs == 1 && !child.locked && !child.badCall;
    }
};

bool CheckSetup(Create create, IClassFactory* factory, REFCLSID clsid)
{
    Child child;
    ComPtr<IAudioProcessingObject> rejected, self;
    REQUIRE(factory->CreateInstance(nullptr, IID_PPV_ARGS(&self)) == S_OK);
    REQUIRE(FAILED(create(original, nullptr, &rejected)) && !rejected);
    CLSID reserved{};
    REQUIRE(CLSIDFromString(INLINEEQ_APO_CLSID_STRING, &reserved) == S_OK);
    // Reject even if the candidate claims exactly the forbidden identity.
    for (const CLSID& id : {GUID_NULL, clsid, reserved})
    {
        child.advertised = id;
        REQUIRE(create(id, &child, &rejected) == APOERR_INVALID_APO_CLSID && !rejected);
    }
    child.advertised = original;
    REQUIRE(FAILED(create(original, self.Get(), &rejected)) && !rejected);
    REQUIRE(FAILED(create(mode, &child, &rejected)) && !rejected);
    for (bool* fault : {&child.noRT, &child.noConfig, &child.inPlace})
    {
        *fault = !*fault;
        REQUIRE(FAILED(create(original, &child, &rejected)) && !rejected);
        *fault = !*fault;
        REQUIRE(child.refs == 1 && child.initializations == 0);
    }
    Rig r;
    REQUIRE(r.Open(create));
    REQUIRE(r.Init(original) == APOERR_INVALID_APO_CLSID && !r.child.initializations);
    r.child.initHr = E_ACCESSDENIED;
    REQUIRE(r.Init(clsid) == E_ACCESSDENIED && FAILED(r.Lock()) && r.child.locks == 0);
    REQUIRE(FAILED(r.Init(clsid)) && r.child.initializations == 1 && r.RejectsProcessing());
    REQUIRE(r.Close());
    Rig discovery;
    REQUIRE(discovery.Open(create) && discovery.Init(clsid, TRUE) == S_OK);
    REQUIRE(discovery.child.discovery && FAILED(discovery.Lock()) && discovery.child.locks == 0);
    REQUIRE(discovery.Close());
    Rig legacy;
    REQUIRE(legacy.Open(create));
    APOInitSystemEffects data{};
    data.APOInit = {sizeof(data), clsid};
    REQUIRE(legacy.apo->Initialize(sizeof(data), reinterpret_cast<BYTE*>(&data)) == S_OK);
    REQUIRE(data.APOInit.clsid == clsid && legacy.child.initSize == sizeof(data));
    REQUIRE(legacy.Lock() == S_OK && legacy.Close() && legacy.child.unlocks == 1);
    std::puts("C2_IDENTITY_INITIALIZATION_AND_RELEASE=PASS");
    return true;
}

bool CheckLock(Create create, REFCLSID clsid)
{
    Rig r;
    REQUIRE(r.Open(create) && r.Init(clsid) == S_OK);
    REQUIRE(r.Init(clsid) == APOERR_ALREADY_INITIALIZED && r.child.initializations == 1);
    auto* f = r.format.Get();
    auto other = C2TestFormat(48000);
    ComPtr<IAudioMediaType> supported;
    REQUIRE(r.apo->IsInputFormatSupported(nullptr, f, &supported) == S_OK && supported.Get() == f);
    REQUIRE(r.apo->IsOutputFormatSupported(f, other.Get(), &supported) == S_FALSE && supported.Get() == f);
    auto* unchanged = other.Get();
    r.child.inputHr = S_FALSE;
    REQUIRE(r.apo->IsInputFormatSupported(nullptr, f, &unchanged) == APOERR_FORMAT_NOT_SUPPORTED);
    REQUIRE(unchanged == other.Get() && FAILED(r.Lock()) && !r.child.locks);
    r.child.inputHr = S_OK;
    r.child.outputHr = E_FAIL;
    REQUIRE(r.apo->IsOutputFormatSupported(f, f, nullptr) == E_FAIL);
    REQUIRE(r.Lock() == E_FAIL && !r.child.locks);
    r.child.outputHr = S_OK;
    r.child.lockHr = E_ACCESSDENIED;
    REQUIRE(r.Lock() == E_ACCESSDENIED && r.child.locks == 1 && !r.child.unlocks);
    REQUIRE(r.RejectsProcessing());
    UINT32 count = 0;
    REQUIRE(FAILED(r.apo->GetInputChannelCount(&count)) && FAILED(r.cfg->UnlockForProcess()));
    r.child.lockHr = S_OK;
    r.child.nonIdentity = true;
    REQUIRE(FAILED(r.Lock()) && r.child.unlocks == 1 && !r.child.locked);
    r.child.nonIdentity = false;
    r.child.latencyHr = E_FAIL;
    REQUIRE(r.Lock() == E_FAIL && r.child.unlocks == 2 && !r.child.locked);
    r.child.latencyHr = S_OK;
    r.child.latency = -1;
    REQUIRE(FAILED(r.Lock()) && r.child.unlocks == 3 && !r.child.locked);
    r.child.latency = 12345;
    REQUIRE(r.Lock() == S_OK && r.Lock() == APOERR_APO_LOCKED && r.child.locks == 5);
    HNSTIME latency = 0;
    REQUIRE(r.apo->GetLatency(&latency) == S_OK && latency == 12345);
    REQUIRE(r.apo->Reset() == S_OK && r.child.resets == 1);
    r.child.resetHr = E_FAIL;
    REQUIRE(r.apo->Reset() == E_FAIL && r.child.resets == 2);
    REQUIRE(r.RejectsProcessing());
    REQUIRE(r.cfg->UnlockForProcess() == S_OK && r.child.unlocks == 4);
    REQUIRE(FAILED(r.apo->GetLatency(&latency)) && FAILED(r.cfg->UnlockForProcess()));
    r.child.latency = 42;
    REQUIRE(r.Lock() == S_OK && r.apo->GetLatency(&latency) == S_OK && latency == 42);
    r.child.unlockHr = E_FAIL;
    REQUIRE(r.cfg->UnlockForProcess() == E_FAIL && FAILED(r.Lock()));
    REQUIRE(r.Close() && r.child.unlocks == 5);
    Rig rollback;
    REQUIRE(rollback.Open(create) && rollback.Init(clsid) == S_OK);
    rollback.child.latencyHr = E_FAIL;
    rollback.child.unlockHr = E_ACCESSDENIED;
    REQUIRE(rollback.Lock() == E_ACCESSDENIED && rollback.RejectsProcessing());
    REQUIRE(FAILED(rollback.Lock()) && rollback.child.locks == 1 && rollback.child.unlocks == 1);
    REQUIRE(rollback.Close() && rollback.child.unlocks == 1);
    std::puts("C2_NEGOTIATION_LATENCY_AND_LOCK_ROLLBACK=PASS");
    return true;
}

bool CheckAudio(Create create, REFCLSID clsid)
{
    Rig r, second;
    REQUIRE(r.Open(create) && r.Init(clsid) == S_OK && r.Lock() == S_OK);
    REQUIRE(second.Open(create) && second.Init(clsid) == S_OK && second.Lock() == S_OK);
    alignas(16) float samples[8]{1, -1, 0.5f, -0.5f, 9, 9, 9, 9};
    alignas(16) float target[8]{0, 0, 0, 0, 7, 7, 7, 7};
    const auto src = reinterpret_cast<UINT_PTR>(samples);
    const auto dst = reinterpret_cast<UINT_PTR>(target);
    APO_CONNECTION_PROPERTY input{src, 2, BUFFER_VALID, APO_CONNECTION_PROPERTY_SIGNATURE};
    APO_CONNECTION_PROPERTY output{dst, 4, BUFFER_VALID, APO_CONNECTION_PROPERTY_SIGNATURE};
    auto* in = &input;
    auto* out = &output;
    auto process = [&](APO_BUFFER_FLAGS expected, UINT32 frames, unsigned calls) {
        r.rt->APOProcess(1, &in, 1, &out);
        return out == &output && output.pBuffer == dst && output.u32BufferFlags == expected &&
               output.u32ValidFrameCount == frames && r.child.calls == calls && !r.child.badCall;
    };
    const auto refOps = r.child.refOps;
    r.child.checkFirstWrite = true;
    REQUIRE(process(BUFFER_VALID, 2, 1));
    REQUIRE(target[0] == 0.5f && target[1] == -0.5f && target[2] == 0.25f && target[3] == -0.25f);
    REQUIRE(target[4] == 7 && samples[0] == 1 && samples[4] == 9);
    r.rt->APOProcess(1, &in, 1, &in); // same metadata and same audio buffer
    REQUIRE(input.u32BufferFlags == BUFFER_VALID && input.u32ValidFrameCount == 2);
    REQUIRE(samples[0] == 0.5f && samples[3] == -0.25f && samples[4] == 9 && r.child.calls == 2);
    input.u32BufferFlags = BUFFER_SILENT; // an original effect can generate a tail
    REQUIRE(process(BUFFER_VALID, 2, 3) && target[0] == 0.125f && target[3] == 0.125f);
    input.u32BufferFlags = BUFFER_VALID;
    r.child.result = Result::Silent;
    REQUIRE(process(BUFFER_SILENT, 2, 4));
    REQUIRE(second.child.calls == 0);
    second.rt->APOProcess(1, &in, 1, &out);
    REQUIRE(second.child.calls == 1 && target[0] == 0.25f && output.u32BufferFlags == BUFFER_VALID);
    REQUIRE(second.Close() && r.child.calls == 4 && r.child.locked);
    unsigned calls = 4;
    for (auto fault : {Result::Invalid, Result::Short, Result::Excess, Result::Redirect})
    {
        r.child.result = fault;
        REQUIRE(process(BUFFER_INVALID, 0, ++calls));
    }
    r.child.result = Result::Transform;
    input.u32ValidFrameCount = 0;
    REQUIRE(process(BUFFER_VALID, 0, ++calls));
    input.u32ValidFrameCount = 5;
    REQUIRE(process(BUFFER_INVALID, 0, calls));
    input.u32ValidFrameCount = 2;
    input.u32BufferFlags = BUFFER_INVALID;
    REQUIRE(process(BUFFER_INVALID, 0, calls));
    input.u32BufferFlags = BUFFER_VALID;
    input.pBuffer = 0;
    REQUIRE(process(BUFFER_INVALID, 0, calls));
    input.pBuffer = dst + sizeof(float);
    REQUIRE(process(BUFFER_INVALID, 0, calls));
    input.pBuffer = src;
    input.u32Signature = 0;
    REQUIRE(process(BUFFER_INVALID, 0, calls));
    APO_CONNECTION_PROPERTY_V2 timed{{src, 4, BUFFER_VALID, APO_CONNECTION_PROPERTY_V2_SIGNATURE}, 123};
    auto* p = &timed.property;
    r.rt->APOProcess(1, &p, 1, &p);
    ++calls;
    REQUIRE(timed.u64QPCTime == 124 && timed.property.u32BufferFlags == BUFFER_VALID);
    REQUIRE(timed.property.u32ValidFrameCount == 4 && samples[7] == 4.5f && r.child.calls == calls);
    REQUIRE(r.child.refOps == refOps);
    input.u32Signature = APO_CONNECTION_PROPERTY_SIGNATURE;
    REQUIRE(r.cfg->UnlockForProcess() == S_OK && process(BUFFER_INVALID, 0, calls));
    REQUIRE(r.Close() && r.child.unlocks == 1);
    std::puts("C2_CHILD_ONCE_OUTPUT_FLAGS_BOUNDS_AND_ISOLATION=PASS");
    return true;
}

using namespace InlineEqApo::C2;

struct PairFixture
{
    RenderPlan plan{{Slot::Sfx, original, original}, {Slot::Mfx, original, original},
                    Slot::Mfx, OtherCorrection::Absent};
    Child a, b, post;
    unsigned order = 0;
    APOInitSystemEffects2 context{};
    ComPtr<IAudioMediaType> format = C2TestFormat(44100);
    TestGraph graph; // released before the stack-owned children

    PairFixture()
    {
        // Both children have distinct factory and advertised IDs (as on JBL).
        plan.pre.metadata.Data1 += 1;
        plan.post.original.Data1 += 2;
        plan.post.metadata.Data1 += 3;
        a.advertised = b.advertised = plan.pre.metadata;
        post.expectedInit = plan.post.original;
        post.advertised = plan.post.metadata;
        a.bias = b.bias = 0.125f;
        post.bias = -0.0625f;
        post.latency = 6789;
        a.releaseOrder = b.releaseOrder = post.releaseOrder = &order;
        a.position = 1; b.position = 2; post.position = 3;
        context.AudioProcessingMode = mode;
        context.nSoftwareIoConnectorIndex = 7;
    }
    HRESULT Start(CreateStage create)
    {
        return graph.Start(create, plan, {&a, &b, &post}, context, format.Get(), 4);
    }
    bool Clean() const
    {
        for (const auto* c : {&a, &b, &post})
            if (c->refs != 1 || c->locked || c->badCall || c->unlocks > 1) return false;
        return !graph.Ready();
    }
};

bool CheckStageIdentity(CreateStage create, REFCLSID neutral)
{
    PairFixture f;
    ComPtr<IAudioProcessingObject> obj;
    REQUIRE(create(nullptr, PreMix, &f.a, &obj) == E_POINTER && !obj);
    REQUIRE(FAILED(create(&f.plan, neutral, &f.a, &obj)) && !obj);
    REQUIRE(FAILED(create(&f.plan, PreMix, &f.post, &obj)) && !obj);
    REQUIRE(FAILED(create(&f.plan, PostMix, &f.a, &obj)) && !obj);
    CLSID reserved{};
    REQUIRE(CLSIDFromString(INLINEEQ_APO_CLSID_STRING, &reserved) == S_OK);
    for (const CLSID& bad : {GUID_NULL, neutral, reserved, PreMix, PostMix})
    {
        auto invalid = f.plan;
        invalid.post.original = bad; // reject a bad peer before publishing even the first stage
        REQUIRE(FAILED(create(&invalid, PreMix, &f.a, &obj)) && !obj);
        invalid = f.plan;
        invalid.pre.metadata = bad;
        REQUIRE(FAILED(create(&invalid, PostMix, &f.post, &obj)) && !obj);
    }
    for (unsigned fault = 0; fault != 8; ++fault)
    {
        auto p = f.plan;
        switch (fault)
        {
        case 0: p.pre.slot = Slot::Lfx; break;
        case 1: p.post.slot = Slot::Sfx; break;
        case 2: p.owner = Slot::None; break;
        case 3: p.owner = Slot::Efx; break;
        case 4: p.elsewhere = OtherCorrection::Present; break;
        case 5: p.elsewhere = OtherCorrection::Unknown; break;
        case 6: p.post.original = p.pre.original; break;
        case 7: p.post.metadata = p.pre.metadata; break;
        }
        REQUIRE(FAILED(create(&p, PreMix, &f.a, &obj)) && !obj);
    }
    REQUIRE(f.Clean());
    REQUIRE(create(&f.plan, PostMix, &f.post, &obj) == S_OK);
    auto init = f.context;
    init.APOInit = {sizeof(init), PreMix};
    REQUIRE(obj->Initialize(sizeof(init), reinterpret_cast<BYTE*>(&init)) == APOERR_INVALID_APO_CLSID);
    REQUIRE(f.post.initializations == 0);
    init.APOInit.clsid = PostMix;
    REQUIRE(obj->Initialize(sizeof(init), reinterpret_cast<BYTE*>(&init)) == S_OK);
    for (const auto& invalid : {C2TestFormat(44100,1), C2TestFormat(44100,2,true)})
    {
        REQUIRE(obj->IsInputFormatSupported(nullptr, invalid.Get(), nullptr) == APOERR_FORMAT_NOT_SUPPORTED);
        REQUIRE(obj->IsOutputFormatSupported(nullptr, invalid.Get(), nullptr) == APOERR_FORMAT_NOT_SUPPORTED);
        PairFixture unsupported;
        unsupported.format = invalid;
        REQUIRE(unsupported.Start(create) == APOERR_INVALID_CONNECTION_FORMAT);
        REQUIRE(!unsupported.a.locks && unsupported.Clean());
    }
    obj.Reset();
    REQUIRE(f.Clean());
    std::puts("C2_STAGE_IDENTITIES_AND_ROUTE_GUARDS=PASS");
    return true;
}

struct Blocks
{
    alignas(16) float x[8]{0.5f,-0.5f, 0.25f,0.75f, 9,9,9,9};
    alignas(16) float y[8]{0.25f,0.75f, -0.5f,0.25f, 8,8,8,8};
    alignas(16) float z[8]{7,7,7,7,7,7,7,7};
    APO_CONNECTION_PROPERTY a{reinterpret_cast<UINT_PTR>(x),2,BUFFER_VALID,APO_CONNECTION_PROPERTY_SIGNATURE};
    APO_CONNECTION_PROPERTY b{reinterpret_cast<UINT_PTR>(y),2,BUFFER_VALID,APO_CONNECTION_PROPERTY_SIGNATURE};
    APO_CONNECTION_PROPERTY mix{reinterpret_cast<UINT_PTR>(z),0,BUFFER_INVALID,APO_CONNECTION_PROPERTY_SIGNATURE};
    bool Run(TestGraph& graph) { return graph.Process(a,b,mix); }
};

bool CheckPairedAudio(CreateStage create)
{
    for (auto slot : {Slot::Mfx, Slot::Efx, Slot::Gfx})
    for (bool perStream : {false,true})
    {
        PairFixture f;
        f.plan.pre.slot = slot == Slot::Gfx ? Slot::Lfx : Slot::Sfx;
        f.plan.post.slot = slot;
        f.plan.owner = perStream ? f.plan.pre.slot : slot;
        REQUIRE(f.Start(create) == S_OK && f.graph.Ready());
        const auto initBytes = slot == Slot::Gfx ? sizeof(APOInitSystemEffects) : sizeof(APOInitSystemEffects2);
        for (const auto* c : {&f.a, &f.b, &f.post})
            REQUIRE(c->initSize == initBytes && c->initializations == 1 && c->locks == 1 && !c->calls);
        // Modifying the controller's copy after setup must not move ownership.
        f.plan.owner = perStream ? slot : f.plan.pre.slot;
        HNSTIME latency = -1;
        REQUIRE(f.graph.Latency(0,&latency) == S_OK && latency == 12345);
        REQUIRE(f.graph.Latency(1,&latency) == S_OK && latency == 12345);
        REQUIRE(f.graph.Latency(2,&latency) == S_OK && latency == 6789);
        const auto refs = f.a.refOps + f.b.refOps + f.post.refOps;
        Blocks data;
        REQUIRE(data.Run(f.graph) && data.mix.u32BufferFlags == BUFFER_VALID && data.mix.u32ValidFrameCount == 2);
        // Independent, binary-exact oracle. The biases make placement observable:
        // first left sample uncorrected 1/4, pre-only 3/32, post-only 1/8, both 3/64.
        constexpr float beforeA[]{0.375f,-0.125f,0.25f,0.5f};
        constexpr float beforeB[]{0.25f,0.5f,-0.125f,0.25f};
        constexpr float preResult[]{0.09375f,0.03125f,-0.03125f,0.125f};
        constexpr float postResult[]{0.125f,0.0625f,0.0f,0.15625f};
        for (unsigned i = 0; i < 4; ++i)
        {
            REQUIRE(data.x[i] == beforeA[i] * (perStream ? 0.5f : 1.0f));
            REQUIRE(data.y[i] == beforeB[i] * (perStream ? 0.5f : 1.0f));
            REQUIRE(data.z[i] == (perStream ? preResult[i] : postResult[i]));
        }
        REQUIRE(data.x[4] == 9 && data.y[4] == 8 && data.z[4] == 7);
        REQUIRE(f.a.calls == 1 && f.b.calls == 1 && f.post.calls == 1);
        // A silent child must contribute zero, not the untouched source bytes.
        f.b.result = Result::Silent;
        Blocks one;
        REQUIRE(one.Run(f.graph) && one.z[0] == (perStream ? 0.03125f : 0.0625f));
        f.a.result = Result::Silent;
        Blocks tail;
        REQUIRE(tail.Run(f.graph) && tail.mix.u32BufferFlags == BUFFER_VALID);
        REQUIRE(tail.z[0] == (perStream ? 0.125f : 0.0625f)); // tail generated AFTER the mix
        f.post.result = Result::Silent;
        Blocks silent;
        REQUIRE(silent.Run(f.graph) && silent.mix.u32BufferFlags == BUFFER_SILENT && silent.z[0] == 7);
        f.post.result = Result::Excess;
        Blocks bad;
        REQUIRE(!bad.Run(f.graph) && !bad.mix.u32ValidFrameCount && bad.mix.u32BufferFlags == BUFFER_INVALID);
        REQUIRE(f.a.calls == 5 && f.b.calls == 5 && f.post.calls == 5);
        f.b.result = Result::Invalid;
        Blocks partial;
        REQUIRE(!partial.Run(f.graph) && !partial.mix.u32ValidFrameCount && partial.mix.u32BufferFlags == BUFFER_INVALID);
        REQUIRE(f.a.calls == 6 && f.b.calls == 6 && f.post.calls == 5);
        REQUIRE(f.a.refOps + f.b.refOps + f.post.refOps == refs);
        REQUIRE(f.graph.Stop() == S_OK && f.order == 321 && f.Clean());
        REQUIRE(!data.Run(f.graph));
    }
    std::puts("C2_TWO_STREAMS_ONE_MIX=PASS (3 slot pairs x 2 owners)");
    return true;
}

bool CheckGraphIsolation(CreateStage create)
{
    // Reentrant controller update between construction of stream A and B.
    // Only the *next* graph may see the new selection, even in one process.
    PairFixture first, next;
    first.a.reviseDuringInit = &first.plan;
    REQUIRE(first.Start(create) == S_OK && first.plan.owner == Slot::Sfx);
    next.plan = first.plan;
    REQUIRE(next.Start(create) == S_OK);
    Blocks a, b, again;
    REQUIRE(a.Run(first.graph) && a.z[0] == 0.125f && a.y[0] == 0.25f);
    REQUIRE(b.Run(next.graph) && b.z[0] == 0.09375f && b.y[0] == 0.125f);
    REQUIRE(next.graph.Stop() == S_OK && next.Clean());
    REQUIRE(again.Run(first.graph) && again.z[0] == 0.125f);
    REQUIRE(first.graph.Stop() == S_OK && first.Clean());
    std::puts("C2_GRAPH_SNAPSHOT_AND_ISOLATION=PASS");
    return true;
}

bool CheckBufferIsolation(CreateStage create)
{
    PairFixture f;
    f.plan.owner = Slot::Sfx;
    REQUIRE(f.Start(create) == S_OK);
    // Each stage may run in place, but two stream inputs must not alias each
    // other: that would pass one set of samples through the marker twice.
    for (unsigned fault = 0; fault != 7; ++fault)
    {
        Blocks data;
        switch (fault)
        {
        case 0: data.b.pBuffer = data.a.pBuffer; break;
        case 1: data.b.pBuffer = data.a.pBuffer + 2 * sizeof(float); break;
        case 2: data.mix.pBuffer = data.b.pBuffer + sizeof(float); break;
        case 3: data.b.u32ValidFrameCount = 1; break;
        case 4: data.b.u32BufferFlags = BUFFER_INVALID; break;
        case 5: data.a.u32ValidFrameCount = data.b.u32ValidFrameCount = 5; break;
        case 6: data.mix.u32Signature = 0; break;
        }
        REQUIRE(!data.Run(f.graph) && !data.mix.u32ValidFrameCount && data.mix.u32BufferFlags == BUFFER_INVALID);
        REQUIRE(!f.a.calls && !f.b.calls && !f.post.calls);
        REQUIRE(data.x[0] == 0.5f && data.y[0] == 0.25f && data.z[0] == 7);
    }
    Blocks good;
    REQUIRE(good.Run(f.graph) && good.z[0] == 0.09375f);
    REQUIRE(f.graph.Stop() == S_OK && f.Clean());
    std::puts("C2_PAIRED_BUFFER_ISOLATION=PASS");
    return true;
}

bool CheckPairedRollback(CreateStage create)
{
    for (unsigned fault = 0; fault < 8; ++fault)
    {
        PairFixture f;
        unsigned expected = 21;
        switch (fault)
        {
        case 0: f.a.initHr = E_FAIL; expected = 0; break;
        case 1: f.b.lockHr = E_FAIL; expected = 1; break;
        case 2: f.post.noRT = true; break;
        case 3: f.post.initHr = E_FAIL; break;
        case 4: f.post.inputHr = S_FALSE; break;
        case 5: f.post.lockHr = E_FAIL; break;
        case 6: f.post.latencyHr = E_FAIL; expected = 321; break;
        case 7: f.post.lockHr = E_FAIL; f.b.unlockHr = E_ACCESSDENIED; break;
        }
        const auto hr = f.Start(create);
        REQUIRE(FAILED(hr) && f.order == expected && f.Clean());
        if (fault == 7) REQUIRE(hr == E_ACCESSDENIED);
        Blocks data;
        REQUIRE(!data.Run(f.graph) && !f.a.calls && !f.b.calls && !f.post.calls);
        REQUIRE(FAILED(f.Start(create)) && f.graph.Stop() == S_OK && f.order == expected);
    }
    PairFixture missing, reused;
    REQUIRE(FAILED(missing.graph.Start(create, missing.plan, {&missing.a,&missing.b,nullptr},
                                       missing.context, missing.format.Get(), 4)) && missing.Clean());
    REQUIRE(FAILED(reused.graph.Start(create, reused.plan, {&reused.a,&reused.a,&reused.post},
                                      reused.context, reused.format.Get(), 4)) && reused.Clean());
    REQUIRE(!missing.a.initializations && !reused.a.initializations);
    std::puts("C2_PARTIAL_GRAPH_REJECT_AND_UNWIND=PASS");
    return true;
}
} // namespace

bool CheckC2Child(HMODULE module, IClassFactory* factory, REFCLSID clsid)
{
    const auto create = reinterpret_cast<Create>(GetProcAddress(module, "C2CreateWithChild"));
    REQUIRE(create);
    REQUIRE(CheckSetup(create, factory, clsid));
    // Real WM LFX advertises a different internal ID from its factory. Do not
    // infer the expected ID from the injected object or change its init CLSID.
    using Pair = HRESULT (WINAPI*)(REFCLSID, REFCLSID, IAudioProcessingObject*, IAudioProcessingObject**);
    const auto pair = reinterpret_cast<Pair>(GetProcAddress(module, "C2CreateWithIdentityPair"));
    REQUIRE(pair);
    Rig alternate;
    auto metadata = original;
    metadata.Data1 ^= 1;
    alternate.child.advertised = metadata;
    REQUIRE(!alternate.Open(create));
    REQUIRE(pair(original, mode, &alternate.child, &alternate.apo) == APOERR_INVALID_APO_CLSID);
    REQUIRE(pair(clsid, metadata, &alternate.child, &alternate.apo) == APOERR_INVALID_APO_CLSID);
    alternate.child.advertised = clsid;
    REQUIRE(pair(original, clsid, &alternate.child, &alternate.apo) == APOERR_INVALID_APO_CLSID);
    alternate.child.advertised = metadata;
    REQUIRE(pair(original, metadata, &alternate.child, &alternate.apo) == S_OK && alternate.apo);
    REQUIRE(alternate.Init(clsid) == S_OK && alternate.Close());
    std::puts("C2_DISTINCT_FACTORY_AND_METADATA=PASS");
    REQUIRE(CheckLock(create, clsid));
    REQUIRE(CheckAudio(create, clsid));
    std::puts("C2_OFFLINE_CHILD_CONTRACT=PASS");
    const auto stage = reinterpret_cast<InlineEqApo::C2::CreateStage>(GetProcAddress(module, "C2CreateStage"));
    REQUIRE(stage);
    REQUIRE(CheckStageIdentity(stage, clsid));
    REQUIRE(CheckPairedAudio(stage));
    REQUIRE(CheckGraphIsolation(stage));
    REQUIRE(CheckBufferIsolation(stage));
    REQUIRE(CheckPairedRollback(stage));
    std::puts("C2_PAIRED_OWNERSHIP=PASS");
    return true;
}
