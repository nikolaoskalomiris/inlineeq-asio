#pragma once
// Private pair EXE only. Exercise the same DllGetClassObject entry point as
// the neutral DLL, but with two lab classes. No COM registration or lookups.
#ifndef INLINEEQ_APO_C2_PAIR_HOST
#error Never build the lab controller into an APO
#endif

namespace
{
using InlineEqApo::HostInspection;
using InlineEqApo::DllCanUnloadNow;
using InlineEqApo::DllGetClassObject;

// Like the Windows engine, the controller owns the inner (non-delegating)
// IUnknown. All other interfaces hold the controller. Declare it first in
// each fixture so every public pointer is released before its private ref.
struct PairController final : IUnknown
{
    ComPtr<IUnknown> inner;
    std::atomic<ULONG> refs{1};

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid != __uuidof(IUnknown)) return inner ? inner->QueryInterface(iid,out) : E_NOINTERFACE;
        *out = static_cast<IUnknown*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }

    bool Bind(IClassFactory* factory, ComPtr<IAudioProcessingObject>& apo)
    {
        if (!factory || inner || apo) return false;
        CHECK(factory->CreateInstance(this,IID_PPV_ARGS(&inner)));
        if (!inner || inner.Get() == this || refs != 1) return false;
        CHECK(inner.As(&apo));
        ComPtr<IUnknown> id;
        CHECK(apo.As(&id));
        return id.Get() == this && refs == 3;
    }
};

bool AggregateStage(REFCLSID role, PairController& controller, ComPtr<IAudioProcessingObject>& apo)
{
    ComPtr<IClassFactory> factory;
    CHECK(DllGetClassObject(role,IID_PPV_ARGS(&factory)));
    return controller.Bind(factory.Get(),apo);
}

// No WM activation: verify both class factories concurrently, including a
// second stream from the first factory after the other role is activated.
bool FactoryContract()
{
    ComPtr<IClassFactory> first, second;
    CLSID role = Roles::Pre;
    CHECK(DllGetClassObject(role,IID_PPV_ARGS(&first)));
    role = Roles::Post;
    CHECK(DllGetClassObject(role,IID_PPV_ARGS(&second)));
    role = GUID{}; // verify factory storage is independent of the caller
    if (!first || !second || first.Get() == second.Get() || DllCanUnloadNow() != S_FALSE) return false;
    CLSID neutral{};
    CHECK(CLSIDFromString(INLINEEQ_APO_NEUTRAL_CLSID_STRING,&neutral));
    for (const auto& id : {neutral,lfx,Roles::Gfx,GUID{}})
    {
        ComPtr<IClassFactory> rejected;
        if (DllGetClassObject(id,IID_PPV_ARGS(&rejected)) != CLASS_E_CLASSNOTAVAILABLE || rejected) return false;
    }
    PairController outer[3];
    GUID ids[3]{};
    for (unsigned i = 0; i < 3; ++i)
    {
        const auto& expected = i == 1 ? Roles::Post : Roles::Pre;
        auto* factory = i == 1 ? second.Get() : first.Get();
        auto& current = outer[i];
        ComPtr<IAudioProcessingObject> apo;
        if (factory->CreateInstance(&current,IID_PPV_ARGS(&apo)) != E_NOINTERFACE || apo || current.refs != 1)
            return false;
        if (!current.Bind(factory,apo) || !Describe("aggregated",apo.Get(),expected)) return false;
        ComPtr<IUnknown> privateId;
        CHECK(current.inner.As(&privateId));
        if (privateId.Get() != current.inner.Get() || current.refs != 2) return false;
        ComPtr<IAudioProcessingObjectConfiguration> cfg;
        ComPtr<IAudioProcessingObjectRT> rt;
        ComPtr<IAudioSystemEffects3> effects;
        ComPtr<IAudioProcessingObjectNotifications> notifications;
        ComPtr<HostInspection> inspect;
        CHECK(apo.As(&cfg));
        CHECK(cfg.As(&rt));
        CHECK(rt.As(&effects));
        CHECK(effects.As(&notifications));
        CHECK(notifications.As(&inspect));
        for (IUnknown* ptr : std::array<IUnknown*,5>{cfg.Get(),rt.Get(),effects.Get(),notifications.Get(),inspect.Get()})
        {
            ComPtr<IUnknown> id;
            CHECK(ptr->QueryInterface(IID_PPV_ARGS(&id)));
            if (id.Get() != &current || current.refs != 8) return false;
        }
        APOInitSystemEffects3 wrong{};
        wrong.APOInit = {sizeof(wrong),i == 1 ? Roles::Pre : Roles::Post};
        if (apo->Initialize(sizeof(wrong),reinterpret_cast<BYTE*>(&wrong)) != APOERR_INVALID_APO_CLSID)
            return false;
        const auto r = inspect->HostRecord();
        if (r.instance == GUID{} || r.initVersion || r.locked || r.childCalls || r.calls) return false;
        for (unsigned j = 0; j < i; ++j) if (ids[j] == r.instance) return false;
        ids[i] = r.instance;
    }
    // Dropping factories and one outer must not unpin the remaining graph.
    first.Reset();
    second.Reset();
    for (auto& current : outer)
    {
        if (current.refs != 1 || DllCanUnloadNow() != S_FALSE) return false;
        current.inner.Reset();
    }
    return DllCanUnloadNow() == S_OK;
}

// The sibling in this isolated tree is the ordinary neutral control. Test
// that the lab identities and private introspection interface did not escape.
bool OrdinaryControl()
{
    wchar_t exe[32768]{};
    const auto n = GetModuleFileNameW(nullptr,exe,ARRAYSIZE(exe));
    if (!n || n >= ARRAYSIZE(exe)) return false;
    const auto path = std::filesystem::path(exe).parent_path() / L"InlineEqApoV040.dll";
    const auto dll = LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return false;
    const auto get = reinterpret_cast<Factory>(GetProcAddress(dll,"DllGetClassObject"));
    const auto unload = reinterpret_cast<HRESULT (WINAPI*)()>(GetProcAddress(dll,"DllCanUnloadNow"));
    if (!get || !unload) return false;
    for (const auto& role : {Roles::Pre,Roles::Post})
    {
        ComPtr<IClassFactory> rejected;
        if (get(role,IID_PPV_ARGS(&rejected)) != CLASS_E_CLASSNOTAVAILABLE || rejected) return false;
    }
    {
        CLSID neutral{};
        CHECK(CLSIDFromString(INLINEEQ_APO_NEUTRAL_CLSID_STRING,&neutral));
        ComPtr<IClassFactory> factory;
        ComPtr<IAudioProcessingObject> apo;
        ComPtr<HostInspection> unexpected;
        CHECK(get(neutral,IID_PPV_ARGS(&factory)));
        CHECK(factory->CreateInstance(nullptr,IID_PPV_ARGS(&apo)));
        if (apo.As(&unexpected) != E_NOINTERFACE || unexpected) return false;
    }
    return unload() == S_OK && FreeLibrary(dll);
}
} // namespace
