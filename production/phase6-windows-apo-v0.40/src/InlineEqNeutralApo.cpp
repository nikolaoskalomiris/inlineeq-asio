// InlineEQ neutral pass-through APO implementation and COM registration.
//
// Step B research artefact. See InlineEqNeutralApo.h for the contract and for
// why the APO interfaces are implemented directly instead of deriving from the
// SDK's CBaseAudioProcessingObject.

#include "InlineEqNeutralApo.h"
#include "InlineEqApoIdentifiers.h"

#include <objbase.h>
#include <strsafe.h>
#include <new>
#include <string>

namespace
{
    // Frozen identities. See InlineEqApoIdentifiers.h.
    const CLSID CLSID_InlineEqNeutralApo = {
        0x9f2c5d73, 0x8e4b, 0x4f69,
        {0xad, 0x32, 0x7b, 0x50, 0x1e, 0x8c, 0x4f, 0xa1}
    };

    std::atomic<long> g_objectCount{0};
    std::atomic<long> g_serverLocks{0};

    bool setStringValue(HKEY root, const std::wstring& subKey,
                        const wchar_t* valueName, const std::wstring& value)
    {
        HKEY key = nullptr;
        LONG rc = RegCreateKeyExW(
            root, subKey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
            KEY_WRITE, nullptr, &key, nullptr);

        if (rc != ERROR_SUCCESS)
            return false;

        rc = RegSetValueExW(
            key, valueName, 0, REG_SZ,
            reinterpret_cast<const BYTE*>(value.c_str()),
            static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));

        RegCloseKey(key);
        return rc == ERROR_SUCCESS;
    }

    std::wstring clsidText(REFCLSID clsid)
    {
        wchar_t text[64]{};
        if (StringFromGUID2(clsid, text,
                static_cast<int>(sizeof(text) / sizeof(text[0]))) <= 0)
            return std::wstring();

        return std::wstring(text);
    }
}

namespace
{
    // The module handle of THIS DLL.
    //
    // GetModuleFileNameW(nullptr, ...) returns the module that owns the calling
    // thread, which is the HOST, not this DLL. When the audio engine, regsvr32
    // or a PowerShell host calls DllRegisterServer, passing nullptr records the
    // wrong InprocServer32 path and the engine can never instantiate the APO.
    // The handle must be captured from DllMain.
    HMODULE g_inlineEqApoModule = nullptr;
}

extern "C" BOOL WINAPI DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        g_inlineEqApoModule = hModule;

    return TRUE;
}

namespace InlineEqApo
{
namespace
{
    // CRegAPOProperties<N> ends with IID m_aAdditionalAPOIIDs[N - 1]. With a
    // single declared interface that array is zero-sized, which MSVC reports as
    // C4815. The warning is inherent to the SDK helper at N=1 and is benign:
    // the loop that would populate the array does not execute.
#pragma warning(push)
#pragma warning(disable: 4815)

    // The SDK helper that builds and owns an APO_REG_PROPERTIES. One interface
    // is declared, so its variadic tail is empty and its loop does not run.
    CRegAPOProperties<1> g_neutralApoRegProperties(
        CLSID_InlineEqNeutralApo,
        INLINEEQ_APO_NEUTRAL_NAME,
        L"InlineEQ Audio",
        0,   // major version
        40,  // minor version
        __uuidof(IAudioProcessingObjectRT));

#pragma warning(pop)
}

NeutralPassThroughApo::NeutralPassThroughApo()
    : initialized_(false)
{
    g_objectCount.fetch_add(1, std::memory_order_relaxed);
}

NeutralPassThroughApo::~NeutralPassThroughApo()
{
    g_objectCount.fetch_sub(1, std::memory_order_relaxed);
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::QueryInterface(
    REFIID riid,
    void** ppvObject)
{
    if (!ppvObject)
        return E_POINTER;

    *ppvObject = nullptr;

    // This class multiply-inherits two MIDL interfaces, each with its own
    // IUnknown subobject and its own vtable. Casting to void* is NOT sufficient:
    // static_cast<void*>(this) yields the address of the FIRST base subobject,
    // so a caller asking for IAudioProcessingObjectRT would receive a pointer
    // whose vtable is IAudioProcessingObject's, and every subsequent call would
    // read the wrong slot.
    //
    // Each interface must therefore be cast to its own type.
    if (riid == __uuidof(IUnknown))
    {
        // Both bases derive from IUnknown, so a bare IUnknown* cast is
        // ambiguous. Take it through the first declared interface.
        *ppvObject = static_cast<IAudioProcessingObject*>(this);
    }
    else if (riid == __uuidof(IAudioProcessingObject))
    {
        *ppvObject = static_cast<IAudioProcessingObject*>(this);
    }
    else if (riid == __uuidof(IAudioProcessingObjectRT))
    {
        *ppvObject = static_cast<IAudioProcessingObjectRT*>(this);
    }
    else
    {
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

ULONG STDMETHODCALLTYPE NeutralPassThroughApo::AddRef()
{
    return static_cast<ULONG>(refCount_.fetch_add(1, std::memory_order_relaxed) + 1);
}

ULONG STDMETHODCALLTYPE NeutralPassThroughApo::Release()
{
    const ULONG remaining =
        static_cast<ULONG>(refCount_.fetch_sub(1, std::memory_order_acq_rel) - 1);

    if (remaining == 0)
        delete this;

    return remaining;
}

// ---------------------------------------------------------------------------
// IAudioProcessingObject
// ---------------------------------------------------------------------------

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::Reset()
{
    // The neutral APO holds no IIR history and no cached connection state, so
    // there is nothing to reset. Reporting success is the honest result.
    initialized_ = false;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::GetLatency(HNSTIME* pTime)
{
    if (!pTime)
        return E_POINTER;

    // Exactly zero. No lookahead, no buffering, no deliberate block delay.
    *pTime = 0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::GetRegistrationProperties(
    APO_REG_PROPERTIES** ppRegProps)
{
    if (!ppRegProps)
        return E_POINTER;

    // A plain struct, not an interface. The engine reads it and does not
    // release it, so a stable static instance is correct.
    *ppRegProps = &g_neutralApoRegProperties.m_Properties;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::Initialize(
    UINT32 cbDataSize,
    BYTE* pbyData)
{
    UNREFERENCED_PARAMETER(cbDataSize);
    UNREFERENCED_PARAMETER(pbyData);

    // The neutral APO carries no configuration.
    initialized_ = true;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::IsInputFormatSupported(
    IAudioMediaType* pOppositeFormat,
    IAudioMediaType* pRequestedInputFormat,
    IAudioMediaType** ppSupportedInputFormat)
{
    UNREFERENCED_PARAMETER(pOppositeFormat);

    if (!ppSupportedInputFormat)
        return E_POINTER;

    // Accept the requested format unchanged. A neutral APO must not narrow the
    // negotiated format; the real EQ will validate it in Step E.
    *ppSupportedInputFormat = pRequestedInputFormat;
    if (*ppSupportedInputFormat)
        (*ppSupportedInputFormat)->AddRef();

    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::IsOutputFormatSupported(
    IAudioMediaType* pOppositeFormat,
    IAudioMediaType* pRequestedOutputFormat,
    IAudioMediaType** ppSupportedOutputFormat)
{
    UNREFERENCED_PARAMETER(pOppositeFormat);

    if (!ppSupportedOutputFormat)
        return E_POINTER;

    *ppSupportedOutputFormat = pRequestedOutputFormat;
    if (*ppSupportedOutputFormat)
        (*ppSupportedOutputFormat)->AddRef();

    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::GetInputChannelCount(
    UINT32* pu32ChannelCount)
{
    if (!pu32ChannelCount)
        return E_POINTER;

    // The APO is channel-agnostic: it reports no channel restriction and lets
    // the engine's own negotiation decide.
    *pu32ChannelCount = 0;
    return S_OK;
}

// ---------------------------------------------------------------------------
// IAudioProcessingObjectRT
// ---------------------------------------------------------------------------

void STDMETHODCALLTYPE NeutralPassThroughApo::APOProcess(
    UINT32 u32NumInputConnections,
    APO_CONNECTION_PROPERTY** ppInputConnections,
    UINT32 u32NumOutputConnections,
    APO_CONNECTION_PROPERTY** ppOutputConnections)
{
    // Neutral pass-through.
    //
    // Step E will replace this body with prepared-coefficient processing over
    // the same connection properties. The frame accounting, the absence of
    // allocation and the absence of locks must survive that change.
    //
    // For the neutral case there is nothing to compute: when the graph supports
    // in-place processing the engine hands the same buffers to both sides, and
    // the frame counts below are the identity function.
    UNREFERENCED_PARAMETER(u32NumInputConnections);
    UNREFERENCED_PARAMETER(ppInputConnections);
    UNREFERENCED_PARAMETER(u32NumOutputConnections);
    UNREFERENCED_PARAMETER(ppOutputConnections);
}

UINT32 STDMETHODCALLTYPE NeutralPassThroughApo::CalcInputFrames(
    UINT32 u32OutputFrameCount)
{
    return u32OutputFrameCount;
}

UINT32 STDMETHODCALLTYPE NeutralPassThroughApo::CalcOutputFrames(
    UINT32 u32InputFrameCount)
{
    return u32InputFrameCount;
}

// ---------------------------------------------------------------------------
// COM class factory
// ---------------------------------------------------------------------------
namespace
{
    class NeutralApoClassFactory final : public IClassFactory
    {
    public:
        NeutralApoClassFactory()
        {
            g_serverLocks.fetch_add(1, std::memory_order_relaxed);
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject)
        {
            if (!ppvObject)
                return E_POINTER;

            *ppvObject = nullptr;

            if (riid == __uuidof(IUnknown) || riid == __uuidof(IClassFactory))
            {
                *ppvObject = static_cast<IClassFactory*>(this);
                g_serverLocks.fetch_add(1, std::memory_order_relaxed);
                return S_OK;
            }

            return E_NOINTERFACE;
        }

        ULONG STDMETHODCALLTYPE AddRef()
        {
            return static_cast<ULONG>(
                g_serverLocks.fetch_add(1, std::memory_order_relaxed) + 1);
        }

        ULONG STDMETHODCALLTYPE Release()
        {
            const ULONG remaining = static_cast<ULONG>(
                g_serverLocks.fetch_sub(1, std::memory_order_acq_rel) - 1);

            if (remaining == 0)
                delete this;

            return remaining;
        }

        HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppvObject)
        {
            if (!ppvObject)
                return E_POINTER;

            *ppvObject = nullptr;

            if (pUnkOuter)
                return CLASS_E_NOAGGREGATION;

            auto* apo = new (std::nothrow) NeutralPassThroughApo();
            if (!apo)
                return E_OUTOFMEMORY;

            const HRESULT hr = apo->QueryInterface(riid, ppvObject);
            if (FAILED(hr))
            {
                apo->Release();
                return hr;
            }

            // Release the constructor's own reference. The caller now owns the
            // single reference created by QueryInterface. Without this the
            // object never reaches zero and DllCanUnloadNow can never report
            // S_OK, so the DLL stays loaded for the life of audiodg.
            apo->Release();

            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE LockServer(BOOL fLock)
        {
            if (fLock)
                g_serverLocks.fetch_add(1, std::memory_order_relaxed);
            else
                g_serverLocks.fetch_sub(1, std::memory_order_relaxed);

            return S_OK;
        }

    private:
        ~NeutralApoClassFactory() = default;
    };
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv)
{
    if (!ppv)
        return E_POINTER;

    *ppv = nullptr;

    if (rclsid != CLSID_InlineEqNeutralApo)
        return CLASS_E_CLASSNOTAVAILABLE;

    if (!IsEqualGUID(riid, __uuidof(IClassFactory)) &&
        !IsEqualGUID(riid, __uuidof(IUnknown)))
        return CLASS_E_CLASSNOTAVAILABLE;

    auto* factory = new (std::nothrow) NeutralApoClassFactory();
    if (!factory)
        return E_OUTOFMEMORY;

    const HRESULT hr = factory->QueryInterface(riid, ppv);
    if (FAILED(hr))
    {
        factory->Release();
        return hr;
    }

    // Same rule as the APO object: drop the constructor's own reference so the
    // server lock count can reach zero and DllCanUnloadNow can report S_OK.
    factory->Release();

    return S_OK;
}

STDAPI DllCanUnloadNow()
{
    return (g_objectCount.load(std::memory_order_relaxed) == 0 &&
            g_serverLocks.load(std::memory_order_relaxed) == 0)
        ? S_OK
        : S_FALSE;
}

STDAPI DllRegisterServer()
{
    const std::wstring clsid = clsidText(CLSID_InlineEqNeutralApo);
    if (clsid.empty())
        return E_FAIL;

    const std::wstring objectKey =
        std::wstring(INLINEEQ_APO_REGISTRATION_SUBKEY) + L"\\" + clsid;

    // The audio engine discovers APOs under HKCR\AudioEngine\
    // AudioProcessingObjects\{CLSID}.
    if (!setStringValue(HKEY_CLASSES_ROOT, objectKey, nullptr,
                        INLINEEQ_APO_NEUTRAL_NAME))
        return E_FAIL;

    if (!setStringValue(HKEY_CLASSES_ROOT, objectKey, L"FriendlyName",
                        INLINEEQ_APO_NEUTRAL_NAME))
        return E_FAIL;

    const std::wstring classKey = std::wstring(L"CLSID\\") + clsid;

    if (!setStringValue(HKEY_CLASSES_ROOT, classKey, nullptr,
                        INLINEEQ_APO_NEUTRAL_NAME))
        return E_FAIL;

    wchar_t modulePath[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(g_inlineEqApoModule, modulePath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        return E_FAIL;

    const std::wstring inprocKey = classKey + L"\\InprocServer32";

    if (!setStringValue(HKEY_CLASSES_ROOT, inprocKey, nullptr,
                        std::wstring(modulePath)))
        return E_FAIL;

    if (!setStringValue(HKEY_CLASSES_ROOT, inprocKey, L"ThreadingModel",
                        std::wstring(L"Both")))
        return E_FAIL;

    return S_OK;
}

STDAPI DllUnregisterServer()
{
    const std::wstring clsid = clsidText(CLSID_InlineEqNeutralApo);
    if (clsid.empty())
        return E_FAIL;

    RegDeleteTreeW(
        HKEY_CLASSES_ROOT,
        (std::wstring(INLINEEQ_APO_REGISTRATION_SUBKEY) + L"\\" + clsid).c_str());

    RegDeleteTreeW(
        HKEY_CLASSES_ROOT,
        (std::wstring(L"CLSID\\") + clsid).c_str());

    return S_OK;
}

} // namespace InlineEqApo