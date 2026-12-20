// Deterministic offline probe for the InlineEQ neutral pass-through APO.
//
// This probe does NOT load the APO into audiodg and does NOT touch endpoint
// FX state. It proves the APO's own contract before any registry or audio
// service is involved, which is the same discipline the project used for the
// callback-completion bridge model probe.
//
// Checked:
//   1. the DLL exports the four standard COM entry points
//   2. DllGetClassObject resolves the neutral CLSID
//   3. the created object answers IAudioProcessingObject
//   4. GetLatency() returns exactly zero
//   5. CalcInputFrames() and CalcOutputFrames() are the identity function
//   6. Reset() succeeds
//   7. DllCanUnloadNow() reports unloadable once released
//   8. an unknown CLSID is rejected
//   9. factory/object/server lock lifetime and the full neutral matrix in NeutralProcessingTests.cpp

#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <baseaudioprocessingobject.h>

#include <cstdio>
#include <cstring>
#include <filesystem>

bool CheckNeutralProcessing(IClassFactory* factory, REFCLSID clsid);
#ifdef INLINEEQ_APO_C2_OFFLINE
bool CheckC2Child(HMODULE module, IClassFactory* factory, REFCLSID clsid);
#endif

namespace
{
    const CLSID CLSID_InlineEqNeutralApo = {
        0x9f2c5d73, 0x8e4b, 0x4f69,
        {0xad, 0x32, 0x7b, 0x50, 0x1e, 0x8c, 0x4f, 0xa1}
    };

    const CLSID CLSID_DefinitelyUnknown = {
        0x00000000, 0x0000, 0x0000,
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01}
    };

    int g_failures = 0;

    // Explicit typedefs. Writing the casts as
    // reinterpret_cast<STDAPI( *)(REFCLSID, REFIID, void **)>(...)
    // does not parse, because STDAPI expands to a calling-convention and
    // storage-class annotated HRESULT.
    typedef HRESULT(__cdecl* PfnDllGetClassObject)(REFCLSID, REFIID, void**);
    typedef HRESULT(__cdecl* PfnDllCanUnloadNow)();

    void Check(bool condition, const char* name, const char* detail = nullptr)
    {
        if (condition)
        {
            std::printf("PASS  %s\n", name);
        }
        else
        {
            ++g_failures;
            std::printf("FAIL  %s%s%s\n", name,
                        detail ? "  (" : "",
                        detail ? detail : "");
            if (detail) std::printf(")\n");
        }
    }
}

#ifdef INLINEEQ_APO_C1
int RunC1(IClassFactory*, REFCLSID, DWORD, const wchar_t*);
#endif

int wmain(int argc, wchar_t** argv)
{
    // Unbuffered stdout. Without this an access violation loses the whole
    // buffer and the probe appears to produce no output at all, which hides
    // how far it actually got.
    std::setvbuf(stdout, nullptr, _IONBF, 0);

#ifdef INLINEEQ_APO_C1
    const bool live = argc == 4 && !wcscmp(argv[1], L"--live-chrome");
    const bool observe = argc == 3 && !wcscmp(argv[1], L"--observe-pid");
    const bool counters = argc == 2 && !wcscmp(argv[1], L"--counter-test");
    if (argc != 1 && !live && !observe && !counters) return 2;
    DWORD pid = 0;
    if (live || observe)
    {
        if (!*argv[2] || wcsspn(argv[2], L"0123456789") != wcslen(argv[2])) return 2;
        const auto numeric = wcstoull(argv[2], nullptr, 10);
        if (!numeric || numeric > MAXDWORD) return 2;
        pid = static_cast<DWORD>(numeric);
    }
    if (observe) return RunC1(nullptr, CLSID_InlineEqNeutralApo, pid, nullptr);
#else
    (void)argv;
    if (argc != 1) return 2;
#endif
    std::printf("InlineEqNeutralApoProbe - sibling DLL contract probe\n");
    std::printf("=====================================================\n\n");

    // ---------------------------------------------------------- 1. exports
    // Test only the exact sibling build, never a deployed or PATH copy.
    wchar_t exe[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    if (!length || length >= ARRAYSIZE(exe)) return 1;
    const auto dll = std::filesystem::path(exe).parent_path() / L"InlineEqApoV040.dll";
    HMODULE module = LoadLibraryExW(dll.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);

    Check(module != nullptr, "dll loads");
    if (!module)
    {
        std::printf("\nPROBE_RESULT=FAIL (dll could not be loaded)\n");
        return 1;
    }

    PfnDllGetClassObject pDllGetClassObject =
        reinterpret_cast<PfnDllGetClassObject>(
            GetProcAddress(module, "DllGetClassObject"));
    PfnDllCanUnloadNow pDllCanUnloadNow =
        reinterpret_cast<PfnDllCanUnloadNow>(
            GetProcAddress(module, "DllCanUnloadNow"));

    Check(pDllGetClassObject != nullptr, "exports DllGetClassObject");
    Check(pDllCanUnloadNow != nullptr, "exports DllCanUnloadNow");
    Check(GetProcAddress(module, "DllRegisterServer") != nullptr, "exports DllRegisterServer");
    Check(GetProcAddress(module, "DllUnregisterServer") != nullptr, "exports DllUnregisterServer");

    if (!pDllGetClassObject || !pDllCanUnloadNow)
    {
        FreeLibrary(module);
        std::printf("\nPROBE_RESULT=FAIL (missing exports)\n");
        return 1;
    }

    // --------------------------------------------------- 2. class factory
    IClassFactory* factory = nullptr;
    HRESULT hr = pDllGetClassObject(
        CLSID_InlineEqNeutralApo, __uuidof(IClassFactory),
        reinterpret_cast<void**>(&factory));

    Check(SUCCEEDED(hr), "DllGetClassObject resolves the neutral CLSID");
    Check(factory != nullptr, "class factory returned");

    if (!factory)
    {
        FreeLibrary(module);
        std::printf("\nPROBE_RESULT=FAIL (no class factory)\n");
        return 1;
    }

#ifdef INLINEEQ_APO_C1
    if (live || counters)
    {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        int result = 1;
        if (SUCCEEDED(com))
        {
            result = RunC1(factory, CLSID_InlineEqNeutralApo, pid, live ? argv[3] : nullptr);
            CoUninitialize();
        }
        factory->Release();
        if (pDllCanUnloadNow() != S_OK || g_failures) result = 1;
        FreeLibrary(module);
        return result;
    }
#endif
    // ------------------------------------------------------- 8. bad CLSID
    {
        IClassFactory* unexpected = nullptr;
        const HRESULT badHr = pDllGetClassObject(
            CLSID_DefinitelyUnknown, __uuidof(IClassFactory),
            reinterpret_cast<void**>(&unexpected));

        Check(FAILED(badHr), "an unknown CLSID is rejected");
        if (unexpected) unexpected->Release();
    }

    // Factory references must not be shared with another factory or LockServer.
    IClassFactory* other = nullptr;
    const HRESULT otherHr = pDllGetClassObject(CLSID_InlineEqNeutralApo,
        __uuidof(IClassFactory), reinterpret_cast<void**>(&other));
    Check(otherHr == S_OK && other, "second factory returned");
    if (other)
    {
        Check(factory->LockServer(TRUE) == S_OK, "server explicitly locked");
        Check(other->Release() == 0, "second factory lifetime is independent");
        Check(pDllCanUnloadNow() == S_FALSE, "DLL pinned by live factory and lock");
        Check(factory->LockServer(FALSE) == S_OK, "server explicitly unlocked");
    }
    Check(pDllCanUnloadNow() == S_FALSE, "factory alone pins DLL");

    // ---------------------------------------------------- 3. create object
    IAudioProcessingObjectRT* apo = nullptr;
    hr = factory->CreateInstance(nullptr, __uuidof(IAudioProcessingObjectRT),
                                 reinterpret_cast<void**>(&apo));

    Check(SUCCEEDED(hr), "CreateInstance yields IAudioProcessingObjectRT");
    Check(apo != nullptr, "APO object returned");

    if (!apo)
    {
        factory->Release();
        FreeLibrary(module);
        std::printf("\nPROBE_RESULT=FAIL (no APO object)\n");
        return 1;
    }

    // Also confirm the non-realtime interface is reachable.
    {
        IAudioProcessingObject* nonRt = nullptr;
        const HRESULT q = static_cast<IUnknown*>(apo)->QueryInterface(
            __uuidof(IAudioProcessingObject),
            reinterpret_cast<void**>(&nonRt));

        Check(SUCCEEDED(q), "the object also answers IAudioProcessingObject");
        if (nonRt)
        {
            // ------------------------------------------------- 4. latency
            HNSTIME latency = 0xdeadbeef;
            const HRESULT lh = nonRt->GetLatency(&latency);

            Check(SUCCEEDED(lh), "GetLatency succeeds");
            Check(latency == 0, "GetLatency returns exactly zero",
                  "expected 0");

            // --------------------------------------------------- 6. reset
            const HRESULT rh = nonRt->Reset();
            Check(SUCCEEDED(rh), "Reset succeeds");

            nonRt->Release();
        }
    }

    // ------------------------------------------------ 5. frame identity
    {
        struct { UINT32 input; } cases[] = {
            {0}, {1}, {64}, {128}, {480}, {1024}, {4096}
        };

        bool identityHolds = true;
        for (const auto& c : cases)
        {
            const UINT32 in = static_cast<IAudioProcessingObjectRT*>(apo)
                                  ->CalcInputFrames(c.input);
            const UINT32 out = apo->CalcOutputFrames(c.input);

            if (in != c.input || out != c.input)
            {
                identityHolds = false;
                std::printf("      frames %u -> CalcInputFrames=%u CalcOutputFrames=%u\n",
                            c.input, in, out);
            }
        }

        Check(identityHolds,
              "CalcInputFrames and CalcOutputFrames are the identity function",
              "0,1,64,128,480,1024,4096");
    }

    Check(CheckNeutralProcessing(factory, CLSID_InlineEqNeutralApo),
          "system-effect lifecycle and bit-exact neutral processing");

#ifdef INLINEEQ_APO_C2_OFFLINE
    Check(CheckC2Child(module, factory, CLSID_InlineEqNeutralApo),
          "required child lifecycle, stage identity and single-pass ownership");
#else
    Check(!GetProcAddress(module, "C2CreateWithChild") && !GetProcAddress(module, "C2CreateWithIdentityPair") &&
          !GetProcAddress(module, "C2CreateStage"),
          "no offline child injection export");
#endif

    // ------------------------------------------------------ 7. unloadable
    factory->Release();
    Check(pDllCanUnloadNow() == S_FALSE, "APO alone pins DLL");
    apo->Release();

    const HRESULT unload = pDllCanUnloadNow();
    Check(unload == S_OK, "DllCanUnloadNow reports S_OK once released");

    FreeLibrary(module);

    std::printf("\n=====================================================\n");
    if (g_failures == 0)
    {
        std::printf("NEUTRAL_APO_CONTRACT=PASS\n");
        return 0;
    }

    std::printf("NEUTRAL_APO_CONTRACT=FAIL (%d)\n", g_failures);
    return 1;
}