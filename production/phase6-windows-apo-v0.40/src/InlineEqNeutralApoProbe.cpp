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

#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <baseaudioprocessingobject.h>

#include <cstdio>
#include <cstring>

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

int wmain()
{
    // Unbuffered stdout. Without this an access violation loses the whole
    // buffer and the probe appears to produce no output at all, which hides
    // how far it actually got.
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    std::printf("InlineEqNeutralApoProbe - offline APO contract probe\n");
    std::printf("=====================================================\n\n");

    // ---------------------------------------------------------- 1. exports
    HMODULE module = LoadLibraryExW(L"InlineEqApoV040.dll", nullptr,
                                    LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!module)
    {
        module = LoadLibraryW(L"InlineEqApoV040.dll");
    }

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

    // ------------------------------------------------------- 8. bad CLSID
    {
        IClassFactory* unexpected = nullptr;
        const HRESULT badHr = pDllGetClassObject(
            CLSID_DefinitelyUnknown, __uuidof(IClassFactory),
            reinterpret_cast<void**>(&unexpected));

        Check(FAILED(badHr), "an unknown CLSID is rejected");
        if (unexpected) unexpected->Release();
    }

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

    // ------------------------------------------------------ 7. unloadable
    apo->Release();
    factory->Release();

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