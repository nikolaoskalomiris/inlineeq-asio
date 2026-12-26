#pragma once
// C2Host.cpp's manual v3 fixture, built into an EXE only. Each Path owns a
// separate in-place buffer. No device opens, captures or renders in this file.
#ifndef INLINEEQ_APO_C2_PAIR_HOST
#error Not a deployable stage
#endif

namespace
{
using InlineEqApo::C1::Record;

struct WmRole
{
    const char* name;
    CLSID role, factory, metadata;
};
constexpr WmRole pre{"WM LFX", Roles::Pre, lfx, lfxMetadata};
constexpr WmRole post{"WM GFX", Roles::Post, Roles::Gfx, Roles::GfxMetadata};
constexpr GUID jblId{0xa241e400,0xaaa6,0x4120,{0x8b,0xb8,0xd6,0x75,0x42,0x19,0x85,0x60}};

// A fresh object for each discovery, control, stream and mixed stage. The
// independent direct control uses the System32 factory; the wrapped object
// uses the v3 JBL binder. Do not initialize a discovery object for streaming.
bool Direct(Factory getFactory, const WmRole& role, ComPtr<IAudioProcessingObject>& apo)
{
    ComPtr<IClassFactory> factory;
    CHECK(getFactory(role.factory, IID_PPV_ARGS(&factory)));
    CHECK(factory->CreateInstance(nullptr, IID_PPV_ARGS(&apo)));
    return Describe(role.name, apo.Get(), role.metadata);
}

bool Discover(Factory factory, const WmRole& role, const APOInitSystemEffects3& context,
              IAudioMediaType* format)
{
    std::unique_ptr<void, decltype(&CloseHandle)> event(CreateEventW(nullptr, FALSE, FALSE, nullptr), CloseHandle);
    if (!event) return false;
    ComPtr<IAudioProcessingObject> direct;
    ComPtr<IClassFactory> stage;
    ComPtr<IAudioProcessingObject> wrapped;
    ComPtr<IAudioProcessingObjectConfiguration> cfg;
    ComPtr<HostInspection> inspect;
    if (!Direct(factory, role, direct)) return false;
    CHECK(DllGetClassObject(role.role,IID_PPV_ARGS(&stage)));
    CHECK(stage->CreateInstance(nullptr,IID_PPV_ARGS(&wrapped)));
    CHECK(wrapped.As(&cfg));
    CHECK(wrapped.As(&inspect));
    if (!Describe("discovery",wrapped.Get(),role.role)) return false;
    auto control = context, test = context;
    control.InitializeForDiscoveryOnly = test.InitializeForDiscoveryOnly = TRUE;
    control.APOInit.clsid = role.factory;
    test.APOInit.clsid = role.role;
    CHECK(direct->Initialize(sizeof(control), reinterpret_cast<BYTE*>(&control)));
    CHECK(wrapped.Get()->Initialize(sizeof(test), reinterpret_cast<BYTE*>(&test)));
    if (test.APOInit.clsid != role.role || test.pServiceProvider != context.pServiceProvider) return false;
    ComPtr<IAudioSystemEffects3> a, b;
    CHECK(direct.As(&a));
    CHECK(wrapped.As(&b));
    if (!CompareLists(a.Get(), b.Get(), event.get())) return false;
    APO_CONNECTION_DESCRIPTOR input{APO_CONNECTION_BUFFER_TYPE_ALLOCATED, 0, capacity,
                                    format, APO_CONNECTION_DESCRIPTOR_SIGNATURE};
    auto output = input;
    auto* pi = &input;
    auto* po = &output;
    if (cfg->LockForProcess(1, &pi, 1, &po) != APOERR_NOT_INITIALIZED) return false;
    const auto r = inspect->HostRecord();
    return r.initVersion == 3 && r.discoveryOnly && !r.locked && !r.calls && !r.childCalls;
}

struct Totals
{
    UINT64 calls = 0, valid = 0, silent = 0, signal = 0;
    bool Match(const Record& r, const WmRole& role, HNSTIME latency) const
    {
        return r.initVersion == 3 && r.endpoint == jblId && r.mode == defaultMode && !r.discoveryOnly &&
               r.generation == 1 && r.locked && r.instance != GUID_NULL && r.rate == 44100 &&
               r.tag == WAVE_FORMAT_IEEE_FLOAT && r.containerBits == 32 && r.validBits == 32 &&
               r.channels == 2 && r.mask == 3 && r.childClass == role.factory &&
               r.childMetadata == role.metadata && r.childLatency == latency && !r.childErrors &&
               r.calls == calls && r.childCalls == calls && r.childFrames == valid + silent &&
               r.validFrames == valid && r.silentFrames == silent && r.signalBlocks == signal;
    }
};

// Silent storage is unspecified; compare only logically valid samples. These
// counters are derived from direct output, independently of the observer.
bool MatchOutput(const float* direct, APO_BUFFER_FLAGS a, const float* wrapped,
                 APO_BUFFER_FLAGS b, UINT32 frames, Totals& totals)
{
    if (a != b || (a != BUFFER_VALID && a != BUFFER_SILENT) || !frames || frames > capacity) return false;
    if (a == BUFFER_SILENT) totals.silent += frames;
    else
    {
        const size_t count = size_t(frames) * 2;
        if (std::memcmp(direct, wrapped, count * sizeof(float))) return false;
        bool signal = false;
        for (size_t i = 0; i < count; ++i)
        {
            if (!std::isfinite(direct[i])) return false;
            if (std::abs(direct[i]) > 0.00001f) signal = true;
        }
        totals.valid += frames;
        if (signal) ++totals.signal;
    }
    ++totals.calls;
    return true;
}

struct Node
{
    const WmRole& role;
    PairController outer; // must outlive the delegating public pointers below
    ComPtr<HostInspection> instance;
    Path control, wrapped;
    Totals totals;
    APO_BUFFER_FLAGS flags = BUFFER_INVALID;
    UINT32 changed = 0;
    explicit Node(const WmRole& r) : role(r) {}

    bool Start(Factory factory, const APOInitSystemEffects3& context, IAudioMediaType* format)
    {
        if (!Direct(factory, role, control.apo)) return false;
        if (!AggregateStage(role.role,outer,wrapped.apo)) return false;
        CHECK(wrapped.apo.As(&instance));
        if (!Describe("wrapper", wrapped.apo.Get(), role.role)) return false;
        auto a = context, b = context;
        a.APOInit.clsid = role.factory;
        b.APOInit.clsid = role.role;
        if (!control.Start(a, format) || !wrapped.Start(b, format) || control.latency != wrapped.latency ||
            !Describe("direct_locked", control.apo.Get(), role.metadata)) return false;
        for (auto* path : {&control, &wrapped})
            if (path->rt->CalcInputFrames(capacity) != capacity || path->rt->CalcOutputFrames(capacity) != capacity)
                return false;
        return totals.Match(instance.Get()->HostRecord(), role, control.latency);
    }

    bool Run(UINT32 frames, APO_BUFFER_FLAGS input)
    {
        const auto bytes = size_t(frames) * 2 * sizeof(float);
        std::array<float, capacity * 2> before;
        if (input == BUFFER_VALID)
        {
            if (std::memcmp(control.samples.get(), wrapped.samples.get(), bytes)) return false;
            std::memcpy(before.data(), control.samples.get(), bytes);
        }
        auto a = input, b = input;
        if (!control.Process(frames, a) || !wrapped.Process(frames, b) ||
            !MatchOutput(control.samples.get(), a, wrapped.samples.get(), b, frames, totals)) return false;
        if (a != input || (a == BUFFER_VALID && std::memcmp(before.data(), control.samples.get(), bytes))) ++changed;
        flags = a;
        return totals.Match(instance.Get()->HostRecord(), role, control.latency);
    }

    bool Stop(const char* label)
    {
        const auto r = instance.Get()->HostRecord();
        const bool ok = totals.Match(r, role, control.latency) && totals.signal > 0;
        const bool stopped = wrapped.Stop();
        const bool controlStopped = control.Stop();
        std::printf("%s calls=%llu child=%llu frames=%llu valid=%llu silent=%llu signal=%llu errors=%llu "
                    "latency100ns=%lld changed=%u\n", label, r.calls, r.childCalls, r.childFrames,
                    r.validFrames, r.silentFrames, r.signalBlocks, r.childErrors, r.childLatency, changed);
        return ok && stopped && controlStopped && !instance.Get()->HostRecord().locked;
    }
};

// Use the respective processed pre outputs, not the dry source or a common
// mix buffer. The control accumulates in double, the test adds in float.
APO_BUFFER_FLAGS Mix(const Node& a, const Node& b, Node& mix, UINT32 frames)
{
    const bool x = a.flags == BUFFER_VALID, y = b.flags == BUFFER_VALID;
    if ((!x && a.flags != BUFFER_SILENT) || (!y && b.flags != BUFFER_SILENT) ||
        !frames || frames > capacity) return BUFFER_INVALID;
    for (UINT32 i = 0; i < frames * 2; ++i)
    {
        const double reference = (x ? double(a.control.samples[i]) : 0.0) + (y ? double(b.control.samples[i]) : 0.0);
        const float candidate = (x ? a.wrapped.samples[i] : 0.f) + (y ? b.wrapped.samples[i] : 0.f);
        if (!std::isfinite(candidate) || static_cast<float>(reference) != candidate) return BUFFER_INVALID;
        mix.control.samples[i] = static_cast<float>(reference);
        mix.wrapped.samples[i] = candidate;
    }
    return x || y ? BUFFER_VALID : BUFFER_SILENT;
}

// BUFFER_VALID can contain only zeros. Demand an actual nonzero mix that
// cannot be explained by forwarding either stream alone. Check before the
// in-place post stage overwrites the sum.
bool BothContribute(const Node& a, const Node& b, const Node& mix, UINT32 frames)
{
    if (a.flags != BUFFER_VALID || b.flags != BUFFER_VALID || !frames || frames > capacity) return false;
    bool differentA = false, differentB = false, signal = false;
    for (size_t i = 0; i < size_t(frames) * 2; ++i)
    {
        const float sum = mix.wrapped.samples[i];
        differentA |= std::abs(sum - a.wrapped.samples[i]) > 0.00001f;
        differentB |= std::abs(sum - b.wrapped.samples[i]) > 0.00001f;
        signal |= std::abs(sum) > 0.00001f;
    }
    return signal && differentA && differentB;
}

bool PairSelfTest()
{
    Node a(pre), b(pre), sum(post);
    a.flags = b.flags = BUFFER_VALID;
    a.control.samples[0] = a.wrapped.samples[0] = 0.25f;
    b.control.samples[0] = b.wrapped.samples[0] = -0.125f;
    if (Mix(a,b,sum,1) != BUFFER_VALID || sum.control.samples[0] != 0.125f || sum.wrapped.samples[0] != 0.125f)
        return false;
    if (!BothContribute(a,b,sum,1)) return false;
    b.wrapped.samples[0] = 0;
    if (Mix(a,b,sum,1) != BUFFER_INVALID) return false;
    b.control.samples[0] = 0;
    if (Mix(a,b,sum,1) != BUFFER_VALID || BothContribute(a,b,sum,1)) return false;
    b.flags = BUFFER_SILENT;
    b.control.samples[0] = 1.f; // poison: logical silence must ignore this value
    if (Mix(a,b,sum,1) != BUFFER_VALID || sum.wrapped.samples[0] != 0.25f) return false;
    a.flags = BUFFER_SILENT;
    if (Mix(a,b,sum,1) != BUFFER_SILENT || Mix(a,b,sum,capacity + 1) != BUFFER_INVALID) return false;
    a.flags = BUFFER_INVALID;
    if (Mix(a,b,sum,1) != BUFFER_INVALID) return false;
    Totals totals;
    float x[]{0.25f, 0}, y[]{0.5f, 0};
    if (MatchOutput(x,BUFFER_VALID,y,BUFFER_VALID,1,totals) ||
        MatchOutput(x,BUFFER_VALID,x,BUFFER_SILENT,1,totals) ||
        !MatchOutput(x,BUFFER_VALID,x,BUFFER_VALID,1,totals)) return false;
    Record r{};
    r.instance = Roles::Post; r.endpoint = jblId; r.mode = defaultMode;
    r.generation = r.locked = 1; r.initVersion = 3;
    r.rate = 44100; r.channels = 2; r.mask = 3; r.tag = WAVE_FORMAT_IEEE_FLOAT;
    r.validBits = r.containerBits = 32;
    r.childClass = post.factory; r.childMetadata = post.metadata;
    r.calls = r.childCalls = r.validFrames = r.childFrames = r.signalBlocks = 1;
    if (!totals.Match(r,post,0) || totals.Match(r,pre,0) || totals.Match(r,post,1)) return false;
    auto wrong = r; wrong.childCalls = 0;
    if (totals.Match(wrong,post,0)) return false;
    wrong = r; ++wrong.childFrames;
    if (totals.Match(wrong,post,0)) return false;
    wrong = r; ++wrong.childErrors;
    if (totals.Match(wrong,post,0)) return false;
    std::puts("WM_PAIR_ORACLE=PASS");
    return true;
}

// Reject a missing endpoint on the second role after the first real WM child
// has locked. Neither processing path may be used, in either activation order.
bool PartialActivation(Factory factory, const APOInitSystemEffects3& context,
                       IAudioMediaType* format, const WmRole& ready, const WmRole& missing)
{
    Node first(ready);
    if (!first.Start(factory,context,format)) return false;
    {
        PairController outer;
        ComPtr<IAudioProcessingObject> apo;
        ComPtr<IAudioProcessingObjectConfiguration> cfg;
        ComPtr<HostInspection> inspect;
        if (!AggregateStage(missing.role,outer,apo)) return false;
        CHECK(apo.As(&cfg));
        CHECK(apo.As(&inspect));
        auto bad = context;
        bad.APOInit.clsid = missing.role;
        bad.pAPOEndpointProperties = nullptr;
        if (apo->Initialize(sizeof(bad),reinterpret_cast<BYTE*>(&bad)) != E_INVALIDARG ||
            cfg->LockForProcess(0,nullptr,0,nullptr) != APOERR_NOT_INITIALIZED) return false;
        ComPtr<IUnknown> child;
        if (inspect->HostChildIdentity(&child) != E_UNEXPECTED || child) return false;
        const auto r = inspect->HostRecord();
        if (r.initVersion || r.locked || r.generation || r.calls || r.childCalls) return false;
    }
    if (!first.wrapped.Stop() || !first.control.Stop()) return false;
    const auto r = first.instance->HostRecord();
    return !r.locked && !r.calls && !r.childCalls && !r.childErrors && r.generation == 1;
}

bool CheckPair(Factory factory, const APOInitSystemEffects3& context, IAudioMediaType* format)
{
    if (context.InitializeForDiscoveryOnly || context.AudioProcessingMode != defaultMode ||
        InlineEqApo::C1::EndpointId(context.pAPOEndpointProperties) != jblId) return false;
    if (!FactoryContract() || !PartialActivation(factory,context,format,pre,post) || DllCanUnloadNow() != S_OK ||
        !PartialActivation(factory,context,format,post,pre) || DllCanUnloadNow() != S_OK) return false;
    std::puts("PAIR_AGGREGATION_AND_PARTIAL_UNWIND=PASS orders=2");
    if (!Discover(factory, post, context, format) || !Discover(factory, pre, context, format)) return false;
    Node a(pre), b(pre), mix(post);
    std::array<ComPtr<IUnknown>,6> ids;
    size_t index = 0;
    for (Node* node : {&a,&b,&mix})
    {
        if (!node->Start(factory,context,format)) return false;
        CHECK(node->control.apo.As(&ids[index]));
        CHECK(node->instance.Get()->HostChildIdentity(&ids[index+1]));
        index += 2;
    }
    for (size_t i = 0; i < ids.size(); ++i)
    {
        if (!ids[i]) return false;
        for (size_t j = 0; j < i; ++j) if (ids[i].Get() == ids[j].Get()) return false;
    }
    const auto first = a.instance.Get()->HostRecord().instance, second = b.instance.Get()->HostRecord().instance;
    const auto last = mix.instance.Get()->HostRecord().instance;
    if (first == second || first == last || second == last) return false;
    std::puts("WM_PAIR_DISCOVERY_AND_DISTINCT_INSTANCES=PASS");

    unsigned both = 0;
    for (UINT32 n : {64u,128u,256u,capacity})
    {
        for (unsigned active : {3u,1u,2u,0u})
        {
            for (UINT32 i = 0; i < 2 * n; ++i)
            {
                a.control.samples[i] = a.wrapped.samples[i] = (active & 1) ? float(int(i % 23) - 11) / 128.f : 0.f;
                b.control.samples[i] = b.wrapped.samples[i] = (active & 2) ? float(int(i % 17) - 8) / 256.f : 0.f;
            }
            const auto failed = [n, active](const char* stage) {
                std::printf("WM_PAIR_MISMATCH stage=%s frames=%u input_mask=%u\n", stage, n, active);
                return false;
            };
            if (!a.Run(n, (active & 1) ? BUFFER_VALID : BUFFER_SILENT)) return failed("preA");
            if (!b.Run(n, (active & 2) ? BUFFER_VALID : BUFFER_SILENT)) return failed("preB");
            const auto flags = Mix(a,b,mix,n);
            if (flags == BUFFER_INVALID) return failed("sum");
            if (active == 3 && !BothContribute(a,b,mix,n)) return failed("missing_contribution");
            const auto prior = mix.totals.signal;
            if (!mix.Run(n,flags)) return failed("post");
            if (active == 3 && mix.totals.signal > prior) ++both;
        }
    }
    const bool postOk = mix.Stop("post"), bOk = b.Stop("preB"), aOk = a.Stop("preA");
    std::printf("WM_PAIR_TWO_STREAM_SIGNAL=%u/4\n",both);
    return postOk && bOk && aOk && both == 4;
}
} // namespace
