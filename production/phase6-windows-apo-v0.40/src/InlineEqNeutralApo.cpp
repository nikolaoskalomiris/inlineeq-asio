// InlineEQ neutral pass-through APO implementation and COM registration.
//
// Step C0 research. See InlineEqNeutralApo.h for the contract and for
// why the APO interfaces are implemented directly instead of deriving from the
// SDK's CBaseAudioProcessingObject.
//
// Correction (2026-12-14, Step B): the SDK's audiobaseprocessingobject.lib is
// a static library that DOES contain the CBaseAudioProcessingObject
// implementation plus RegisterAPO/UnregisterAPO - no separate WDK installation
// is required. This phase links that library and uses RegisterAPO for the
// registration metadata, exactly as Equalizer APO's DllRegisterServer does.
// The direct implementation negotiates matching PCM and float containers.

#include "InlineEqNeutralApo.h"
#include "InlineEqApoIdentifiers.h"
#include "LinearAudioFormat.h"
#include <cstring>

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
    //
    // The declared interface and flags copy what Equalizer APO registers
    // (EqualizerAPO.cpp regPreMix/regPostMix: IAudioProcessingObject with
    // FRAMESPERSECOND_MUST_MATCH | BITSPERSAMPLE_MUST_MATCH | INPLACE = 13)
    // and what Microsoft's own system APOs publish under
    // AudioProcessingObjects (Flags=13, APOInterface0 = IAudioProcessingObject
    // {FD7F2B29-24D0-4B5C-B177-592C39F9CA10}). The engine reads this metadata
    // from the registry; without NumAPOInterfaces/APOInterface0 it silently
    // skips the APO. Observed 2026-12-14: a shared session on the JBL Charge 3
    // loaded the neighbouring slot's WM effect (WMALFXGFXDSP.dll) but never
    // this DLL, while the registration carried only (Default)+FriendlyName.
    CRegAPOProperties<1> g_neutralApoRegProperties(
        CLSID_InlineEqNeutralApo,
        INLINEEQ_APO_NEUTRAL_NAME,
        L"InlineEQ Audio",
        0,   // major version
        40,  // minor version
        __uuidof(IAudioProcessingObject),
        (APO_FLAG)(APO_FLAG_INPLACE | APO_FLAG_FRAMESPERSECOND_MUST_MATCH
                       | APO_FLAG_BITSPERSAMPLE_MUST_MATCH));

#pragma warning(pop)
}

NeutralPassThroughApo::NeutralPassThroughApo(IUnknown* outer)
    : inner_(*this), controller_(outer ? outer : static_cast<IUnknown*>(&inner_))
{
    g_objectCount.fetch_add(1, std::memory_order_relaxed);
}

NeutralPassThroughApo::~NeutralPassThroughApo() = default;

HRESULT NeutralPassThroughApo::Create(IUnknown* outer, REFIID iid, void** result)
{
    if (!result) return E_POINTER;
    *result = nullptr;
    if (outer && iid != __uuidof(IUnknown)) return E_NOINTERFACE;
    auto* apo = new (std::nothrow) NeutralPassThroughApo(outer);
    if (!apo) return E_OUTOFMEMORY;
    const HRESULT hr = apo->inner_.QueryInterface(iid, result);
    apo->inner_.Release(); // balance construction, not a reference on the outer
    return hr;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::QueryInterface(REFIID iid, void** result)
{
    return controller_->QueryInterface(iid, result);
}

ULONG STDMETHODCALLTYPE NeutralPassThroughApo::AddRef() { return controller_->AddRef(); }
ULONG STDMETHODCALLTYPE NeutralPassThroughApo::Release() { return controller_->Release(); }

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::Inner::QueryInterface(REFIID iid, void** result)
{
    if (!result) return E_POINTER;
    *result = nullptr;
    if (iid == __uuidof(IUnknown))
    {
        *result = static_cast<IUnknown*>(this);
        AddRef();
        return S_OK;
    }
    if (iid == __uuidof(IAudioProcessingObject))
        *result = static_cast<IAudioProcessingObject*>(&owner_);
    else if (iid == __uuidof(IAudioProcessingObjectRT))
        *result = static_cast<IAudioProcessingObjectRT*>(&owner_);
    else if (iid == __uuidof(IAudioProcessingObjectConfiguration))
        *result = static_cast<IAudioProcessingObjectConfiguration*>(&owner_);
    else if (iid == __uuidof(IAudioSystemEffects))
        *result = static_cast<IAudioSystemEffects*>(&owner_);
    else if (iid == __uuidof(IAudioSystemEffects2))
        *result = static_cast<IAudioSystemEffects2*>(&owner_);
    else return E_NOINTERFACE;

    owner_.AddRef(); // public interface references belong to the controller
    return S_OK;
}

ULONG STDMETHODCALLTYPE NeutralPassThroughApo::Inner::AddRef()
{
    return refs_.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE NeutralPassThroughApo::Inner::Release()
{
    const ULONG remaining = refs_.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (!remaining)
    {
        delete &owner_;
        // Keep the module pinned through member destruction (including ETW teardown).
        g_objectCount.fetch_sub(1, std::memory_order_relaxed);
    }

    return remaining;
}

// ---------------------------------------------------------------------------
// IAudioProcessingObject
// ---------------------------------------------------------------------------

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::Reset()
{
    // No sample history to clear. Reset does not tear down the configuration.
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

    // CRegAPOProperties<1>: the sole IID fits in the fixed-size structure.
    // Each caller owns an independent copy, never the registration singleton.
    *ppRegProps = static_cast<APO_REG_PROPERTIES*>(CoTaskMemAlloc(sizeof(APO_REG_PROPERTIES)));
    if (!*ppRegProps) return E_OUTOFMEMORY;
    std::memcpy(*ppRegProps, &g_neutralApoRegProperties.m_Properties, sizeof(APO_REG_PROPERTIES));
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::Initialize(
    UINT32 cbDataSize,
    BYTE* pbyData)
{
    if (initialized_) return APOERR_ALREADY_INITIALIZED;
    if (!pbyData) return E_POINTER;
    if (cbDataSize != sizeof(APOInitSystemEffects) && cbDataSize != sizeof(APOInitSystemEffects2))
        return E_INVALIDARG;
    APOInitBaseStruct header{};
    std::memcpy(&header, pbyData, sizeof(header));
    if (header.cbSize != cbDataSize) return E_INVALIDARG;
    if (header.clsid != CLSID_InlineEqNeutralApo) return APOERR_INVALID_APO_CLSID;
    if (cbDataSize == sizeof(APOInitSystemEffects2))
    {
        APOInitSystemEffects2 init{};
        std::memcpy(&init, pbyData, sizeof(init));
        discoveryOnly_ = init.InitializeForDiscoveryOnly != FALSE;
        processingMode_ = init.AudioProcessingMode;
    }
#ifdef INLINEEQ_APO_C1
    // Both initialization versions begin with the same base and property stores.
    APOInitSystemEffects base{};
    std::memcpy(&base, pbyData, sizeof(base));
    observation_.Initialize(base.pAPOEndpointProperties,
        cbDataSize == sizeof(APOInitSystemEffects2) ? 2u : 1u, processingMode_, discoveryOnly_);
#endif
    initialized_ = true;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::GetEffectsList(GUID** effects, UINT* count, HANDLE)
{
    if (!effects || !count) return E_POINTER;
    *effects = nullptr;
    *count = 0; // No active EQ and no dynamic effect-list changes in this neutral build.
    return S_OK;
}

namespace
{
    bool describe(IAudioMediaType* type, LinearAudioFormat& format)
    {
        BOOL compressed = TRUE;
        return type && type->IsCompressedFormat(&compressed) == S_OK && !compressed &&
               ParseLinearFormat(type->GetAudioFormat(), format);
    }

    HRESULT negotiate(IAudioMediaType* opposite, IAudioMediaType* requested,
                      IAudioMediaType** supported)
    {
        if (!requested) return E_POINTER;
        LinearAudioFormat a{}, b{};
        if (!describe(requested, a) || (opposite && !describe(opposite, b)))
            return APOERR_FORMAT_NOT_SUPPORTED;
        const bool match = !opposite || a == b;
        if (supported)
        {
            *supported = match ? requested : opposite;
            (*supported)->AddRef();
        }
        return match ? S_OK : S_FALSE; // Suggest identity; never silently convert.
    }
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::IsInputFormatSupported(
    IAudioMediaType* pOppositeFormat,
    IAudioMediaType* pRequestedInputFormat,
    IAudioMediaType** ppSupportedInputFormat)
{
    return negotiate(pOppositeFormat, pRequestedInputFormat, ppSupportedInputFormat);
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::IsOutputFormatSupported(
    IAudioMediaType* pOppositeFormat,
    IAudioMediaType* pRequestedOutputFormat,
    IAudioMediaType** ppSupportedOutputFormat)
{
    return negotiate(pOppositeFormat, pRequestedOutputFormat, ppSupportedOutputFormat);
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::GetInputChannelCount(
    UINT32* pu32ChannelCount)
{
    if (!pu32ChannelCount)
        return E_POINTER;

    if (!maxFrames_) return APOERR_NOT_INITIALIZED;
    *pu32ChannelCount = channels_;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::LockForProcess(
    UINT32 inputCount, APO_CONNECTION_DESCRIPTOR** inputs,
    UINT32 outputCount, APO_CONNECTION_DESCRIPTOR** outputs)
{
    if (!initialized_ || discoveryOnly_) return APOERR_NOT_INITIALIZED;
    if (maxFrames_) return APOERR_APO_LOCKED;
    if (inputCount != 1 || outputCount != 1) return APOERR_NUM_CONNECTIONS_INVALID;
    if (!inputs || !outputs || !*inputs || !*outputs) return E_POINTER;
    const auto& in = **inputs;
    const auto& out = **outputs;
    if (in.u32Signature != APO_CONNECTION_DESCRIPTOR_SIGNATURE ||
        out.u32Signature != APO_CONNECTION_DESCRIPTOR_SIGNATURE) return E_INVALIDARG;
    if (!in.u32MaxFrameCount || out.u32MaxFrameCount < in.u32MaxFrameCount)
        return APOERR_INVALID_OUTPUT_MAXFRAMECOUNT;
    LinearAudioFormat a{}, b{};
    if (!describe(in.pFormat, a) || !describe(out.pFormat, b) || !(a == b))
        return APOERR_INVALID_CONNECTION_FORMAT;
    if (in.pBuffer && out.pBuffer && in.pBuffer != out.pBuffer)
    {
        const auto distance = in.pBuffer < out.pBuffer ? out.pBuffer - in.pBuffer : in.pBuffer - out.pBuffer;
        if (distance < size_t(in.u32MaxFrameCount) * a.stride) return APOERR_BUFFERS_OVERLAP;
    }
    channels_ = a.channels;
    bytesPerFrame_ = a.stride;
    maxFrames_ = in.u32MaxFrameCount;
#ifdef INLINEEQ_APO_C1
    observation_.Lock(a);
#endif
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::UnlockForProcess()
{
    if (!maxFrames_) return APOERR_ALREADY_UNLOCKED;
#ifdef INLINEEQ_APO_C1
    observation_.Unlock();
#endif
    maxFrames_ = bytesPerFrame_ = channels_ = 0;
    return S_OK;
}

// IAudioProcessingObjectRT: no allocation, locks, logging or format queries.

void STDMETHODCALLTYPE NeutralPassThroughApo::APOProcess(
    UINT32 u32NumInputConnections,
    APO_CONNECTION_PROPERTY** ppInputConnections,
    UINT32 u32NumOutputConnections,
    APO_CONNECTION_PROPERTY** ppOutputConnections)
{
#ifdef INLINEEQ_APO_C1
    if (maxFrames_) observation_.Called();
#endif
    if (u32NumOutputConnections != 1 || !ppOutputConnections || !*ppOutputConnections) return;
    auto& out = **ppOutputConnections;
    const auto* in = u32NumInputConnections == 1 && ppInputConnections ? *ppInputConnections : nullptr;
    // Cache these first: the two connection properties may themselves alias.
    const auto flags = in ? in->u32BufferFlags : BUFFER_INVALID;
    const UINT32 frames = in ? in->u32ValidFrameCount : 0;
    out.u32BufferFlags = BUFFER_INVALID;
    out.u32ValidFrameCount = 0;
    if (!maxFrames_ || frames > maxFrames_ ||
        (flags != BUFFER_VALID && flags != BUFFER_SILENT)) return;

    // BUFFER_SILENT denotes logical silence; its samples need not be initialized.
    if (flags == BUFFER_VALID && frames)
    {
        if (!in->pBuffer || !out.pBuffer) return;
        if (in->pBuffer != out.pBuffer)
            std::memmove(reinterpret_cast<void*>(out.pBuffer), reinterpret_cast<const void*>(in->pBuffer),
                         size_t(frames) * bytesPerFrame_);
    }
    out.u32ValidFrameCount = frames;
    out.u32BufferFlags = flags;
#ifdef INLINEEQ_APO_C1
    observation_.Completed(out);
#endif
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
            g_objectCount.fetch_add(1, std::memory_order_relaxed);
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject)
        {
            if (!ppvObject)
                return E_POINTER;

            *ppvObject = nullptr;

            if (riid == __uuidof(IUnknown) || riid == __uuidof(IClassFactory))
            {
                *ppvObject = static_cast<IClassFactory*>(this);
                AddRef();
                return S_OK;
            }

            return E_NOINTERFACE;
        }

        ULONG STDMETHODCALLTYPE AddRef()
        {
            return static_cast<ULONG>(
                refs_.fetch_add(1, std::memory_order_relaxed) + 1);
        }

        ULONG STDMETHODCALLTYPE Release()
        {
            const ULONG remaining = static_cast<ULONG>(
                refs_.fetch_sub(1, std::memory_order_acq_rel) - 1);

            if (remaining == 0)
                delete this;

            return remaining;
        }

        HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppvObject)
        {
            return NeutralPassThroughApo::Create(pUnkOuter, riid, ppvObject);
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
        std::atomic<ULONG> refs_{1};
        ~NeutralApoClassFactory() { g_objectCount.fetch_sub(1, std::memory_order_relaxed); }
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

    // Drop the constructor's reference, independently of other factories/LockServer.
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

    // Remove any previous registration of this object key so the key holds
    // exactly what RegisterAPO writes. The earlier hand-written pair
    // ((Default) + FriendlyName) lacked the interface list and connection
    // limits the engine reads from this key.
    RegDeleteTreeW(HKEY_CLASSES_ROOT, objectKey.c_str());

    // The Equalizer APO way (EqualizerAPO/DllMain.cpp): RegisterAPO -
    // declared extern in audioenginebaseapo.h, implemented in the SDK's
    // audiobaseprocessingobject.lib - writes the canonical value set under
    // HKCR\AudioEngine\AudioProcessingObjects\{CLSID}: FriendlyName,
    // Copyright, MajorVersion, MinorVersion, Flags, MinInputConnections,
    // MaxInputConnections, MinOutputConnections, MaxOutputConnections,
    // MaxInstances, NumAPOInterfaces, APOInterface0.
    const HRESULT hrReg = RegisterAPO(&g_neutralApoRegProperties.m_Properties);
    if (FAILED(hrReg))
        return hrReg;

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
        (std::wstring(L"CLSID\\") + clsid).c_str());

    // Equalizer APO's DllUnregisterServer removes the AudioProcessingObjects
    // key through UnregisterAPO rather than by hand.
    return UnregisterAPO(CLSID_InlineEqNeutralApo);
}

} // namespace InlineEqApo