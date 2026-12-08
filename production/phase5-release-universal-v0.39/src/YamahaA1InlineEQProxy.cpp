// InlineEQ ASIO Phase 2 v0.5 - portable preset schema/version contract
//
// The validated Phase-1 realtime callback, immutable parameter banks and
// telemetry remain unchanged. This step separates portable schema validity
// from runtime capability validation. Schema 1 can describe any stereo output
// pair and variable filter count; the current runtime still fail-closes to the
// validated [0,1] / 10-filter / 96 kHz / Int32 state.
//
// Milestone purpose:
//   Prove that a minimal in-process ASIO shim between Potato A1 and the real
//   Yamaha Steinberg USB ASIO driver remains artifact-free at 96 kHz / 64 samples.
//
// This v0.3 build keeps the same zero-FIFO ASIO shim, then applies the exact
// DT770 L/R correction in-place after Potato fills the Yamaha output buffer and
// before the backend callback returns. Coefficients and state are double
// precision; v0.36 adapts the selected ASIO PCM boundary explicitly. Phase 2 v0.9
// adds a non-realtime control worker for preset preparation/publication; no
// audio FIFO or realtime logging is introduced.

#include "YamahaA1InlineEQProxy.h"
#include "BypassState.h"
#include "HeadroomAnalysis.h"
#include "LivePresetValidation.h"
#include "OutputPairRouting.h"
#include "RuntimeStatusMath.h"
#include "BackendSelection.h"
#include "PresetLoader.h"
#include "PresetPersistence.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <cwchar>
#include <new>
#include <malloc.h>
#include <string>
#include <mutex>
#include <utility>

#include <objbase.h>
#include <immintrin.h>

const CLSID CLSID_YamahaA1InlineEQProxy = {
    0x2cf1e84c, 0x3ac5, 0x4a4d,
    {0x9b, 0x9f, 0x7c, 0x39, 0xda, 0x21, 0xe8, 0x01}
};

namespace
{
std::atomic<long> g_objectCount{0};
std::atomic<long> g_serverLocks{0};
std::atomic<YamahaA1InlineEQProxy*> g_activeProxy{nullptr};
HMODULE g_module = nullptr;

constexpr wchar_t kAsioRegistryName[] = L"InlineEQ ASIO";
constexpr wchar_t kLegacyAsioRegistryName[] = L"InlineEQ ASIO Phase1";
constexpr wchar_t kDescription[] = L"InlineEQ ASIO";

void appendLog(const char* fmt, ...)
{
    char tempPath[MAX_PATH]{};
    if (!GetTempPathA(MAX_PATH, tempPath))
        return;

    std::string path = std::string(tempPath) + "InlineEQ_ASIO_v1_0_1.log";
    HANDLE h = CreateFileA(path.c_str(), FILE_APPEND_DATA,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;

    char line[1200]{};
    const int prefix = std::snprintf(
        line, sizeof(line), "[%llu][tid=%lu] ",
        static_cast<unsigned long long>(GetTickCount64()),
        static_cast<unsigned long>(GetCurrentThreadId()));

    if (prefix < 0 || prefix >= static_cast<int>(sizeof(line)))
    {
        CloseHandle(h);
        return;
    }

    va_list args;
    va_start(args, fmt);
    int body = std::vsnprintf(
        line + prefix, sizeof(line) - static_cast<size_t>(prefix), fmt, args);
    va_end(args);

    if (body < 0)
        body = 0;

    size_t used = static_cast<size_t>(prefix) + static_cast<size_t>(body);
    if (used > sizeof(line) - 3)
        used = sizeof(line) - 3;

    line[used++] = '\r';
    line[used++] = '\n';

    DWORD written = 0;
    WriteFile(h, line, static_cast<DWORD>(used), &written, nullptr);
    CloseHandle(h);
}

std::wstring clsidString(REFCLSID clsid)
{
    wchar_t text[64]{};
    if (StringFromGUID2(clsid, text,
                        static_cast<int>(sizeof(text) / sizeof(text[0]))) <= 0)
    {
        return {};
    }
    return text;
}

bool setStringValue(HKEY root, const std::wstring& subKey,
                    const wchar_t* valueName, const std::wstring& value)
{
    HKEY key = nullptr;
    DWORD disposition = 0;
    const LONG rc = RegCreateKeyExW(
        root, subKey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
        KEY_WRITE, nullptr, &key, &disposition);

    if (rc != ERROR_SUCCESS)
        return false;

    const DWORD bytes =
        static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));

    const LONG setRc = RegSetValueExW(
        key, valueName, 0, REG_SZ,
        reinterpret_cast<const BYTE*>(value.c_str()), bytes);

    RegCloseKey(key);
    return setRc == ERROR_SUCCESS;
}

bool deleteRegistryTreeAllowMissing(
    HKEY root,
    const std::wstring& subKey)
{
    const LONG rc =
        RegDeleteTreeW(
            root,
            subKey.c_str());

    return
        rc == ERROR_SUCCESS ||
        rc == ERROR_FILE_NOT_FOUND;
}

HRESULT registerDriver()
{
    wchar_t modulePath[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(g_module, modulePath, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return E_FAIL;

    const std::wstring clsid = clsidString(CLSID_YamahaA1InlineEQProxy);
    if (clsid.empty())
        return E_FAIL;

    const std::wstring clsidBase = L"CLSID\\" + clsid;
    const std::wstring inproc = clsidBase + L"\\InprocServer32";
    const std::wstring asioKey =
        L"SOFTWARE\\ASIO\\" + std::wstring(kAsioRegistryName);

    if (!setStringValue(HKEY_CLASSES_ROOT, clsidBase, nullptr, kDescription) ||
        !setStringValue(HKEY_CLASSES_ROOT, inproc, nullptr, modulePath) ||
        !setStringValue(HKEY_CLASSES_ROOT, inproc, L"ThreadingModel", L"Apartment") ||
        !setStringValue(HKEY_LOCAL_MACHINE, asioKey, L"CLSID", clsid) ||
        !setStringValue(HKEY_LOCAL_MACHINE, asioKey, L"Description", kDescription))
    {
        return E_FAIL;
    }

    // Migrate the public ASIO identity only after the canonical registration
    // has been written successfully. This prevents a failed registration from
    // deleting the last known host-visible entry.
    const std::wstring legacyAsioKey =
        L"SOFTWARE\\ASIO\\" + std::wstring(kLegacyAsioRegistryName);

    if (!deleteRegistryTreeAllowMissing(
            HKEY_LOCAL_MACHINE,
            legacyAsioKey))
    {
        return E_FAIL;
    }

    return S_OK;
}

HRESULT unregisterDriver()
{
    const std::wstring clsid = clsidString(CLSID_YamahaA1InlineEQProxy);
    if (!clsid.empty())
    {
        const std::wstring clsidBase = L"CLSID\\" + clsid;
        if (!deleteRegistryTreeAllowMissing(
                HKEY_CLASSES_ROOT,
                clsidBase))
        {
            return E_FAIL;
        }
    }

    const std::wstring asioKey =
        L"SOFTWARE\\ASIO\\" + std::wstring(kAsioRegistryName);

    if (!deleteRegistryTreeAllowMissing(
            HKEY_LOCAL_MACHINE,
            asioKey))
    {
        return E_FAIL;
    }

    const std::wstring legacyAsioKey =
        L"SOFTWARE\\ASIO\\" + std::wstring(kLegacyAsioRegistryName);

    if (!deleteRegistryTreeAllowMissing(
            HKEY_LOCAL_MACHINE,
            legacyAsioKey))
    {
        return E_FAIL;
    }

    return S_OK;
}

class ProxyClassFactory final : public IClassFactory
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(
        REFIID riid, void** ppvObject) override
    {
        if (!ppvObject)
            return E_POINTER;

        *ppvObject = nullptr;

        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, IID_IClassFactory))
        {
            *ppvObject = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }

        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return ++refCount_;
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG value = --refCount_;
        if (value == 0)
            delete this;
        return value;
    }

    HRESULT STDMETHODCALLTYPE CreateInstance(
        IUnknown* outer, REFIID riid, void** ppvObject) override
    {
        if (!ppvObject)
            return E_POINTER;

        *ppvObject = nullptr;

        if (outer)
            return CLASS_E_NOAGGREGATION;

        auto* driver = new (std::nothrow) YamahaA1InlineEQProxy();
        if (!driver)
            return E_OUTOFMEMORY;

        const HRESULT hr = driver->QueryInterface(riid, ppvObject);
        driver->Release();
        return hr;
    }

    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override
    {
        if (lock)
            ++g_serverLocks;
        else
            --g_serverLocks;

        return S_OK;
    }

private:
    std::atomic<ULONG> refCount_{1};
};

} // namespace

extern "C" BOOL WINAPI DllMain(
    HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}

extern "C" HRESULT __stdcall DllGetClassObject(
    REFCLSID rclsid, REFIID riid, void** ppv)
{
    if (!ppv)
        return E_POINTER;

    *ppv = nullptr;

    if (!IsEqualCLSID(rclsid, CLSID_YamahaA1InlineEQProxy))
        return CLASS_E_CLASSNOTAVAILABLE;

    auto* factory = new (std::nothrow) ProxyClassFactory();
    if (!factory)
        return E_OUTOFMEMORY;

    const HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}

extern "C" HRESULT __stdcall DllCanUnloadNow()
{
    return (g_objectCount.load() == 0 &&
            g_serverLocks.load() == 0)
               ? S_OK
               : S_FALSE;
}

extern "C" HRESULT __stdcall DllRegisterServer()
{
    // Public v1.0.1 binary: registration requires the reviewed installer
    // controlled substitution procedure and cannot happen via regsvr32.
    return E_ACCESSDENIED;
}

extern "C" HRESULT __stdcall DllUnregisterServer()
{
    return E_ACCESSDENIED;
}

YamahaA1InlineEQProxy::YamahaA1InlineEQProxy()
{
    ++g_objectCount;
    initializeEqControl();
    std::strcpy(errorMessage_, "No error");

    backendCallbacks_.bufferSwitch =
        &YamahaA1InlineEQProxy::BackendBufferSwitch;
    backendCallbacks_.sampleRateDidChange =
        &YamahaA1InlineEQProxy::BackendSampleRateDidChange;
    backendCallbacks_.asioMessage =
        &YamahaA1InlineEQProxy::BackendAsioMessage;
    backendCallbacks_.bufferSwitchTimeInfo =
        &YamahaA1InlineEQProxy::BackendBufferSwitchTimeInfo;

    appendLog("constructor this=%p", this);
}

YamahaA1InlineEQProxy::~YamahaA1InlineEQProxy()
{
    appendLog("destructor this=%p", this);

    // Backend teardown joins all non-realtime control workers before the
    // shared bypass mapping they may read is unmapped.
    closeBackend();
    closeEqControl();

    --g_objectCount;
}

HRESULT STDMETHODCALLTYPE YamahaA1InlineEQProxy::QueryInterface(
    REFIID riid, void** ppvObject)
{
    if (!ppvObject)
        return E_POINTER;

    *ppvObject = nullptr;

    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, CLSID_YamahaA1InlineEQProxy))
    {
        *ppvObject = static_cast<IASIO*>(this);
        AddRef();
        return S_OK;
    }

    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE YamahaA1InlineEQProxy::AddRef()
{
    return ++refCount_;
}

ULONG STDMETHODCALLTYPE YamahaA1InlineEQProxy::Release()
{
    const ULONG value = --refCount_;
    if (value == 0)
        delete this;
    return value;
}

void YamahaA1InlineEQProxy::setError(const char* message)
{
    if (!message)
        message = "Unknown error";

    strncpy_s(errorMessage_, message, _TRUNCATE);
}

LRESULT CALLBACK
YamahaA1InlineEQProxy::BackendPanelWindowProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* create =
            reinterpret_cast<CREATESTRUCTW*>(
                lParam);

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(
                create->lpCreateParams));
    }

    auto* proxy =
        reinterpret_cast<YamahaA1InlineEQProxy*>(
            GetWindowLongPtrW(
                window,
                GWLP_USERDATA));

    if (proxy &&
        message ==
            InlineEqBackendPanelControl::messageId())
    {
        return proxy->handleBackendPanelRequest(
            static_cast<LONG>(
                wParam));
    }

    if (message == WM_CLOSE)
    {
        DestroyWindow(
            window);
        return 0;
    }

    return DefWindowProcW(
        window,
        message,
        wParam,
        lParam);
}

bool YamahaA1InlineEQProxy::startBackendPanelControl()
{
    using namespace InlineEqBackendPanelControl;

    stopBackendPanelControl();

    if (!backend_)
        return false;

    backendPanelMapping_ =
        CreateFileMappingW(
            INVALID_HANDLE_VALUE,
            nullptr,
            PAGE_READWRITE,
            0,
            static_cast<DWORD>(
                sizeof(ControlBlock)),
            kMappingName);

    if (!backendPanelMapping_ ||
        GetLastError() ==
            ERROR_ALREADY_EXISTS)
    {
        const DWORD error =
            GetLastError();

        if (backendPanelMapping_)
        {
            CloseHandle(
                backendPanelMapping_);
            backendPanelMapping_ =
                nullptr;
        }

        appendLog(
            "backend panel control mapping unavailable error=%lu",
            error);
        return false;
    }

    backendPanelControl_ =
        static_cast<ControlBlock*>(
            MapViewOfFile(
                backendPanelMapping_,
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(ControlBlock)));

    if (!backendPanelControl_)
    {
        appendLog(
            "backend panel control map view failed error=%lu",
            GetLastError());
        stopBackendPanelControl();
        return false;
    }

    backendPanelAcceptedEvent_ =
        CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            kAcceptedEventName);
    backendPanelCompletedEvent_ =
        CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            kCompletedEventName);

    if (!backendPanelAcceptedEvent_ ||
        !backendPanelCompletedEvent_)
    {
        appendLog(
            "backend panel control events failed error=%lu",
            GetLastError());
        stopBackendPanelControl();
        return false;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize =
        sizeof(windowClass);
    windowClass.lpfnWndProc =
        &YamahaA1InlineEQProxy::BackendPanelWindowProc;
    windowClass.hInstance =
        g_module;
    windowClass.lpszClassName =
        kWindowClassName;

    if (!RegisterClassExW(
            &windowClass) &&
        GetLastError() !=
            ERROR_CLASS_ALREADY_EXISTS)
    {
        appendLog(
            "backend panel dispatch class registration failed error=%lu",
            GetLastError());
        stopBackendPanelControl();
        return false;
    }

    backendPanelDispatchWindow_ =
        CreateWindowExW(
            0,
            kWindowClassName,
            L"",
            0,
            0,
            0,
            0,
            0,
            HWND_MESSAGE,
            nullptr,
            g_module,
            this);

    if (!backendPanelDispatchWindow_)
    {
        appendLog(
            "backend panel dispatch window creation failed error=%lu",
            GetLastError());
        stopBackendPanelControl();
        return false;
    }

    backendPanelDispatchThreadId_ =
        GetCurrentThreadId();

    ZeroMemory(
        backendPanelControl_,
        sizeof(ControlBlock));

    backendPanelControl_->magic =
        kMagic;
    backendPanelControl_->version =
        kVersion;
    backendPanelControl_->dispatcherHwnd =
        static_cast<std::uint64_t>(
            reinterpret_cast<std::uintptr_t>(
                backendPanelDispatchWindow_));
    backendPanelControl_->dispatcherThreadId =
        backendPanelDispatchThreadId_;

    const std::wstring backendClsid =
        clsidString(
            backendClsid_);

    wcsncpy_s(
        backendPanelControl_->backendClsid,
        kClsidChars,
        backendClsid.c_str(),
        _TRUNCATE);

    wcsncpy_s(
        backendPanelControl_->responseMessage,
        kMessageChars,
        L"Live backend hardware-panel control ready.",
        _TRUNCATE);

    appendLog(
        "backend panel live control ready hwnd=%p tid=%lu backend=%ls",
        backendPanelDispatchWindow_,
        static_cast<unsigned long>(
            backendPanelDispatchThreadId_),
        backendClsid.c_str());

    return true;
}

void YamahaA1InlineEQProxy::stopBackendPanelControl()
{
    if (backendPanelDispatchWindow_)
    {
        if (GetCurrentThreadId() ==
            backendPanelDispatchThreadId_)
        {
            DestroyWindow(
                backendPanelDispatchWindow_);
        }
        else
        {
            DWORD_PTR result = 0;
            SendMessageTimeoutW(
                backendPanelDispatchWindow_,
                WM_CLOSE,
                0,
                0,
                SMTO_ABORTIFHUNG |
                    SMTO_BLOCK,
                2000,
                &result);
        }

        backendPanelDispatchWindow_ =
            nullptr;
    }

    backendPanelDispatchThreadId_ = 0;

    if (backendPanelControl_)
    {
        backendPanelControl_->dispatcherHwnd = 0;
        UnmapViewOfFile(
            backendPanelControl_);
        backendPanelControl_ =
            nullptr;
    }

    if (backendPanelCompletedEvent_)
    {
        CloseHandle(
            backendPanelCompletedEvent_);
        backendPanelCompletedEvent_ =
            nullptr;
    }

    if (backendPanelAcceptedEvent_)
    {
        CloseHandle(
            backendPanelAcceptedEvent_);
        backendPanelAcceptedEvent_ =
            nullptr;
    }

    if (backendPanelMapping_)
    {
        CloseHandle(
            backendPanelMapping_);
        backendPanelMapping_ =
            nullptr;
    }
}

LRESULT YamahaA1InlineEQProxy::handleBackendPanelRequest(
    LONG requestSequence)
{
    using namespace InlineEqBackendPanelControl;

    if (!backendPanelControl_ ||
        !backend_ ||
        requestSequence <= 0)
    {
        return 0;
    }

    if (InterlockedCompareExchange(
            &backendPanelControl_->inProgress,
            1,
            0) != 0)
    {
        wcsncpy_s(
            backendPanelControl_->responseMessage,
            kMessageChars,
            L"Live backend hardware panel is already processing a request.",
            _TRUNCATE);

        InterlockedExchange(
            &backendPanelControl_->result,
            static_cast<LONG>(
                Result::Busy));
        InterlockedExchange(
            &backendPanelControl_->acceptedSequence,
            requestSequence);
        InterlockedExchange(
            &backendPanelControl_->completedSequence,
            requestSequence);

        SetEvent(
            backendPanelAcceptedEvent_);
        SetEvent(
            backendPanelCompletedEvent_);
        return 0;
    }

    ResetEvent(
        backendPanelCompletedEvent_);

    wcsncpy_s(
        backendPanelControl_->responseMessage,
        kMessageChars,
        L"Live backend hardware-panel request accepted.",
        _TRUNCATE);

    InterlockedExchange(
        &backendPanelControl_->result,
        static_cast<LONG>(
            Result::Accepted));
    InterlockedExchange(
        &backendPanelControl_->acceptedSequence,
        requestSequence);

    SetEvent(
        backendPanelAcceptedEvent_);

    appendLog(
        "backend panel live request begin sequence=%ld tid=%lu streamActive=%d",
        requestSequence,
        static_cast<unsigned long>(
            GetCurrentThreadId()),
        started_ ? 1 : 0);

    const ASIOError rc =
        backend_->controlPanel();

    InterlockedExchange(
        &backendPanelControl_->asioResult,
        static_cast<LONG>(
            rc));

    if (rc == ASE_NotPresent)
    {
        wcsncpy_s(
            backendPanelControl_->responseMessage,
            kMessageChars,
            L"The active ASIO backend reports that no hardware panel is available.",
            _TRUNCATE);

        InterlockedExchange(
            &backendPanelControl_->result,
            static_cast<LONG>(
                Result::Failed));
    }
    else
    {
        wcsncpy_s(
            backendPanelControl_->responseMessage,
            kMessageChars,
            L"Live backend hardware-panel call completed.",
            _TRUNCATE);

        InterlockedExchange(
            &backendPanelControl_->result,
            static_cast<LONG>(
                Result::Completed));
    }

    InterlockedExchange(
        &backendPanelControl_->completedSequence,
        requestSequence);
    InterlockedExchange(
        &backendPanelControl_->inProgress,
        0);

    SetEvent(
        backendPanelCompletedEvent_);

    appendLog(
        "backend panel live request end sequence=%ld rc=%ld",
        requestSequence,
        static_cast<long>(
            rc));

    return 0;
}

bool YamahaA1InlineEQProxy::openBackend(void* sysHandle)
{
    closeBackend();

    std::string backendGuardError;
    if (!backendInstanceGuard_.tryAcquire(
            backendGuardError))
    {
        setError(
            backendGuardError.c_str());
        appendLog(
            "backend ownership guard rejected open error=%s",
            backendGuardError.c_str());
        return false;
    }

    const HRESULT coRc =
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    if (coRc == S_OK || coRc == S_FALSE)
        comInitializedHere_ = true;
    else if (coRc != RPC_E_CHANGED_MODE)
    {
        setError("CoInitializeEx failed");
        appendLog("CoInitializeEx failed hr=0x%08lX",
                  static_cast<unsigned long>(coRc));
        return false;
    }

    InlineEqBackend::BackendSelection selection;
    std::string selectionError;
    if (!InlineEqBackend::resolveConfiguredBackend(
            CLSID_YamahaA1InlineEQProxy, selection, selectionError))
    {
        setError(selectionError.c_str());
        appendLog("backend selection failed error=%s", selectionError.c_str());
        closeBackend();
        return false;
    }

    backendClsid_ = selection.clsid;

    const HRESULT createRc = CoCreateInstance(
        backendClsid_, nullptr, CLSCTX_INPROC_SERVER,
        backendClsid_, reinterpret_cast<void**>(&backend_));

    if (createRc != S_OK || !backend_)
    {
        setError("Could not instantiate configured ASIO backend");
        appendLog(
            "CoCreateInstance backend failed hr=0x%08lX key=%ls configuredName=%ls",
            static_cast<unsigned long>(createRc),
            selection.registryKey.c_str(),
            selection.configuredName.c_str());
        closeBackend();
        return false;
    }

    if (backend_->init(sysHandle) != ASIOTrue)
    {
        char backendError[256]{};
        backend_->getErrorMessage(backendError);
        setError(
            backendError[0] ? backendError :
                              "Configured ASIO backend init failed");
        appendLog(
            "backend init failed key=%ls configuredName=%ls error=%s",
            selection.registryKey.c_str(),
            selection.configuredName.c_str(),
            errorMessage_);
        closeBackend();
        return false;
    }

    backendInitialized_ = true;

    char backendName[128]{};
    backend_->getDriverName(backendName);

    ASIOSampleRate sr = 0.0;
    const ASIOError srRc = backend_->getSampleRate(&sr);

    long minSize = 0;
    long maxSize = 0;
    long preferred = 0;
    long granularity = 0;
    const ASIOError bufRc = backend_->getBufferSize(
        &minSize, &maxSize, &preferred, &granularity);

    long inputs = 0;
    long outputs = 0;
    const ASIOError channelRc =
        backend_->getChannels(&inputs, &outputs);

    {
        std::lock_guard<std::mutex> guard(runtimeStatusMetadataMutex_);
        runtimeStatusMetadata_.backendConfiguredName =
            selection.configuredName;
        runtimeStatusMetadata_.backendRegistryKey =
            selection.registryKey;
        runtimeStatusMetadata_.backendDescription =
            selection.description;
        runtimeStatusMetadata_.backendClsidText =
            clsidString(selection.clsid);
        runtimeStatusMetadata_.sampleRate =
            (srRc == ASE_OK || srRc == ASE_SUCCESS)
                ? static_cast<double>(sr)
                : 0.0;
    }

    appendLog(
        "backend opened key=%ls configuredName=%ls description=%ls name=%s version=%ld "
        "srRc=%ld sr=%.6f bufRc=%ld min=%ld max=%ld pref=%ld gran=%ld "
        "channelsRc=%ld in=%ld out=%ld",
        selection.registryKey.c_str(),
        selection.configuredName.c_str(),
        selection.description.c_str(),
        backendName,
        backend_->getDriverVersion(),
        static_cast<long>(srRc),
        static_cast<double>(sr),
        static_cast<long>(bufRc),
        minSize, maxSize, preferred, granularity,
        static_cast<long>(channelRc),
        inputs, outputs);

    if (!startBackendPanelControl())
    {
        appendLog(
            "backend panel live control unavailable; audio path remains available");
    }

    setError("No error");
    return true;
}

void YamahaA1InlineEQProxy::closeBackend()
{
    stopRuntimeStatusControl();
    stopLivePresetControl();
    stopBackendPanelControl();

    if (started_)
        stop();

    if (buffersCreated_)
        disposeBuffers();

    if (backend_)
    {
        backend_->Release();
        backend_ = nullptr;
    }

    backendInitialized_ = false;

    if (comInitializedHere_)
    {
        CoUninitialize();
        comInitializedHere_ = false;
    }

    {
        std::lock_guard<std::mutex> guard(runtimeStatusMetadataMutex_);
        runtimeStatusMetadata_ = RuntimeStatusMetadata{};
    }

    backendInstanceGuard_.release();
}

ASIOBool YamahaA1InlineEQProxy::init(void* sysHandle)
{
    appendLog("init this=%p sysHandle=%p", this, sysHandle);

    preset_ = InlineEqPreset::PresetDefinition{};
    presetLoaded_ = false;

    std::string presetError;
    std::wstring currentPresetPath;

    const auto currentPresetResult =
        InlineEqPresetPersistence::loadCurrentPreset(
            preset_,
            currentPresetPath,
            presetError);

    if (currentPresetResult ==
            InlineEqPresetPersistence::LoadResult::Loaded &&
        preset_.filters.size() <=
            kMaxEqBandCount)
    {
        presetLoaded_ = true;
        appendLog(
            "startup preset source=current path=%ls filters=%zu",
            currentPresetPath.c_str(),
            preset_.filters.size());
    }
    else
    {
        if (currentPresetResult ==
            InlineEqPresetPersistence::LoadResult::Invalid)
        {
            appendLog(
                "current preset invalid path=%ls error=%s fallback=neutral",
                currentPresetPath.c_str(),
                presetError.c_str());
        }
        else if (currentPresetResult ==
                     InlineEqPresetPersistence::LoadResult::Loaded)
        {
            appendLog(
                "current preset exceeds filter capacity path=%ls filters=%zu maximum=%zu fallback=neutral",
                currentPresetPath.c_str(),
                preset_.filters.size(),
                kMaxEqBandCount);
        }

        presetError.clear();

        if (!InlineEqPreset::loadPresetNextToModule(
                g_module,
                L"presets\\InlineEQ-Neutral.json",
                preset_,
                presetError))
        {
            setError(presetError.c_str());
            appendLog(
                "neutral preset load failed error=%s",
                presetError.c_str());
            return ASIOFalse;
        }

        presetLoaded_ = true;
        appendLog(
            "startup preset source=neutral");
    }

    appendLog(
        "preset loaded schema=%d name=%s preampDb=%.6f filters=%zu "
        "sourceFnv1a64=%016llX path=%ls",
        preset_.schema,
        preset_.name.c_str(),
        preset_.preampDb,
        preset_.filters.size(),
        static_cast<unsigned long long>(preset_.sourceFnv1a64),
        preset_.sourcePath.c_str());

    return openBackend(sysHandle) ? ASIOTrue : ASIOFalse;
}

void YamahaA1InlineEQProxy::getDriverName(char* name)
{
    if (name)
        std::strcpy(name, "InlineEQ ASIO");
}

long YamahaA1InlineEQProxy::getDriverVersion()
{
    return backend_ ? backend_->getDriverVersion() : 0x00000100L;
}

void YamahaA1InlineEQProxy::getErrorMessage(char* string)
{
    if (!string)
        return;

    if (backend_ && std::strcmp(errorMessage_, "No error") == 0)
    {
        char backendError[256]{};
        backend_->getErrorMessage(backendError);
        if (backendError[0])
        {
            strncpy_s(string, 124, backendError, _TRUNCATE);
            return;
        }
    }

    strncpy_s(string, 124, errorMessage_, _TRUNCATE);
}

ASIOError YamahaA1InlineEQProxy::start()
{
    if (!backend_)
        return ASE_NotPresent;

    resetCallbackTelemetry();

    if (buffersCreated_ &&
        eqReady_ &&
        !prepareInitialOutputBuffer())
    {
        setError(
            "InlineEQ callback bridge could not prepare initial output buffer");
        return ASE_HWMalfunction;
    }

    const ASIOError rc =
        backend_->start();

    started_ =
        (rc == ASE_OK ||
         rc == ASE_SUCCESS);

    {
        std::lock_guard<std::mutex> guard(
            runtimeStatusMetadataMutex_);
        runtimeStatusMetadata_.streamActive =
            started_;
    }

    appendLog(
        "start rc=%ld bridgeFaultCode=%u bridgeFaultCount=%llu",
        static_cast<long>(rc),
        static_cast<unsigned>(
            callbackCompletionState_.faultCode()),
        static_cast<unsigned long long>(
            callbackCompletionState_.faultCount()));

    return rc;
}

ASIOError YamahaA1InlineEQProxy::stop()
{
    if (!backend_)
        return ASE_NotPresent;

    const ASIOError rc = backend_->stop();
    started_ = false;

    {
        std::lock_guard<std::mutex> guard(runtimeStatusMetadataMutex_);
        runtimeStatusMetadata_.streamActive = false;
    }

    // backend_->stop() has returned, so realtime callback activity has ended.
    // It is now safe to format and write the aggregate telemetry summary.
    logCallbackTelemetry();
    appendLog(
        "stop rc=%ld bridgeFaultCode=%u bridgeFaultCount=%llu",
        static_cast<long>(rc),
        static_cast<unsigned>(
            callbackCompletionState_.faultCode()),
        static_cast<unsigned long long>(
            callbackCompletionState_.faultCount()));
    return rc;
}

ASIOError YamahaA1InlineEQProxy::getChannels(
    long* numInputChannels, long* numOutputChannels)
{
    return backend_
        ? backend_->getChannels(numInputChannels, numOutputChannels)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::getLatencies(
    long* inputLatency, long* outputLatency)
{
    return backend_
        ? backend_->getLatencies(inputLatency, outputLatency)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::getBufferSize(
    long* minSize, long* maxSize,
    long* preferredSize, long* granularity)
{
    return backend_
        ? backend_->getBufferSize(
              minSize, maxSize, preferredSize, granularity)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::canSampleRate(
    ASIOSampleRate sampleRate)
{
    if (!backend_)
        return ASE_NotPresent;

    if (!InlineEqStreamConfig::isUsableSampleRate(
            static_cast<double>(
                sampleRate)))
    {
        return ASE_NoClock;
    }

    // Capability is backend-driven. InlineEQ does not impose a rate whitelist.
    return backend_->canSampleRate(
        sampleRate);
}

ASIOError YamahaA1InlineEQProxy::getSampleRate(
    ASIOSampleRate* sampleRate)
{
    return backend_
        ? backend_->getSampleRate(sampleRate)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::setSampleRate(
    ASIOSampleRate sampleRate)
{
    if (!backend_)
        return ASE_NotPresent;

    if (!InlineEqStreamConfig::isUsableSampleRate(
            static_cast<double>(
                sampleRate)))
    {
        return ASE_NoClock;
    }

    const ASIOError rc =
        backend_->setSampleRate(
            sampleRate);

    if (rc == ASE_OK ||
        rc == ASE_SUCCESS)
    {
        // A successful changed-rate request makes the currently prepared
        // coefficient bank stale. A same-rate request leaves the gate valid.
        // createBuffers() is the non-realtime boundary that republishes
        // coefficients/headroom/telemetry at a genuinely new backend rate.
        sampleRateGate_.observeSampleRateDidChange(
            static_cast<double>(
                sampleRate));
    }

    return rc;
}

ASIOError YamahaA1InlineEQProxy::getClockSources(
    ASIOClockSource* clocks, long* numSources)
{
    return backend_
        ? backend_->getClockSources(clocks, numSources)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::setClockSource(long reference)
{
    return backend_
        ? backend_->setClockSource(reference)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::getSamplePosition(
    ASIOSamples* sPos, ASIOTimeStamp* tStamp)
{
    return backend_
        ? backend_->getSamplePosition(sPos, tStamp)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::getChannelInfo(
    ASIOChannelInfo* info)
{
    return backend_
        ? backend_->getChannelInfo(info)
        : ASE_NotPresent;
}


bool YamahaA1InlineEQProxy::initializeEqControl()
{
    using namespace YamahaInlineEqControl;

    eqControlMapping_ = CreateFileMappingW(
        INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
        0, static_cast<DWORD>(sizeof(ControlBlock)), kMappingName);

    if (!eqControlMapping_)
    {
        appendLog("EQ control mapping create failed error=%lu; defaulting enabled",
                  GetLastError());
        return false;
    }

    const bool created = (GetLastError() != ERROR_ALREADY_EXISTS);

    eqControl_ = static_cast<ControlBlock*>(
        MapViewOfFile(eqControlMapping_, FILE_MAP_ALL_ACCESS, 0, 0,
                      sizeof(ControlBlock)));

    if (!eqControl_)
    {
        appendLog("EQ control mapping view failed error=%lu; defaulting enabled",
                  GetLastError());
        CloseHandle(eqControlMapping_);
        eqControlMapping_ = nullptr;
        return false;
    }

    if (created || eqControl_->magic != kMagic ||
        eqControl_->version != kVersion)
    {
        eqControl_->magic = kMagic;
        eqControl_->version = kVersion;
        InterlockedExchange(&eqControl_->enabled, 1);
        InterlockedExchange(&eqControl_->appliedEnabled, 1);
    }

    lastEqEnabled_ = (eqControl_->enabled != 0);

    appendLog("EQ control ready mapping=Local\\\\YamahaA1InlineEQControl_v1 enabled=%ld",
              eqControl_->enabled);
    return true;
}

void YamahaA1InlineEQProxy::closeEqControl()
{
    if (eqControl_)
    {
        UnmapViewOfFile(eqControl_);
        eqControl_ = nullptr;
    }

    if (eqControlMapping_)
    {
        CloseHandle(eqControlMapping_);
        eqControlMapping_ = nullptr;
    }
}

bool YamahaA1InlineEQProxy::isEqEnabled() const
{
    // One aligned 32-bit read per Yamaha callback. The controller writes this
    // value with InterlockedExchange; no synchronization object or OS call is
    // made from the real-time callback.
    return !eqControl_ || eqControl_->enabled != 0;
}

double YamahaA1InlineEQProxy::processBiquad(
    double sample, const BiquadCoefficients& c, BiquadState& s)
{
    const double result =
        c.b0 * sample + c.b1 * s.x1 + c.b2 * s.x2
        - c.a1 * s.y1 - c.a2 * s.y2;

    s.x2 = s.x1;
    s.x1 = sample;
    s.y2 = s.y1;
    s.y1 = result;
    return result;
}

std::uint64_t YamahaA1InlineEQProxy::computeFilterStateSignature(
    const std::array<BiquadCoefficients, kMaxEqBandCount>& coefficients,
    std::size_t filterCount)
{
    constexpr std::uint64_t kOffset = 14695981039346656037ull;
    constexpr std::uint64_t kPrime = 1099511628211ull;

    std::uint64_t hash = kOffset;

    auto mixDouble = [&](double value)
    {
        std::uint64_t bits = 0;
        static_assert(sizeof(bits) == sizeof(value));
        std::memcpy(&bits, &value, sizeof(bits));

        for (unsigned byteIndex = 0; byteIndex < 8; ++byteIndex)
        {
            const unsigned shift = byteIndex * 8u;
            const std::uint8_t byte =
                static_cast<std::uint8_t>((bits >> shift) & 0xFFu);
            hash ^= byte;
            hash *= kPrime;
        }
    };

    hash ^=
        static_cast<std::uint64_t>(
            filterCount);
    hash *= kPrime;

    for (std::size_t index = 0;
         index < filterCount;
         ++index)
    {
        const BiquadCoefficients& c =
            coefficients[index];

        mixDouble(c.b0);
        mixDouble(c.b1);
        mixDouble(c.b2);
        mixDouble(c.a1);
        mixDouble(c.a2);
    }

    return hash;
}

std::uint64_t YamahaA1InlineEQProxy::computePreviewSignature(
    const InlineEqPreviewControl::PresetPayload& payload)
{
    constexpr std::uint64_t kOffset = 14695981039346656037ull;
    constexpr std::uint64_t kPrime = 1099511628211ull;

    std::uint64_t hash = kOffset;

    auto mixByte = [&](std::uint8_t byte)
    {
        hash ^= byte;
        hash *= kPrime;
    };

    auto mixLong = [&](LONG value)
    {
        const std::uint32_t bits =
            static_cast<std::uint32_t>(value);

        for (unsigned byteIndex = 0; byteIndex < 4; ++byteIndex)
        {
            mixByte(
                static_cast<std::uint8_t>(
                    (bits >> (byteIndex * 8u)) & 0xFFu));
        }
    };

    auto mixDouble = [&](double value)
    {
        std::uint64_t bits = 0;
        static_assert(sizeof(bits) == sizeof(value));
        std::memcpy(&bits, &value, sizeof(bits));

        for (unsigned byteIndex = 0; byteIndex < 8; ++byteIndex)
        {
            mixByte(
                static_cast<std::uint8_t>(
                    (bits >> (byteIndex * 8u)) & 0xFFu));
        }
    };

    mixLong(payload.channel0);
    mixLong(payload.channel1);
    mixLong(payload.filterCount);
    mixDouble(payload.preampDb);

    for (std::size_t index = 0;
         index < static_cast<std::size_t>(
             payload.filterCount);
         ++index)
    {
        const auto& filter =
            payload.filters[index];

        mixLong(filter.type);
        mixDouble(filter.frequencyHz);
        mixDouble(filter.gainDb);
        mixDouble(filter.q);
    }

    return hash;
}

void YamahaA1InlineEQProxy::resetEqState()
{
    for (auto& channel : eqState_)
        for (auto& band : channel)
            band = BiquadState{};
}

bool YamahaA1InlineEQProxy::publishPreparedParameterBank(
    const PreparedParameterBank& prepared,
    unsigned& publishedBankIndex,
    std::uint64_t& publishedGeneration)
{
    // Writers are non-realtime. Serializing them here keeps the two-bank
    // ownership rule explicit without introducing any lock on the callback.
    std::lock_guard<std::mutex> guard(parameterBankPublishMutex_);

    const unsigned active =
        activeParameterBank_.load(std::memory_order_acquire);
    const unsigned inactive = active ^ 1u;

    // A previous callback can still be releasing the inactive bank after an
    // earlier publication. The non-realtime writer may wait briefly; the
    // callback never waits on this mutex or on the writer.
    constexpr unsigned kMaxWaitIterations = 100;
    for (unsigned attempt = 0; attempt < kMaxWaitIterations; ++attempt)
    {
        if (parameterBankReaders_[inactive].load(
                std::memory_order_acquire) == 0u)
        {
            PreparedParameterBank candidate = prepared;
            candidate.generation = nextParameterGeneration_++;

            parameterBanks_[inactive] = candidate;
            activeParameterBank_.store(
                inactive,
                std::memory_order_release);

            publishedBankIndex = inactive;
            publishedGeneration = candidate.generation;
            return true;
        }

        Sleep(1);
    }

    appendLog(
        "parameter bank publish timed out active=%u inactive=%u readers=%u",
        active,
        inactive,
        parameterBankReaders_[inactive].load(std::memory_order_relaxed));
    return false;
}


bool YamahaA1InlineEQProxy::startRuntimeStatusControl()
{
    using namespace InlineEqRuntimeStatus;

    stopRuntimeStatusControl();

    runtimeStatusServerMutex_ =
        CreateMutexW(nullptr, FALSE, kServerMutexName);
    if (!runtimeStatusServerMutex_)
    {
        appendLog(
            "runtime status server mutex creation failed error=%lu",
            GetLastError());
        return false;
    }

    const DWORD serverWait =
        WaitForSingleObject(runtimeStatusServerMutex_, 0);
    if (serverWait != WAIT_OBJECT_0 &&
        serverWait != WAIT_ABANDONED)
    {
        appendLog("runtime status server already active");
        stopRuntimeStatusControl();
        return false;
    }

    runtimeStatusMapping_ = CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        0,
        static_cast<DWORD>(sizeof(ControlBlock)),
        kMappingName);

    runtimeStatusRequestEvent_ =
        CreateEventW(nullptr, FALSE, FALSE, kRequestEventName);
    runtimeStatusResponseEvent_ =
        CreateEventW(nullptr, FALSE, FALSE, kResponseEventName);
    runtimeStatusStopEvent_ =
        CreateEventW(nullptr, TRUE, FALSE, nullptr);

    if (!runtimeStatusMapping_ ||
        !runtimeStatusRequestEvent_ ||
        !runtimeStatusResponseEvent_ ||
        !runtimeStatusStopEvent_)
    {
        appendLog(
            "runtime status control object creation failed error=%lu",
            GetLastError());
        stopRuntimeStatusControl();
        return false;
    }

    runtimeStatusControl_ =
        static_cast<InlineEqRuntimeStatus::ControlBlock*>(
            MapViewOfFile(
                runtimeStatusMapping_,
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(InlineEqRuntimeStatus::ControlBlock)));

    if (!runtimeStatusControl_)
    {
        appendLog(
            "runtime status mapping view failed error=%lu",
            GetLastError());
        stopRuntimeStatusControl();
        return false;
    }

    ZeroMemory(
        runtimeStatusControl_,
        sizeof(InlineEqRuntimeStatus::ControlBlock));

    runtimeStatusControl_->magic = kMagic;
    runtimeStatusControl_->version = kVersion;

    runtimeStatusThread_ = CreateThread(
        nullptr,
        0,
        &YamahaA1InlineEQProxy::RuntimeStatusControlThreadProc,
        this,
        0,
        nullptr);

    if (!runtimeStatusThread_)
    {
        appendLog(
            "runtime status worker creation failed error=%lu",
            GetLastError());
        stopRuntimeStatusControl();
        return false;
    }

    appendLog(
        "runtime status control ready mapping=Local\\InlineEQRuntimeStatusControl_v1");
    return true;
}

void YamahaA1InlineEQProxy::stopRuntimeStatusControl()
{
    if (runtimeStatusThread_ && runtimeStatusStopEvent_)
    {
        SetEvent(runtimeStatusStopEvent_);
        WaitForSingleObject(runtimeStatusThread_, INFINITE);
    }

    if (runtimeStatusThread_)
    {
        CloseHandle(runtimeStatusThread_);
        runtimeStatusThread_ = nullptr;
    }

    if (runtimeStatusControl_)
    {
        UnmapViewOfFile(runtimeStatusControl_);
        runtimeStatusControl_ = nullptr;
    }

    if (runtimeStatusRequestEvent_)
    {
        CloseHandle(runtimeStatusRequestEvent_);
        runtimeStatusRequestEvent_ = nullptr;
    }

    if (runtimeStatusResponseEvent_)
    {
        CloseHandle(runtimeStatusResponseEvent_);
        runtimeStatusResponseEvent_ = nullptr;
    }

    if (runtimeStatusStopEvent_)
    {
        CloseHandle(runtimeStatusStopEvent_);
        runtimeStatusStopEvent_ = nullptr;
    }

    if (runtimeStatusMapping_)
    {
        CloseHandle(runtimeStatusMapping_);
        runtimeStatusMapping_ = nullptr;
    }

    if (runtimeStatusServerMutex_)
    {
        ReleaseMutex(runtimeStatusServerMutex_);
        CloseHandle(runtimeStatusServerMutex_);
        runtimeStatusServerMutex_ = nullptr;
    }
}

DWORD WINAPI YamahaA1InlineEQProxy::RuntimeStatusControlThreadProc(
    void* context)
{
    auto* proxy =
        static_cast<YamahaA1InlineEQProxy*>(context);
    if (!proxy)
        return 1;

    proxy->runtimeStatusControlLoop();
    return 0;
}

bool YamahaA1InlineEQProxy::fillRuntimeStatusSnapshot(
    InlineEqRuntimeStatus::Snapshot& snapshot)
{
    using namespace InlineEqRuntimeStatus;

    snapshot = Snapshot{};
    snapshot.protocolVersion = kVersion;

    {
        std::lock_guard<std::mutex> guard(runtimeStatusMetadataMutex_);
        snapshot.streamActive =
            runtimeStatusMetadata_.streamActive ? 1 : 0;

        wcsncpy_s(
            snapshot.backendConfiguredName,
            kBackendTextChars,
            runtimeStatusMetadata_.backendConfiguredName.c_str(),
            _TRUNCATE);
        wcsncpy_s(
            snapshot.backendRegistryKey,
            kBackendTextChars,
            runtimeStatusMetadata_.backendRegistryKey.c_str(),
            _TRUNCATE);
        wcsncpy_s(
            snapshot.backendDescription,
            kBackendTextChars,
            runtimeStatusMetadata_.backendDescription.c_str(),
            _TRUNCATE);
        wcsncpy_s(
            snapshot.backendClsid,
            kClsidTextChars,
            runtimeStatusMetadata_.backendClsidText.c_str(),
            _TRUNCATE);

        snapshot.sampleRate =
            runtimeStatusMetadata_.sampleRate;
        snapshot.bufferSize =
            runtimeStatusMetadata_.bufferSize;
        snapshot.inputLatency =
            runtimeStatusMetadata_.inputLatency;
        snapshot.outputLatency =
            runtimeStatusMetadata_.outputLatency;
        snapshot.outputChannelL =
            runtimeStatusMetadata_.outputChannelL;
        snapshot.outputChannelR =
            runtimeStatusMetadata_.outputChannelR;
        snapshot.outputEntryL =
            runtimeStatusMetadata_.outputEntryL;
        snapshot.outputEntryR =
            runtimeStatusMetadata_.outputEntryR;
        snapshot.sampleType =
            runtimeStatusMetadata_.sampleType;
    }

    unsigned bankIndex = 0;
    for (;;)
    {
        bankIndex =
            activeParameterBank_.load(std::memory_order_acquire);

        parameterBankReaders_[bankIndex].fetch_add(
            1u,
            std::memory_order_acq_rel);

        if (bankIndex ==
            activeParameterBank_.load(std::memory_order_acquire))
        {
            break;
        }

        parameterBankReaders_[bankIndex].fetch_sub(
            1u,
            std::memory_order_release);
    }

    const PreparedParameterBank& bank =
        parameterBanks_[bankIndex];

    snapshot.activeGeneration =
        bank.generation;
    snapshot.activeSourceFnv1a64 =
        bank.sourceFnv1a64;
    snapshot.activePreampDb =
        bank.preampLinear > 0.0
            ? 20.0 * std::log10(bank.preampLinear)
            : 0.0;

    parameterBankReaders_[bankIndex].fetch_sub(
        1u,
        std::memory_order_release);

    if (eqControl_)
    {
        snapshot.requestedEnabled =
            InterlockedCompareExchange(
                &eqControl_->enabled,
                0,
                0);
        snapshot.appliedEnabled =
            InterlockedCompareExchange(
                &eqControl_->appliedEnabled,
                0,
                0);
    }

    const std::uint64_t callbackCount =
        callbackCount_.load(std::memory_order_relaxed);
    const std::uint64_t callbackTotalTicks =
        callbackTotalTicks_.load(std::memory_order_relaxed);
    const std::uint64_t callbackMaxTicks =
        callbackMaxTicks_.load(std::memory_order_relaxed);

    const DerivedTelemetry derived =
        deriveTelemetry(
            callbackCount,
            callbackTotalTicks,
            callbackMaxTicks,
            qpcFrequency_,
            callbackDeadlineUs_);

    snapshot.callbackCount = callbackCount;
    snapshot.callbackAverageUs = derived.averageUs;
    snapshot.callbackMaximumUs = derived.maximumUs;
    snapshot.callbackDeadlineUs = callbackDeadlineUs_;
    snapshot.callbackMaximumLoadPercent =
        derived.maximumLoadPercent;
    snapshot.callbackDeadlineMisses =
        callbackDeadlineMisses_.load(std::memory_order_relaxed);
    snapshot.callbackBankSwitches =
        callbackBankSwitches_.load(std::memory_order_relaxed);
    snapshot.callbackBypassTransitions =
        callbackBypassTransitions_.load(std::memory_order_relaxed);
    snapshot.callbackBypassedBlocks =
        callbackBypassedBlocks_.load(std::memory_order_relaxed);
    snapshot.callbackStateResets =
        callbackStateResets_.load(std::memory_order_relaxed);

    snapshot.timingQpcFrequency =
        qpcFrequency_;
    snapshot.callbackTotalTicks =
        callbackTotalTicks;

    snapshot.callbackPreHostCount =
        callbackPreHostCount_.load(
            std::memory_order_relaxed);
    snapshot.callbackPreHostTotalTicks =
        callbackPreHostTotalTicks_.load(
            std::memory_order_relaxed);
    snapshot.callbackPreHostMaxTicks =
        callbackPreHostMaxTicks_.load(
            std::memory_order_relaxed);

    const DerivedTelemetry preHostDerived =
        deriveTelemetry(
            snapshot.callbackPreHostCount,
            snapshot.callbackPreHostTotalTicks,
            snapshot.callbackPreHostMaxTicks,
            qpcFrequency_,
            callbackDeadlineUs_);

    snapshot.callbackPreHostAverageUs =
        preHostDerived.averageUs;
    snapshot.callbackPreHostMaximumUs =
        preHostDerived.maximumUs;

    snapshot.callbackHostCount =
        callbackHostCount_.load(
            std::memory_order_relaxed);
    snapshot.callbackHostTotalTicks =
        callbackHostTotalTicks_.load(
            std::memory_order_relaxed);
    snapshot.callbackHostMaxTicks =
        callbackHostMaxTicks_.load(
            std::memory_order_relaxed);

    const DerivedTelemetry hostDerived =
        deriveTelemetry(
            snapshot.callbackHostCount,
            snapshot.callbackHostTotalTicks,
            snapshot.callbackHostMaxTicks,
            qpcFrequency_,
            callbackDeadlineUs_);

    snapshot.callbackHostAverageUs =
        hostDerived.averageUs;
    snapshot.callbackHostMaximumUs =
        hostDerived.maximumUs;

    snapshot.callbackPostHostCount =
        callbackPostHostCount_.load(
            std::memory_order_relaxed);
    snapshot.callbackPostHostTotalTicks =
        callbackPostHostTotalTicks_.load(
            std::memory_order_relaxed);
    snapshot.callbackPostHostMaxTicks =
        callbackPostHostMaxTicks_.load(
            std::memory_order_relaxed);

    const DerivedTelemetry postHostDerived =
        deriveTelemetry(
            snapshot.callbackPostHostCount,
            snapshot.callbackPostHostTotalTicks,
            snapshot.callbackPostHostMaxTicks,
            qpcFrequency_,
            callbackDeadlineUs_);

    snapshot.callbackPostHostAverageUs =
        postHostDerived.averageUs;
    snapshot.callbackPostHostMaximumUs =
        postHostDerived.maximumUs;

    snapshot.callbackCommitCount =
        callbackCommitCount_.load(
            std::memory_order_relaxed);
    snapshot.callbackCommitTotalTicks =
        callbackCommitTotalTicks_.load(
            std::memory_order_relaxed);
    snapshot.callbackCommitMaxTicks =
        callbackCommitMaxTicks_.load(
            std::memory_order_relaxed);

    const DerivedTelemetry commitDerived =
        deriveTelemetry(
            snapshot.callbackCommitCount,
            snapshot.callbackCommitTotalTicks,
            snapshot.callbackCommitMaxTicks,
            qpcFrequency_,
            callbackDeadlineUs_);

    snapshot.callbackCommitAverageUs =
        commitDerived.averageUs;
    snapshot.callbackCommitMaximumUs =
        commitDerived.maximumUs;

    snapshot.callbackReturnCommitNow =
        callbackReturnCommitNow_.load(
            std::memory_order_relaxed);
    snapshot.callbackReturnDeferred =
        callbackReturnDeferred_.load(
            std::memory_order_relaxed);
    snapshot.callbackReturnAlreadyCommitted =
        callbackReturnAlreadyCommitted_.load(
            std::memory_order_relaxed);
    snapshot.callbackOutputReadyActiveCommit =
        callbackOutputReadyActiveCommit_.load(
            std::memory_order_relaxed);
    snapshot.callbackOutputReadyDeferredCommit =
        callbackOutputReadyDeferredCommit_.load(
            std::memory_order_relaxed);

    return true;
}

void YamahaA1InlineEQProxy::runtimeStatusControlLoop()
{
    using namespace InlineEqRuntimeStatus;

    HANDLE waits[2] = {
        runtimeStatusStopEvent_,
        runtimeStatusRequestEvent_
    };

    for (;;)
    {
        const DWORD waitResult =
            WaitForMultipleObjects(
                2,
                waits,
                FALSE,
                INFINITE);

        if (waitResult == WAIT_OBJECT_0)
            return;

        if (waitResult != WAIT_OBJECT_0 + 1)
        {
            appendLog(
                "runtime status worker wait failed result=%lu error=%lu",
                waitResult,
                GetLastError());
            return;
        }

        if (!runtimeStatusControl_)
            return;

        const LONG requestSequence =
            InterlockedCompareExchange(
                &runtimeStatusControl_->requestSequence,
                0,
                0);

        Snapshot snapshot;
        const bool ok =
            fillRuntimeStatusSnapshot(snapshot);

        if (ok)
            runtimeStatusControl_->snapshot = snapshot;

        InterlockedExchange(
            &runtimeStatusControl_->result,
            static_cast<LONG>(
                ok ? Result::Success : Result::Failure));
        InterlockedExchange(
            &runtimeStatusControl_->responseSequence,
            requestSequence);

        if (runtimeStatusResponseEvent_)
            SetEvent(runtimeStatusResponseEvent_);
    }
}


bool YamahaA1InlineEQProxy::startLivePresetControl(
    double sampleRate)
{
    using namespace InlineEqLivePresetControl;

    stopLivePresetControl();

    livePresetServerMutex_ =
        CreateMutexW(nullptr, FALSE, kServerMutexName);
    if (!livePresetServerMutex_)
    {
        appendLog(
            "live preset server mutex creation failed error=%lu",
            GetLastError());
        return false;
    }

    const DWORD serverWait =
        WaitForSingleObject(livePresetServerMutex_, 0);
    if (serverWait != WAIT_OBJECT_0 &&
        serverWait != WAIT_ABANDONED)
    {
        appendLog("live preset server already active");
        stopLivePresetControl();
        return false;
    }

    livePresetMapping_ = CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        0,
        static_cast<DWORD>(
            sizeof(InlineEqLivePresetControl::ControlBlock)),
        kMappingName);

    livePresetRequestEvent_ =
        CreateEventW(nullptr, FALSE, FALSE, kRequestEventName);
    livePresetResponseEvent_ =
        CreateEventW(nullptr, FALSE, FALSE, kResponseEventName);
    livePresetStopEvent_ =
        CreateEventW(nullptr, TRUE, FALSE, nullptr);

    previewMapping_ = CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        0,
        static_cast<DWORD>(
            sizeof(InlineEqPreviewControl::ControlBlock)),
        InlineEqPreviewControl::kMappingName);

    previewRequestEvent_ =
        CreateEventW(
            nullptr,
            FALSE,
            FALSE,
            InlineEqPreviewControl::kRequestEventName);

    previewResponseEvent_ =
        CreateEventW(
            nullptr,
            FALSE,
            FALSE,
            InlineEqPreviewControl::kResponseEventName);

    if (!livePresetMapping_ ||
        !livePresetRequestEvent_ ||
        !livePresetResponseEvent_ ||
        !livePresetStopEvent_ ||
        !previewMapping_ ||
        !previewRequestEvent_ ||
        !previewResponseEvent_)
    {
        appendLog(
            "live/preview control object creation failed error=%lu",
            GetLastError());
        stopLivePresetControl();
        return false;
    }

    livePresetControl_ =
        static_cast<InlineEqLivePresetControl::ControlBlock*>(
            MapViewOfFile(
                livePresetMapping_,
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(InlineEqLivePresetControl::ControlBlock)));

    previewControl_ =
        static_cast<InlineEqPreviewControl::ControlBlock*>(
            MapViewOfFile(
                previewMapping_,
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(InlineEqPreviewControl::ControlBlock)));

    if (!livePresetControl_ ||
        !previewControl_)
    {
        appendLog(
            "live/preview control mapping view failed error=%lu",
            GetLastError());
        stopLivePresetControl();
        return false;
    }

    ZeroMemory(
        livePresetControl_,
        sizeof(InlineEqLivePresetControl::ControlBlock));

    livePresetControl_->magic = kMagic;
    livePresetControl_->version = kVersion;

    ZeroMemory(
        previewControl_,
        sizeof(InlineEqPreviewControl::ControlBlock));

    previewControl_->magic =
        InlineEqPreviewControl::kMagic;
    previewControl_->version =
        InlineEqPreviewControl::kVersion;

    const unsigned active =
        activeParameterBank_.load(std::memory_order_acquire);
    const PreparedParameterBank& activeBank =
        parameterBanks_[active];

    livePresetControl_->generation =
        activeBank.generation;
    livePresetControl_->sourceFnv1a64 =
        activeBank.sourceFnv1a64;
    livePresetControl_->preampDb =
        preset_.preampDb;

    previewControl_->activeGeneration =
        activeBank.generation;
    previewControl_->committedGeneration =
        committedParameterGeneration_;
    previewControl_->previewSignature =
        activePreviewSignature_;
    InterlockedExchange(
        &previewControl_->previewActive,
        previewActive_ ? 1 : 0);

    livePresetSampleRate_ = sampleRate;
    livePresetChannels_ = preset_.channels;

    livePresetThread_ = CreateThread(
        nullptr,
        0,
        &YamahaA1InlineEQProxy::LivePresetControlThreadProc,
        this,
        0,
        nullptr);

    if (!livePresetThread_)
    {
        appendLog(
            "live preset worker creation failed error=%lu",
            GetLastError());
        stopLivePresetControl();
        return false;
    }

    appendLog(
        "live preset + preview control ready "
        "sampleRate=%.6f channels=%ld,%ld generation=%llu committed=%llu",
        livePresetSampleRate_,
        livePresetChannels_[0],
        livePresetChannels_[1],
        static_cast<unsigned long long>(
            activeBank.generation),
        static_cast<unsigned long long>(
            committedParameterGeneration_));

    return true;
}

void YamahaA1InlineEQProxy::stopLivePresetControl()
{
    if (livePresetThread_ && livePresetStopEvent_)
    {
        SetEvent(livePresetStopEvent_);
        WaitForSingleObject(livePresetThread_, INFINITE);
    }

    if (livePresetThread_)
    {
        CloseHandle(livePresetThread_);
        livePresetThread_ = nullptr;
    }

    if (previewControl_)
    {
        UnmapViewOfFile(previewControl_);
        previewControl_ = nullptr;
    }

    if (livePresetControl_)
    {
        UnmapViewOfFile(livePresetControl_);
        livePresetControl_ = nullptr;
    }

    if (previewRequestEvent_)
    {
        CloseHandle(previewRequestEvent_);
        previewRequestEvent_ = nullptr;
    }

    if (previewResponseEvent_)
    {
        CloseHandle(previewResponseEvent_);
        previewResponseEvent_ = nullptr;
    }

    if (livePresetRequestEvent_)
    {
        CloseHandle(livePresetRequestEvent_);
        livePresetRequestEvent_ = nullptr;
    }

    if (livePresetResponseEvent_)
    {
        CloseHandle(livePresetResponseEvent_);
        livePresetResponseEvent_ = nullptr;
    }

    if (livePresetStopEvent_)
    {
        CloseHandle(livePresetStopEvent_);
        livePresetStopEvent_ = nullptr;
    }

    if (previewOwnerMutex_)
    {
        CloseHandle(previewOwnerMutex_);
        previewOwnerMutex_ = nullptr;
    }

    if (previewMapping_)
    {
        CloseHandle(previewMapping_);
        previewMapping_ = nullptr;
    }

    if (livePresetMapping_)
    {
        CloseHandle(livePresetMapping_);
        livePresetMapping_ = nullptr;
    }

    if (livePresetServerMutex_)
    {
        ReleaseMutex(livePresetServerMutex_);
        CloseHandle(livePresetServerMutex_);
        livePresetServerMutex_ = nullptr;
    }

    livePresetSampleRate_ = 0.0;
    livePresetChannels_ = {-1, -1};
}

DWORD WINAPI YamahaA1InlineEQProxy::LivePresetControlThreadProc(
    void* context)
{
    auto* proxy =
        static_cast<YamahaA1InlineEQProxy*>(context);
    if (!proxy)
        return 1;

    proxy->livePresetControlLoop();
    return 0;
}

void YamahaA1InlineEQProxy::completeLivePresetControlRequest(
    LONG requestSequence,
    InlineEqLivePresetControl::Result result,
    const std::wstring& message,
    std::uint64_t generation)
{
    using namespace InlineEqLivePresetControl;

    if (!livePresetControl_)
        return;

    wcsncpy_s(
        livePresetControl_->responseMessage,
        kMessageChars,
        message.c_str(),
        _TRUNCATE);

    livePresetControl_->generation = generation;
    livePresetControl_->sourceFnv1a64 =
        preset_.sourceFnv1a64;
    livePresetControl_->preampDb =
        preset_.preampDb;

    InterlockedExchange(
        &livePresetControl_->result,
        static_cast<LONG>(result));
    InterlockedExchange(
        &livePresetControl_->responseSequence,
        requestSequence);

    if (livePresetResponseEvent_)
        SetEvent(livePresetResponseEvent_);
}

bool YamahaA1InlineEQProxy::copyPreviewPayload(
    InlineEqPreviewControl::PresetPayload& payload)
{
    if (!previewControl_)
        return false;

    constexpr unsigned kMaxAttempts = 32;

    for (unsigned attempt = 0;
         attempt < kMaxAttempts;
         ++attempt)
    {
        const LONG before =
            InterlockedCompareExchange(
                &previewControl_->payloadVersion,
                0,
                0);

        if ((before & 1) != 0)
        {
            Sleep(0);
            continue;
        }

        MemoryBarrier();
        payload =
            previewControl_->payload;
        MemoryBarrier();

        const LONG after =
            InterlockedCompareExchange(
                &previewControl_->payloadVersion,
                0,
                0);

        if (before == after &&
            (after & 1) == 0)
        {
            return true;
        }

        Sleep(0);
    }

    return false;
}

void YamahaA1InlineEQProxy::completePreviewControlRequest(
    LONG requestSequence,
    InlineEqPreviewControl::Result result,
    const std::wstring& message,
    std::uint64_t activeGeneration,
    std::uint64_t previewSignature)
{
    if (!previewControl_)
        return;

    wcsncpy_s(
        previewControl_->responseMessage,
        InlineEqPreviewControl::kMessageChars,
        message.c_str(),
        _TRUNCATE);

    previewControl_->activeGeneration =
        activeGeneration;
    previewControl_->committedGeneration =
        committedParameterGeneration_;
    previewControl_->previewSignature =
        previewSignature;

    InterlockedExchange(
        &previewControl_->previewActive,
        previewActive_ ? 1 : 0);

    InterlockedExchange(
        &previewControl_->result,
        static_cast<LONG>(result));

    InterlockedExchange(
        &previewControl_->responseSequence,
        requestSequence);

    if (previewResponseEvent_)
        SetEvent(previewResponseEvent_);
}

bool YamahaA1InlineEQProxy::applyPreviewPreset(
    const InlineEqPreviewControl::PresetPayload& payload,
    std::wstring& responseMessage,
    std::uint64_t& publishedGeneration,
    std::uint64_t& previewSignature)
{
    if (!committedParameterBankReady_)
    {
        responseMessage =
            L"No committed parameter bank is available";
        return false;
    }

    if (!previewOwnerMutex_)
    {
        previewOwnerMutex_ =
            OpenMutexW(
                SYNCHRONIZE | MUTEX_MODIFY_STATE,
                FALSE,
                InlineEqPreviewControl::kListenOwnerMutexName);

        if (!previewOwnerMutex_)
        {
            responseMessage =
                L"Listen owner is unavailable";
            return false;
        }
    }

    if (payload.filterCount < 0 ||
        static_cast<std::size_t>(
            payload.filterCount) >
            InlineEqPreviewControl::kMaxFilterCount)
    {
        responseMessage =
            L"Preview filter count exceeds runtime capacity";
        return false;
    }

    const std::uint64_t requestedSignature =
        computePreviewSignature(payload);

    if (previewActive_ &&
        requestedSignature ==
            activePreviewSignature_)
    {
        const unsigned active =
            activeParameterBank_.load(
                std::memory_order_acquire);

        publishedGeneration =
            parameterBanks_[active].generation;

        previewSignature =
            activePreviewSignature_;

        responseMessage =
            L"Listen preview unchanged";
        return true;
    }

    InlineEqPreset::PresetDefinition candidate =
        preset_;

    candidate.channels = {
        payload.channel0,
        payload.channel1
    };

    candidate.preampDb =
        payload.preampDb;

    candidate.filters.clear();
    candidate.filters.reserve(
        static_cast<std::size_t>(
            payload.filterCount));

    for (std::size_t index = 0;
         index < static_cast<std::size_t>(
             payload.filterCount);
         ++index)
    {
        InlineEqPreset::FilterDefinition filter;

        switch (
            static_cast<InlineEqPreviewControl::FilterType>(
                payload.filters[index].type))
        {
        case InlineEqPreviewControl::FilterType::Peaking:
            filter.type =
                InlineEqPreset::FilterType::Peaking;
            break;

        case InlineEqPreviewControl::FilterType::LowShelf:
            filter.type =
                InlineEqPreset::FilterType::LowShelf;
            break;

        case InlineEqPreviewControl::FilterType::HighShelf:
            filter.type =
                InlineEqPreset::FilterType::HighShelf;
            break;

        default:
            responseMessage =
                L"Preview filter type is unsupported";
            return false;
        }

        filter.frequencyHz =
            payload.filters[index].frequencyHz;
        filter.gainDb =
            payload.filters[index].gainDb;
        filter.q =
            payload.filters[index].q;

        candidate.filters.push_back(filter);
    }

    std::string error;
    if (!InlineEqLivePreset::validateLivePresetForCurrentStream(
            candidate,
            livePresetSampleRate_,
            livePresetChannels_,
            kMaxEqBandCount,
            error))
    {
        responseMessage =
            L"Preview preset is incompatible with the active stream";
        return false;
    }

    // Listen is a high-rate audition path. Current-stream/schema validation
    // above is sufficient for safe coefficient preparation; the full response
    // headroom scan remains an Apply/UI concern and is deliberately omitted
    // from every preview tick.
    PreparedParameterBank prepared{};
    prepared.filterDesignMode =
        kFilterDesignMode;
    prepared.preampLinear =
        std::pow(
            10.0,
            candidate.preampDb / 20.0);

    // Keep sourceFnv1a64 as the committed file/source identity. Preview has a
    // separate semantic signature and never overloads the file-byte identity.
    prepared.sourceFnv1a64 =
        committedParameterBank_.sourceFnv1a64;
    prepared.filterCount =
        candidate.filters.size();

    for (std::size_t band = 0;
         band < candidate.filters.size();
         ++band)
    {
        const auto& filter =
            candidate.filters[band];

        if (!InlineEqFilterDesign::design(
                filter,
                livePresetSampleRate_,
                prepared.filterDesignMode,
                prepared.coefficients[band]))
        {
            responseMessage =
                L"Listen preview filter design failed";
            return false;
        }
    }

    prepared.filterStateSignature =
        computeFilterStateSignature(
            prepared.coefficients,
            prepared.filterCount);

    // Continuous Listen automation preserves IIR history. Apply and restore
    // retain the established one-time block-boundary reset policy.
    prepared.resetStateOnGenerationChange =
        false;

    unsigned publishedBankIndex = 0;
    if (!publishPreparedParameterBank(
            prepared,
            publishedBankIndex,
            publishedGeneration))
    {
        responseMessage =
            L"Preview parameter bank publication timed out";
        return false;
    }

    previewSignature =
        requestedSignature;

    previewActive_ = true;
    activePreviewSignature_ =
        previewSignature;

    responseMessage =
        L"Listen preview active";

    return true;
}

bool YamahaA1InlineEQProxy::restoreCommittedPreset(
    std::wstring& responseMessage,
    std::uint64_t& publishedGeneration)
{
    if (!committedParameterBankReady_)
    {
        responseMessage =
            L"No committed parameter bank is available";
        return false;
    }

    PreparedParameterBank restore =
        committedParameterBank_;

    restore.resetStateOnGenerationChange =
        true;

    unsigned publishedBankIndex = 0;
    if (!publishPreparedParameterBank(
            restore,
            publishedBankIndex,
            publishedGeneration))
    {
        responseMessage =
            L"Committed parameter bank restoration timed out";
        return false;
    }

    previewActive_ = false;
    activePreviewSignature_ = 0;

    if (previewOwnerMutex_)
    {
        CloseHandle(previewOwnerMutex_);
        previewOwnerMutex_ = nullptr;
    }

    appendLog(
        "listen preview restored committed bank=%u generation=%llu "
        "committedGeneration=%llu sourceFnv1a64=%016llX",
        publishedBankIndex,
        static_cast<unsigned long long>(
            publishedGeneration),
        static_cast<unsigned long long>(
            committedParameterGeneration_),
        static_cast<unsigned long long>(
            committedParameterBank_.sourceFnv1a64));

    responseMessage =
        L"Committed playback restored";
    return true;
}

bool YamahaA1InlineEQProxy::applyLivePreset(
    const std::wstring& path,
    std::wstring& responseMessage,
    std::uint64_t& publishedGeneration)
{
    InlineEqPreset::PresetDefinition candidate;
    std::string error;

    if (!InlineEqPreset::loadPresetFile(
            path,
            candidate,
            error))
    {
        responseMessage =
            L"Live preset load failed";
        appendLog(
            "live preset load rejected path=%ls error=%s",
            path.c_str(),
            error.c_str());
        return false;
    }

    if (!InlineEqLivePreset::validateLivePresetForCurrentStream(
            candidate,
            livePresetSampleRate_,
            livePresetChannels_,
            kMaxEqBandCount,
            error))
    {
        responseMessage =
            L"Live preset is incompatible with the active stream";
        appendLog(
            "live preset capability rejected path=%ls error=%s",
            path.c_str(),
            error.c_str());
        return false;
    }

    InlineEqHeadroom::AnalysisResult headroom;
    if (!InlineEqHeadroom::analyzePreset(
            candidate,
            livePresetSampleRate_,
            headroom,
            error))
    {
        responseMessage =
            L"Live preset headroom analysis failed";
        appendLog(
            "live preset headroom rejected path=%ls error=%s",
            path.c_str(),
            error.c_str());
        return false;
    }

    PreparedParameterBank prepared{};
    prepared.filterDesignMode =
        kFilterDesignMode;
    prepared.preampLinear =
        std::pow(10.0, candidate.preampDb / 20.0);
    prepared.sourceFnv1a64 =
        candidate.sourceFnv1a64;
    prepared.filterCount =
        candidate.filters.size();
    prepared.resetStateOnGenerationChange =
        true;

    for (std::size_t band = 0;
         band < candidate.filters.size();
         ++band)
    {
        const auto& filter = candidate.filters[band];

        if (!InlineEqFilterDesign::design(
                filter,
                livePresetSampleRate_,
                prepared.filterDesignMode,
                prepared.coefficients[band]))
        {
            responseMessage =
                L"Live preset compatibility filter design failed";
            return false;
        }
    }

    prepared.filterStateSignature =
        computeFilterStateSignature(
            prepared.coefficients,
            prepared.filterCount);

    unsigned publishedBankIndex = 0;
    if (!publishPreparedParameterBank(
            prepared,
            publishedBankIndex,
            publishedGeneration))
    {
        responseMessage =
            L"Live preset parameter bank publication timed out";
        return false;
    }

    const std::uint64_t previousFnv =
        preset_.sourceFnv1a64;

    committedParameterBank_ =
        prepared;
    committedParameterBank_.generation =
        publishedGeneration;
    committedParameterBankReady_ =
        true;
    committedParameterGeneration_ =
        publishedGeneration;

    previewActive_ = false;
    activePreviewSignature_ = 0;

    if (previewOwnerMutex_)
    {
        CloseHandle(previewOwnerMutex_);
        previewOwnerMutex_ = nullptr;
    }

    preset_ = std::move(candidate);

    appendLog(
        "live preset published path=%ls preampDb=%.6f filters=%zu "
        "sourceFnv1a64=%016llX previousFnv1a64=%016llX "
        "filterPeakDb=%.6f modeledHeadroomDb=%.6f "
        "bank=%u generation=%llu filterStateSignature=%016llX",
        preset_.sourcePath.c_str(),
        preset_.preampDb,
        preset_.filters.size(),
        static_cast<unsigned long long>(
            preset_.sourceFnv1a64),
        static_cast<unsigned long long>(
            previousFnv),
        headroom.filterPeakDb,
        headroom.modeledHeadroomDb,
        publishedBankIndex,
        static_cast<unsigned long long>(
            publishedGeneration),
        static_cast<unsigned long long>(
            prepared.filterStateSignature));

    responseMessage =
        L"Live preset published";
    return true;
}


void YamahaA1InlineEQProxy::livePresetControlLoop()
{
    for (;;)
    {
        HANDLE waits[4] = {
            livePresetStopEvent_,
            livePresetRequestEvent_,
            previewRequestEvent_,
            previewOwnerMutex_
        };

        const DWORD waitCount =
            (previewActive_ &&
             previewOwnerMutex_)
                ? 4u
                : 3u;

        const DWORD waitResult =
            WaitForMultipleObjects(
                waitCount,
                waits,
                FALSE,
                INFINITE);

        if (waitResult == WAIT_OBJECT_0)
            return;

        if (waitResult == WAIT_OBJECT_0 + 1)
        {
            if (!livePresetControl_)
                return;

            const LONG requestSequence =
                InterlockedCompareExchange(
                    &livePresetControl_->requestSequence,
                    0,
                    0);

            const LONG commandValue =
                InterlockedCompareExchange(
                    &livePresetControl_->command,
                    0,
                    0);

            const unsigned active =
                activeParameterBank_.load(
                    std::memory_order_acquire);

            const std::uint64_t currentGeneration =
                parameterBanks_[active].generation;

            if (commandValue ==
                static_cast<LONG>(
                    InlineEqLivePresetControl::Command::Status))
            {
                completeLivePresetControlRequest(
                    requestSequence,
                    InlineEqLivePresetControl::Result::Success,
                    L"Live preset control ready",
                    currentGeneration);
                continue;
            }

            if (commandValue ==
                static_cast<LONG>(
                    InlineEqLivePresetControl::Command::LoadPreset))
            {
                livePresetControl_->requestPath[
                    InlineEqLivePresetControl::kPathChars - 1] = L'\0';

                const std::wstring path(
                    livePresetControl_->requestPath);

                std::wstring response;
                std::uint64_t generation =
                    currentGeneration;

                const bool applied =
                    applyLivePreset(
                        path,
                        response,
                        generation);

                completeLivePresetControlRequest(
                    requestSequence,
                    applied
                        ? InlineEqLivePresetControl::Result::Success
                        : InlineEqLivePresetControl::Result::Failure,
                    response,
                    generation);
                continue;
            }

            completeLivePresetControlRequest(
                requestSequence,
                InlineEqLivePresetControl::Result::Failure,
                L"Unsupported live preset command",
                currentGeneration);
            continue;
        }

        if (waitResult == WAIT_OBJECT_0 + 2)
        {
            if (!previewControl_)
                return;

            const LONG requestSequence =
                InterlockedCompareExchange(
                    &previewControl_->requestSequence,
                    0,
                    0);

            const LONG commandValue =
                InterlockedCompareExchange(
                    &previewControl_->command,
                    0,
                    0);

            const unsigned active =
                activeParameterBank_.load(
                    std::memory_order_acquire);

            const std::uint64_t currentGeneration =
                parameterBanks_[active].generation;

            if (commandValue ==
                static_cast<LONG>(
                    InlineEqPreviewControl::Command::Status))
            {
                completePreviewControlRequest(
                    requestSequence,
                    InlineEqPreviewControl::Result::Success,
                    L"Preview control ready",
                    currentGeneration,
                    activePreviewSignature_);
                continue;
            }

            if (commandValue ==
                static_cast<LONG>(
                    InlineEqPreviewControl::Command::Preview))
            {
                InlineEqPreviewControl::PresetPayload payload{};

                if (!copyPreviewPayload(payload))
                {
                    completePreviewControlRequest(
                        requestSequence,
                        InlineEqPreviewControl::Result::Failure,
                        L"Preview payload was changing during copy",
                        currentGeneration,
                        activePreviewSignature_);
                    continue;
                }

                std::wstring response;
                std::uint64_t generation =
                    currentGeneration;
                std::uint64_t signature =
                    activePreviewSignature_;

                const bool applied =
                    applyPreviewPreset(
                        payload,
                        response,
                        generation,
                        signature);

                completePreviewControlRequest(
                    requestSequence,
                    applied
                        ? InlineEqPreviewControl::Result::Success
                        : InlineEqPreviewControl::Result::Failure,
                    response,
                    generation,
                    signature);
                continue;
            }

            if (commandValue ==
                static_cast<LONG>(
                    InlineEqPreviewControl::Command::RestoreCommitted))
            {
                std::wstring response;
                std::uint64_t generation =
                    currentGeneration;

                const bool restored =
                    restoreCommittedPreset(
                        response,
                        generation);

                completePreviewControlRequest(
                    requestSequence,
                    restored
                        ? InlineEqPreviewControl::Result::Success
                        : InlineEqPreviewControl::Result::Failure,
                    response,
                    generation,
                    activePreviewSignature_);
                continue;
            }

            completePreviewControlRequest(
                requestSequence,
                InlineEqPreviewControl::Result::Failure,
                L"Unsupported preview command",
                currentGeneration,
                activePreviewSignature_);
            continue;
        }

        if (waitCount == 4u &&
            (waitResult == WAIT_OBJECT_0 + 3 ||
             waitResult == WAIT_ABANDONED_0 + 3))
        {
            // Waiting on a mutex acquires it. Detach the member before restore
            // so restoreCommittedPreset() does not close the acquired handle.
            HANDLE acquiredOwner =
                previewOwnerMutex_;
            previewOwnerMutex_ =
                nullptr;

            std::wstring response;
            std::uint64_t generation = 0;

            const unsigned active =
                activeParameterBank_.load(
                    std::memory_order_acquire);

            generation =
                parameterBanks_[active].generation;

            const bool restored =
                restoreCommittedPreset(
                    response,
                    generation);

            if (acquiredOwner)
            {
                ReleaseMutex(acquiredOwner);
                CloseHandle(acquiredOwner);
            }

            appendLog(
                "listen owner ended restored=%d generation=%llu",
                restored ? 1 : 0,
                static_cast<unsigned long long>(
                    generation));

            if (!restored)
                return;

            continue;
        }

        appendLog(
            "live/preview worker wait failed result=%lu error=%lu",
            waitResult,
            GetLastError());
        return;
    }
}


bool YamahaA1InlineEQProxy::configureCallbackTelemetry(
    double sampleRate, long bufferSize)
{
    callbackTelemetryReady_ = false;

    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0 ||
        !(sampleRate > 0.0) || bufferSize <= 0)
    {
        setError("InlineEQ callback telemetry initialization failed");
        appendLog(
            "telemetry configuration failed qpf=%lld sampleRate=%.6f bufferSize=%ld",
            static_cast<long long>(frequency.QuadPart),
            sampleRate,
            bufferSize);
        return false;
    }

    qpcFrequency_ = static_cast<std::uint64_t>(frequency.QuadPart);

    const long double deadlineTicks =
        static_cast<long double>(qpcFrequency_) *
        static_cast<long double>(bufferSize) /
        static_cast<long double>(sampleRate);

    callbackDeadlineTicks_ =
        static_cast<std::uint64_t>(std::ceil(deadlineTicks));
    callbackDeadlineUs_ =
        (static_cast<double>(bufferSize) / sampleRate) * 1000000.0;

    if (callbackDeadlineTicks_ == 0)
    {
        setError("InlineEQ callback telemetry deadline is invalid");
        appendLog("telemetry configuration failed: zero deadline ticks");
        return false;
    }

    resetCallbackTelemetry();
    callbackTelemetryReady_ = true;

    appendLog(
        "telemetry configured qpcFrequency=%llu deadlineTicks=%llu deadlineUs=%.3f",
        static_cast<unsigned long long>(qpcFrequency_),
        static_cast<unsigned long long>(callbackDeadlineTicks_),
        callbackDeadlineUs_);
    return true;
}

void YamahaA1InlineEQProxy::resetCallbackTelemetry()
{
    callbackCount_.store(0, std::memory_order_relaxed);
    callbackTotalTicks_.store(0, std::memory_order_relaxed);
    callbackMaxTicks_.store(0, std::memory_order_relaxed);

    callbackPreHostCount_.store(0, std::memory_order_relaxed);
    callbackPreHostTotalTicks_.store(0, std::memory_order_relaxed);
    callbackPreHostMaxTicks_.store(0, std::memory_order_relaxed);
    callbackHostCount_.store(0, std::memory_order_relaxed);
    callbackHostTotalTicks_.store(0, std::memory_order_relaxed);
    callbackHostMaxTicks_.store(0, std::memory_order_relaxed);
    callbackPostHostCount_.store(0, std::memory_order_relaxed);
    callbackPostHostTotalTicks_.store(0, std::memory_order_relaxed);
    callbackPostHostMaxTicks_.store(0, std::memory_order_relaxed);
    callbackCommitCount_.store(0, std::memory_order_relaxed);
    callbackCommitTotalTicks_.store(0, std::memory_order_relaxed);
    callbackCommitMaxTicks_.store(0, std::memory_order_relaxed);

    callbackDeadlineMisses_.store(0, std::memory_order_relaxed);
    callbackBankSwitches_.store(0, std::memory_order_relaxed);
    callbackBypassTransitions_.store(0, std::memory_order_relaxed);
    callbackBypassedBlocks_.store(0, std::memory_order_relaxed);
    callbackStateResets_.store(0, std::memory_order_relaxed);
    callbackStaleRateBypassedBlocks_.store(
        0,
        std::memory_order_relaxed);
    callbackEqProcessedBlocks_.store(0, std::memory_order_relaxed);
    callbackEqChangedBlocks_.store(0, std::memory_order_relaxed);
    callbackSourceNonzeroBlocks_.store(0, std::memory_order_relaxed);
    callbackBufferSwitchCalls_.store(0, std::memory_order_relaxed);
    callbackTimeInfoCalls_.store(0, std::memory_order_relaxed);
    callbackDirectProcessTrue_.store(0, std::memory_order_relaxed);
    callbackDirectProcessFalse_.store(0, std::memory_order_relaxed);
    callbackReturnCommitNow_.store(0, std::memory_order_relaxed);
    callbackReturnDeferred_.store(0, std::memory_order_relaxed);
    callbackReturnAlreadyCommitted_.store(0, std::memory_order_relaxed);
    callbackOutputReadyActiveCommit_.store(0, std::memory_order_relaxed);
    callbackOutputReadyDeferredCommit_.store(0, std::memory_order_relaxed);
    callbackOutputReadyForwardDirect_.store(0, std::memory_order_relaxed);
    callbackBackendPreCommitNonzeroBlocks_.store(0, std::memory_order_relaxed);
    callbackShadowPostCallbackNonzeroBlocks_.store(0, std::memory_order_relaxed);
    callbackShadowPostActiveCommitNonzeroBlocks_.store(
        0,
        std::memory_order_relaxed);
}

void YamahaA1InlineEQProxy::recordCallbackDuration(std::uint64_t ticks)
{
    callbackCount_.fetch_add(1, std::memory_order_relaxed);
    callbackTotalTicks_.fetch_add(ticks, std::memory_order_relaxed);

    std::uint64_t previousMax =
        callbackMaxTicks_.load(std::memory_order_relaxed);
    while (ticks > previousMax &&
           !callbackMaxTicks_.compare_exchange_weak(
               previousMax,
               ticks,
               std::memory_order_relaxed,
               std::memory_order_relaxed))
    {
    }

    if (callbackDeadlineTicks_ != 0 && ticks > callbackDeadlineTicks_)
    {
        callbackDeadlineMisses_.fetch_add(1, std::memory_order_relaxed);
    }
}

void YamahaA1InlineEQProxy::recordTimingPhase(
    std::atomic<std::uint64_t>& count,
    std::atomic<std::uint64_t>& totalTicks,
    std::atomic<std::uint64_t>& maxTicks,
    std::uint64_t ticks)
{
    count.fetch_add(1u, std::memory_order_relaxed);
    totalTicks.fetch_add(ticks, std::memory_order_relaxed);

    std::uint64_t previousMax =
        maxTicks.load(std::memory_order_relaxed);

    while (ticks > previousMax &&
           !maxTicks.compare_exchange_weak(
               previousMax,
               ticks,
               std::memory_order_relaxed,
               std::memory_order_relaxed))
    {
    }
}

std::uint64_t YamahaA1InlineEQProxy::beginCallbackTiming() const
{
    if (!callbackTelemetryReady_)
        return 0;

    LARGE_INTEGER counter{};
    if (!QueryPerformanceCounter(&counter) || counter.QuadPart <= 0)
        return 0;

    return static_cast<std::uint64_t>(counter.QuadPart);
}

void YamahaA1InlineEQProxy::finishCallbackTiming(
    std::uint64_t startTicks,
    std::uint64_t hostStartTicks,
    std::uint64_t hostEndTicks)
{
    if (startTicks == 0)
        return;

    LARGE_INTEGER counter{};
    if (!QueryPerformanceCounter(&counter) ||
        counter.QuadPart <= 0)
    {
        return;
    }

    const std::uint64_t endTicks =
        static_cast<std::uint64_t>(
            counter.QuadPart);

    if (endTicks < startTicks)
        return;

    recordCallbackDuration(
        endTicks - startTicks);

    if (hostStartTicks == 0 ||
        hostEndTicks == 0 ||
        hostStartTicks < startTicks ||
        hostEndTicks < hostStartTicks ||
        endTicks < hostEndTicks)
    {
        return;
    }

    recordTimingPhase(
        callbackPreHostCount_,
        callbackPreHostTotalTicks_,
        callbackPreHostMaxTicks_,
        hostStartTicks - startTicks);

    recordTimingPhase(
        callbackHostCount_,
        callbackHostTotalTicks_,
        callbackHostMaxTicks_,
        hostEndTicks - hostStartTicks);

    recordTimingPhase(
        callbackPostHostCount_,
        callbackPostHostTotalTicks_,
        callbackPostHostMaxTicks_,
        endTicks - hostEndTicks);
}

void YamahaA1InlineEQProxy::finishCommitTiming(
    std::uint64_t startTicks)
{
    if (startTicks == 0)
        return;

    LARGE_INTEGER counter{};
    if (!QueryPerformanceCounter(&counter) ||
        counter.QuadPart <= 0)
    {
        return;
    }

    const std::uint64_t endTicks =
        static_cast<std::uint64_t>(
            counter.QuadPart);

    if (endTicks < startTicks)
        return;

    recordTimingPhase(
        callbackCommitCount_,
        callbackCommitTotalTicks_,
        callbackCommitMaxTicks_,
        endTicks - startTicks);
}

void YamahaA1InlineEQProxy::logCallbackTelemetry()
{
    if (!callbackTelemetryReady_ || qpcFrequency_ == 0)
        return;

    const std::uint64_t count =
        callbackCount_.load(std::memory_order_relaxed);
    const std::uint64_t totalTicks =
        callbackTotalTicks_.load(std::memory_order_relaxed);
    const std::uint64_t maxTicks =
        callbackMaxTicks_.load(std::memory_order_relaxed);
    const std::uint64_t misses =
        callbackDeadlineMisses_.load(std::memory_order_relaxed);
    const std::uint64_t bankSwitches =
        callbackBankSwitches_.load(std::memory_order_relaxed);
    const std::uint64_t bypassTransitions =
        callbackBypassTransitions_.load(std::memory_order_relaxed);
    const std::uint64_t bypassedBlocks =
        callbackBypassedBlocks_.load(std::memory_order_relaxed);
    const std::uint64_t stateResets =
        callbackStateResets_.load(std::memory_order_relaxed);
    const std::uint64_t staleRateBypassedBlocks =
        callbackStaleRateBypassedBlocks_.load(
            std::memory_order_relaxed);

    const double tickToUs =
        1000000.0 / static_cast<double>(qpcFrequency_);
    const double avgUs =
        count != 0
            ? (static_cast<double>(totalTicks) * tickToUs) /
                  static_cast<double>(count)
            : 0.0;
    const double maxUs = static_cast<double>(maxTicks) * tickToUs;
    const double maxLoadPercent =
        callbackDeadlineUs_ > 0.0
            ? (maxUs * 100.0) / callbackDeadlineUs_
            : 0.0;

    appendLog(
        "callback telemetry count=%llu avgUs=%.3f maxUs=%.3f "
        "deadlineUs=%.3f misses=%llu maxLoadPct=%.2f bankSwitches=%llu "
        "bypassTransitions=%llu bypassedBlocks=%llu stateResets=%llu "
        "staleRateBypassedBlocks=%llu rateInvalidations=%llu",
        static_cast<unsigned long long>(count),
        avgUs,
        maxUs,
        callbackDeadlineUs_,
        static_cast<unsigned long long>(misses),
        maxLoadPercent,
        static_cast<unsigned long long>(bankSwitches),
        static_cast<unsigned long long>(bypassTransitions),
        static_cast<unsigned long long>(bypassedBlocks),
        static_cast<unsigned long long>(stateResets),
        static_cast<unsigned long long>(
            staleRateBypassedBlocks),
        static_cast<unsigned long long>(
            sampleRateGate_.invalidationCount()));

    appendLog(
        "callback publication telemetry "
        "eqProcessedBlocks=%llu eqChangedBlocks=%llu sourceNonzeroBlocks=%llu "
        "bufferSwitchCalls=%llu timeInfoCalls=%llu "
        "directProcessTrue=%llu directProcessFalse=%llu "
        "returnCommitNow=%llu returnDeferred=%llu returnAlreadyCommitted=%llu "
        "outputReadyActiveCommit=%llu outputReadyDeferredCommit=%llu "
        "outputReadyForwardDirect=%llu "
        "backendPreCommitNonzeroBlocks=%llu "
        "shadowPostCallbackNonzeroBlocks=%llu "
        "shadowPostActiveCommitNonzeroBlocks=%llu",
        static_cast<unsigned long long>(
            callbackEqProcessedBlocks_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackEqChangedBlocks_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackSourceNonzeroBlocks_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackBufferSwitchCalls_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackTimeInfoCalls_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackDirectProcessTrue_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackDirectProcessFalse_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackReturnCommitNow_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackReturnDeferred_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackReturnAlreadyCommitted_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackOutputReadyActiveCommit_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackOutputReadyDeferredCommit_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackOutputReadyForwardDirect_.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackBackendPreCommitNonzeroBlocks_.load(
                std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackShadowPostCallbackNonzeroBlocks_.load(
                std::memory_order_relaxed)),
        static_cast<unsigned long long>(
            callbackShadowPostActiveCommitNonzeroBlocks_.load(
                std::memory_order_relaxed)));
}

bool YamahaA1InlineEQProxy::preparePresetEq(
    double sampleRate, long bufferSize,
    const ASIOBufferInfo* bufferInfos, long numChannels)
{
    eqReady_ = false;
    callbackTelemetryReady_ = false;
    sampleRateGate_.resetForStream();
    outputEntryL_ = -1;
    outputEntryR_ = -1;
    outputSampleFormat_ = InlineEqSampleFormat::Format{};
    eqBufferSize_ = 0;
    resetEqState();

    committedParameterBank_ =
        PreparedParameterBank{};
    committedParameterBankReady_ =
        false;
    committedParameterGeneration_ = 0;
    previewActive_ = false;
    activePreviewSignature_ = 0;

    if (!presetLoaded_)
    {
        setError("InlineEQ preset was not loaded");
        appendLog("EQ gate rejected: preset not loaded");
        return false;
    }

    // Runtime sample-rate capability is backend-driven. The rate must be a
    // valid positive finite value; preset-specific Nyquist validation below
    // remains fail-closed for rates incompatible with the active preset.
    if (!InlineEqStreamConfig::isUsableSampleRate(
            sampleRate))
    {
        setError(
            "InlineEQ runtime sample rate is invalid");
        appendLog(
            "EQ gate rejected sampleRate=%.6f reason=invalid-rate",
            sampleRate);
        return false;
    }

    if (preset_.filters.size() > kMaxEqBandCount)
    {
        setError("InlineEQ preset exceeds the runtime filter capacity");
        appendLog(
            "EQ runtime gate rejected filterCount=%zu maximum=%zu",
            preset_.filters.size(), kMaxEqBandCount);
        return false;
    }

    const long leftChannel = preset_.channels[0];
    const long rightChannel = preset_.channels[1];

    InlineEqRouting::OutputPairResolution routing;
    const InlineEqRouting::OutputPairResolveResult routingResult =
        InlineEqRouting::resolveOutputPairEntries(
            bufferInfos,
            numChannels,
            leftChannel,
            rightChannel,
            routing);

    if (routingResult != InlineEqRouting::OutputPairResolveResult::Ok)
    {
        setError("InlineEQ requested output pair is unavailable in host buffers");
        appendLog(
            "EQ routing rejected channels=%ld,%ld result=%s Lentry=%ld Rentry=%ld",
            leftChannel,
            rightChannel,
            InlineEqRouting::outputPairResolveResultName(routingResult),
            routing.leftEntry,
            routing.rightEntry);
        return false;
    }

    outputEntryL_ = routing.leftEntry;
    outputEntryR_ = routing.rightEntry;

    ASIOChannelInfo left{};
    left.channel = leftChannel;
    left.isInput = ASIOFalse;
    ASIOChannelInfo right{};
    right.channel = rightChannel;
    right.isInput = ASIOFalse;

    const ASIOError leftRc = backend_->getChannelInfo(&left);
    const ASIOError rightRc = backend_->getChannelInfo(&right);

    if ((leftRc != ASE_OK && leftRc != ASE_SUCCESS) ||
        (rightRc != ASE_OK && rightRc != ASE_SUCCESS))
    {
        setError("InlineEQ could not query selected output sample format");
        appendLog(
            "EQ gate rejected channelInfo leftRc=%ld leftType=%ld rightRc=%ld rightType=%ld",
            static_cast<long>(leftRc), static_cast<long>(left.type),
            static_cast<long>(rightRc), static_cast<long>(right.type));
        return false;
    }

    InlineEqSampleFormat::Format leftFormat{};
    InlineEqSampleFormat::Format rightFormat{};

    if (!InlineEqSampleFormat::describe(left.type, leftFormat) ||
        !InlineEqSampleFormat::describe(right.type, rightFormat))
    {
        setError("InlineEQ selected output uses an unsupported non-PCM ASIO sample format");
        appendLog(
            "EQ gate rejected unsupported sample format leftType=%ld leftName=%s rightType=%ld rightName=%s",
            static_cast<long>(left.type),
            InlineEqSampleFormat::name(left.type),
            static_cast<long>(right.type),
            InlineEqSampleFormat::name(right.type));
        return false;
    }

    if (left.type != right.type)
    {
        setError("InlineEQ selected stereo output requires matching ASIO PCM sample types");
        appendLog(
            "EQ gate rejected mixed stereo sample formats leftType=%ld leftName=%s rightType=%ld rightName=%s",
            static_cast<long>(left.type),
            InlineEqSampleFormat::name(left.type),
            static_cast<long>(right.type),
            InlineEqSampleFormat::name(right.type));
        return false;
    }

    outputSampleFormat_ = leftFormat;

    for (std::size_t band = 0; band < preset_.filters.size(); ++band)
    {
        const auto& filter = preset_.filters[band];
        if (!(filter.frequencyHz > 0.0) ||
            !(filter.frequencyHz < sampleRate * 0.5))
        {
            setError("InlineEQ preset filter frequency is outside the runtime Nyquist range");
            appendLog(
                "EQ gate rejected filter=%zu frequencyHz=%.9f sampleRate=%.9f",
                band, filter.frequencyHz, sampleRate);
            return false;
        }
    }

    InlineEqHeadroom::AnalysisResult headroom;
    std::string headroomError;
    if (!InlineEqHeadroom::analyzePreset(
            preset_, sampleRate, headroom, headroomError))
    {
        setError(headroomError.c_str());
        appendLog(
            "headroom analysis rejected preset error=%s",
            headroomError.c_str());
        return false;
    }

    appendLog(
        "headroom analyzed filterPeakDb=%.6f peakHz=%.6f "
        "presetPreampDb=%.6f modeledPeakDb=%.6f modeledHeadroomDb=%.6f "
        "recommendedPreampDb=%.6f recommendedHeadroomDb=%.6f",
        headroom.filterPeakDb,
        headroom.peakFrequencyHz,
        headroom.presetPreampDb,
        headroom.modeledPeakDb,
        headroom.modeledHeadroomDb,
        headroom.recommendedPreampDb,
        headroom.recommendedHeadroomDb);

    // Build the complete candidate locally. Nothing below is visible to the
    // realtime callback until publishPreparedParameterBank() succeeds.
    PreparedParameterBank prepared{};
    prepared.preampLinear = std::pow(10.0, preset_.preampDb / 20.0);
    prepared.filterCount = preset_.filters.size();
    prepared.sourceFnv1a64 = preset_.sourceFnv1a64;

    for (std::size_t band = 0; band < preset_.filters.size(); ++band)
    {
        const auto& filter = preset_.filters[band];

        if (!InlineEqFilterDesign::design(
                filter,
                sampleRate,
                prepared.filterDesignMode,
                prepared.coefficients[band]))
        {
            setError(
                "InlineEQ compatibility filter design failed");
            appendLog(
                "EQ gate rejected: filter design failed index=%zu mode=%s",
                band,
                InlineEqFilterDesign::modeName(
                    prepared.filterDesignMode));
            return false;
        }
    }
    prepared.filterStateSignature =
        computeFilterStateSignature(
            prepared.coefficients,
            prepared.filterCount);

    unsigned publishedBankIndex = 0;
    std::uint64_t publishedGeneration = 0;
    if (!publishPreparedParameterBank(
            prepared, publishedBankIndex, publishedGeneration))
    {
        setError("InlineEQ prepared parameter bank could not be published");
        appendLog("EQ gate rejected: prepared parameter bank was not published");
        return false;
    }

    committedParameterBank_ =
        prepared;
    committedParameterBank_.generation =
        publishedGeneration;
    committedParameterBankReady_ =
        true;
    committedParameterGeneration_ =
        publishedGeneration;
    previewActive_ = false;
    activePreviewSignature_ = 0;

    if (!configureCallbackTelemetry(sampleRate, bufferSize))
    {
        appendLog("EQ gate rejected: callback telemetry was not configured");
        return false;
    }

    if (!sampleRateGate_.publishPrepared(
            sampleRate))
    {
        setError(
            "InlineEQ sample-rate validity gate could not publish prepared rate");
        appendLog(
            "EQ gate rejected: prepared sample rate could not be published");
        return false;
    }

    eqBufferSize_ = bufferSize;
    eqReady_ = true;
    lastEqEnabled_ = isEqEnabled();

    appendLog(
        "EQ prepared preset=%s sampleRate=%.6f bufferSize=%ld "
        "preampDb=%.6f filters=%zu outputChannels=%ld,%ld "
        "outputEntries=%ld,%ld sampleType=%ld sampleTypeName=%s sampleBytes=%u "
        "filterMode=%s sourceFnv1a64=%016llX bank=%u generation=%llu "
        "filterStateSignature=%016llX",
        preset_.name.c_str(),
        sampleRate,
        bufferSize,
        preset_.preampDb,
        preset_.filters.size(),
        leftChannel,
        rightChannel,
        outputEntryL_,
        outputEntryR_,
        static_cast<long>(left.type),
        InlineEqSampleFormat::name(left.type),
        static_cast<unsigned>(outputSampleFormat_.bytesPerSample),
        InlineEqFilterDesign::modeName(
            prepared.filterDesignMode),
        static_cast<unsigned long long>(preset_.sourceFnv1a64),
        publishedBankIndex,
        static_cast<unsigned long long>(publishedGeneration),
        static_cast<unsigned long long>(
            prepared.filterStateSignature));
    return true;
}

bool YamahaA1InlineEQProxy::initializeShadowOutputBuffers(
    long bufferSize)
{
    if (bufferSize <= 0 ||
        !outputSampleFormat_.supported)
    {
        return false;
    }

    clearShadowOutputBuffers();

    const std::size_t bytes =
        InlineEqSampleFormat::bufferBytes(
            outputSampleFormat_,
            bufferSize);

    if (bytes == 0u)
        return false;

    constexpr std::size_t kShadowAlignment =
        64;

    for (std::size_t half = 0;
         half < 2;
         ++half)
    {
        shadowOutputLeft_[half] =
            static_cast<std::uint8_t*>(
                _aligned_malloc(
                    bytes,
                    kShadowAlignment));

        shadowOutputRight_[half] =
            static_cast<std::uint8_t*>(
                _aligned_malloc(
                    bytes,
                    kShadowAlignment));

        if (!shadowOutputLeft_[half] ||
            !shadowOutputRight_[half])
        {
            clearShadowOutputBuffers();
            return false;
        }

        std::memset(
            shadowOutputLeft_[half],
            0,
            bytes);
        std::memset(
            shadowOutputRight_[half],
            0,
            bytes);
    }

    shadowBufferFrames_ =
        bufferSize;
    shadowBufferBytes_ =
        bytes;
    return true;
}
void YamahaA1InlineEQProxy::clearShadowOutputBuffers()
{
    for (auto& half :
         shadowOutputLeft_)
    {
        if (half)
        {
            _aligned_free(
                half);
            half =
                nullptr;
        }
    }

    for (auto& half :
         shadowOutputRight_)
    {
        if (half)
        {
            _aligned_free(
                half);
            half =
                nullptr;
        }
    }

    shadowBufferFrames_ =
        0;
    shadowBufferBytes_ =
        0;
}

void YamahaA1InlineEQProxy::clearBackendOutputBuffer(
    long doubleBufferIndex)
{
    if (!buffersCreated_ ||
        doubleBufferIndex < 0 ||
        doubleBufferIndex > 1 ||
        eqBufferSize_ <= 0 ||
        shadowBufferBytes_ == 0u ||
        outputEntryL_ < 0 ||
        outputEntryR_ < 0)
    {
        return;
    }

    auto* left =
        static_cast<std::uint8_t*>(
            backendBufferInfos_[
                static_cast<std::size_t>(
                    outputEntryL_)]
                .buffers[
                    doubleBufferIndex]);

    auto* right =
        static_cast<std::uint8_t*>(
            backendBufferInfos_[
                static_cast<std::size_t>(
                    outputEntryR_)]
                .buffers[
                    doubleBufferIndex]);

    if (!left ||
        !right)
    {
        callbackCompletionState_.forceFault(
            InlineEqCallbackCompletion::FaultCode::CommitFailure);
        return;
    }

    std::memset(
        left,
        0,
        shadowBufferBytes_);
    std::memset(
        right,
        0,
        shadowBufferBytes_);
}
bool YamahaA1InlineEQProxy::selectedShadowBufferHasNonzero(
    long doubleBufferIndex) const
{
    if (doubleBufferIndex < 0 ||
        doubleBufferIndex > 1 ||
        eqBufferSize_ <= 0 ||
        shadowBufferFrames_ != eqBufferSize_ ||
        shadowBufferBytes_ == 0u)
    {
        return false;
    }

    const std::size_t half =
        static_cast<std::size_t>(
            doubleBufferIndex);

    const auto* left =
        shadowOutputLeft_[half];
    const auto* right =
        shadowOutputRight_[half];

    return
        InlineEqSampleFormat::bufferHasNonzeroBytes(
            left,
            shadowBufferBytes_) ||
        InlineEqSampleFormat::bufferHasNonzeroBytes(
            right,
            shadowBufferBytes_);
}
bool YamahaA1InlineEQProxy::commitOutputBuffer(
    long doubleBufferIndex,
    bool recordCallbackCounters)
{
    if (!eqReady_ ||
        doubleBufferIndex < 0 ||
        doubleBufferIndex > 1 ||
        eqBufferSize_ <= 0 ||
        !outputSampleFormat_.supported ||
        shadowBufferBytes_ == 0u ||
        outputEntryL_ < 0 ||
        outputEntryR_ < 0)
    {
        return false;
    }

    const std::size_t half =
        static_cast<std::size_t>(
            doubleBufferIndex);

    if (shadowBufferFrames_ !=
            eqBufferSize_ ||
        !shadowOutputLeft_[half] ||
        !shadowOutputRight_[half])
    {
        return false;
    }

    const auto* sourceLeft =
        shadowOutputLeft_[half];
    const auto* sourceRight =
        shadowOutputRight_[half];

    auto* destinationLeft =
        static_cast<std::uint8_t*>(
            backendBufferInfos_[
                static_cast<std::size_t>(
                    outputEntryL_)]
                .buffers[
                    doubleBufferIndex]);

    auto* destinationRight =
        static_cast<std::uint8_t*>(
            backendBufferInfos_[
                static_cast<std::size_t>(
                    outputEntryR_)]
                .buffers[
                    doubleBufferIndex]);

    if (!sourceLeft ||
        !sourceRight ||
        !destinationLeft ||
        !destinationRight)
    {
        return false;
    }

    const std::uint64_t commitStart =
        recordCallbackCounters
            ? beginCallbackTiming()
            : 0u;

#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
    if (recordCallbackCounters)
    {
        const bool backendPreCommitNonzero =
            InlineEqSampleFormat::bufferHasNonzeroBytes(
                destinationLeft,
                shadowBufferBytes_) ||
            InlineEqSampleFormat::bufferHasNonzeroBytes(
                destinationRight,
                shadowBufferBytes_);

        if (backendPreCommitNonzero)
        {
            callbackBackendPreCommitNonzeroBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }
    }
#endif

    const bool requestedEnabled =
        isEqEnabled();

    const InlineEqBypass::Decision bypass =
        InlineEqBypass::observeRequestedState(
            requestedEnabled,
            lastEqEnabled_);

    if (bypass.transitionObserved)
    {
        if (recordCallbackCounters)
        {
            callbackBypassTransitions_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }

        if (eqControl_)
        {
            InterlockedExchange(
                &eqControl_->appliedEnabled,
                requestedEnabled
                    ? 1
                    : 0);
        }
    }

    if (!bypass.processEq)
    {
        const std::size_t bytes =
            shadowBufferBytes_;

        std::memcpy(
            destinationLeft,
            sourceLeft,
            bytes);
        std::memcpy(
            destinationRight,
            sourceRight,
            bytes);

        if (recordCallbackCounters)
        {
            callbackBypassedBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }

        finishCommitTiming(
            commitStart);
        return true;
    }

    std::uint64_t sampleRateToken = 0;
    if (!sampleRateGate_.beginProcessing(
            sampleRateToken))
    {
        const std::size_t bytes =
            shadowBufferBytes_;

        std::memcpy(
            destinationLeft,
            sourceLeft,
            bytes);
        std::memcpy(
            destinationRight,
            sourceRight,
            bytes);

        if (recordCallbackCounters)
        {
            callbackStaleRateBypassedBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }

        finishCommitTiming(
            commitStart);
        return true;
    }

    unsigned bankIndex = 0;
    for (;;)
    {
        bankIndex =
            activeParameterBank_.load(
                std::memory_order_acquire);

        parameterBankReaders_[
            bankIndex]
            .fetch_add(
                1u,
                std::memory_order_acq_rel);

        if (bankIndex ==
            activeParameterBank_.load(
                std::memory_order_acquire))
        {
            break;
        }

        parameterBankReaders_[
            bankIndex]
            .fetch_sub(
                1u,
                std::memory_order_release);
    }

    const PreparedParameterBank& bank =
        parameterBanks_[
            bankIndex];

    bool stateResetRequired =
        bypass.resetState;

    if (lastAppliedParameterGeneration_ !=
        bank.generation)
    {
        if (lastAppliedParameterGeneration_ !=
            0)
        {
            if (lastAppliedFilterStateSignature_ !=
                    bank.filterStateSignature &&
                bank.resetStateOnGenerationChange)
            {
                stateResetRequired =
                    true;
            }

            if (recordCallbackCounters)
            {
                callbackBankSwitches_.fetch_add(
                    1u,
                    std::memory_order_relaxed);
            }
        }

        lastAppliedParameterGeneration_ =
            bank.generation;
        lastAppliedFilterStateSignature_ =
            bank.filterStateSignature;
    }

    if (stateResetRequired)
    {
        resetEqState();

        if (recordCallbackCounters)
        {
            callbackStateResets_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }
    }

#if !defined(_M_ARM64)
    const unsigned oldMxcsr =
        _mm_getcsr();
    _mm_setcsr(
        oldMxcsr |
        0x8040u);
#endif

#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
    bool sourceNonzero = false;
    bool outputDiffers = false;
#endif

    auto processFrame =
        [&](double dryLeft,
            double dryRight,
            double& processedLeft,
            double& processedRight) noexcept
    {
#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
        sourceNonzero =
            sourceNonzero ||
            dryLeft != 0.0 ||
            dryRight != 0.0;
#endif

        processedLeft =
            dryLeft *
            bank.preampLinear;

        processedRight =
            dryRight *
            bank.preampLinear;

        for (std::size_t bandIndex = 0;
             bandIndex < bank.filterCount;
             ++bandIndex)
        {
            processedLeft =
                processBiquad(
                    processedLeft,
                    bank.coefficients[
                        bandIndex],
                    eqState_[0][
                        bandIndex]);

            processedRight =
                processBiquad(
                    processedRight,
                    bank.coefficients[
                        bandIndex],
                    eqState_[1][
                        bandIndex]);
        }
    };

    // Preserve the accepted Yamaha Int32LSB execution shape without making it
    // a capability requirement. The descriptor test below identifies the
    // representation structurally; every other supported PCM representation
    // uses the generic byte adapter path.
    const bool nativeInt32LittleFastPath =
        outputSampleFormat_.encoding ==
            InlineEqSampleFormat::Encoding::SignedInteger &&
        outputSampleFormat_.endian ==
            InlineEqSampleFormat::Endian::Little &&
        outputSampleFormat_.bytesPerSample == 4u &&
        outputSampleFormat_.validBits == 32u &&
        !outputSampleFormat_.rightAligned;

    if (nativeInt32LittleFastPath)
    {
        const auto* intSourceLeft =
            reinterpret_cast<const std::int32_t*>(
                sourceLeft);
        const auto* intSourceRight =
            reinterpret_cast<const std::int32_t*>(
                sourceRight);
        auto* intDestinationLeft =
            reinterpret_cast<std::int32_t*>(
                destinationLeft);
        auto* intDestinationRight =
            reinterpret_cast<std::int32_t*>(
                destinationRight);

        constexpr double kInt32ToDouble =
            1.0 /
            2147483648.0;

        const auto encodeInt32 =
            [](double sample) noexcept -> std::int32_t
        {
            constexpr std::int32_t kMaximum =
                std::numeric_limits<std::int32_t>::max();
            constexpr std::int32_t kMinimum =
                std::numeric_limits<std::int32_t>::min();

            if (sample >= 1.0)
                return kMaximum;
            if (sample <= -1.0)
                return kMinimum;

            const double scaled =
                sample *
                2147483648.0;
            const double rounded =
                scaled >= 0.0
                    ? scaled + 0.5
                    : scaled - 0.5;
            const long long value =
                static_cast<long long>(
                    rounded);

            if (value >
                static_cast<long long>(
                    kMaximum))
            {
                return kMaximum;
            }

            if (value <
                static_cast<long long>(
                    kMinimum))
            {
                return kMinimum;
            }

            return
                static_cast<std::int32_t>(
                    value);
        };

        for (long frame = 0;
             frame < eqBufferSize_;
             ++frame)
        {
            const std::int32_t dryLeftInt =
                intSourceLeft[frame];
            const std::int32_t dryRightInt =
                intSourceRight[frame];

            double processedLeft = 0.0;
            double processedRight = 0.0;

            processFrame(
                static_cast<double>(
                    dryLeftInt) *
                    kInt32ToDouble,
                static_cast<double>(
                    dryRightInt) *
                    kInt32ToDouble,
                processedLeft,
                processedRight);

            const std::int32_t processedLeftInt =
                encodeInt32(
                    processedLeft);
            const std::int32_t processedRightInt =
                encodeInt32(
                    processedRight);

            intDestinationLeft[frame] =
                processedLeftInt;
            intDestinationRight[frame] =
                processedRightInt;

#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
            outputDiffers =
                outputDiffers ||
                processedLeftInt !=
                    dryLeftInt ||
                processedRightInt !=
                    dryRightInt;
#endif
        }
    }
    else
    {
        const std::size_t sampleBytes =
            static_cast<std::size_t>(
                outputSampleFormat_.bytesPerSample);

        for (long frame = 0;
             frame < eqBufferSize_;
             ++frame)
        {
            const std::size_t offset =
                static_cast<std::size_t>(
                    frame) *
                sampleBytes;

            const auto* dryLeftBytes =
                sourceLeft + offset;
            const auto* dryRightBytes =
                sourceRight + offset;

            auto* processedLeftBytes =
                destinationLeft + offset;
            auto* processedRightBytes =
                destinationRight + offset;

            const double dryLeft =
                InlineEqSampleFormat::decode(
                    outputSampleFormat_,
                    dryLeftBytes);
            const double dryRight =
                InlineEqSampleFormat::decode(
                    outputSampleFormat_,
                    dryRightBytes);

            double processedLeft = 0.0;
            double processedRight = 0.0;

            processFrame(
                dryLeft,
                dryRight,
                processedLeft,
                processedRight);

            InlineEqSampleFormat::encode(
                outputSampleFormat_,
                processedLeft,
                processedLeftBytes);
            InlineEqSampleFormat::encode(
                outputSampleFormat_,
                processedRight,
                processedRightBytes);

#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
            outputDiffers =
                outputDiffers ||
                std::memcmp(
                    processedLeftBytes,
                    dryLeftBytes,
                    sampleBytes) != 0 ||
                std::memcmp(
                    processedRightBytes,
                    dryRightBytes,
                    sampleBytes) != 0;
#endif
        }
    }

#if !defined(_M_ARM64)
    _mm_setcsr(
        oldMxcsr);
#endif

    if (!sampleRateGate_.processingTokenStillValid(
            sampleRateToken))
    {
        const std::size_t bytes =
            shadowBufferBytes_;

        std::memcpy(
            destinationLeft,
            sourceLeft,
            bytes);
        std::memcpy(
            destinationRight,
            sourceRight,
            bytes);

        resetEqState();

        if (recordCallbackCounters)
        {
            callbackStaleRateBypassedBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);
            callbackStateResets_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }
    }
#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
    else if (recordCallbackCounters)
    {
        callbackEqProcessedBlocks_.fetch_add(
            1u,
            std::memory_order_relaxed);

        if (sourceNonzero)
        {
            callbackSourceNonzeroBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }

        if (outputDiffers)
        {
            callbackEqChangedBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);
        }
    }
#endif

    parameterBankReaders_[
        bankIndex]
        .fetch_sub(
            1u,
            std::memory_order_release);

    finishCommitTiming(
        commitStart);
    return true;
}

bool YamahaA1InlineEQProxy::prepareInitialOutputBuffer()
{
    if (!buffersCreated_ ||
        !eqReady_)
    {
        return true;
    }

    clearBackendOutputBuffer(
        1);

    if (!commitOutputBuffer(
            1,
            false))
    {
        callbackCompletionState_.forceFault(
            InlineEqCallbackCompletion::FaultCode::CommitFailure);
        return false;
    }

    return true;
}

void YamahaA1InlineEQProxy::completeForwardedCallback(
    long doubleBufferIndex,
    ASIOBool directProcess,
    std::uint32_t threadToken)
{
    const auto decision =
        callbackCompletionState_.hostCallbackReturned(
            static_cast<int>(
                doubleBufferIndex),
            directProcess !=
                ASIOFalse,
            threadToken);

    switch (decision.action)
    {
    case InlineEqCallbackCompletion::CallbackReturnAction::CommitNow:
        callbackReturnCommitNow_.fetch_add(
            1u,
            std::memory_order_relaxed);
        break;

    case InlineEqCallbackCompletion::CallbackReturnAction::Deferred:
        callbackReturnDeferred_.fetch_add(
            1u,
            std::memory_order_relaxed);
        return;

    case InlineEqCallbackCompletion::CallbackReturnAction::AlreadyCommitted:
        callbackReturnAlreadyCommitted_.fetch_add(
            1u,
            std::memory_order_relaxed);
        return;

    case InlineEqCallbackCompletion::CallbackReturnAction::Fault:
    default:
        return;
    }

    if (!commitOutputBuffer(
            doubleBufferIndex,
            true))
    {
        callbackCompletionState_.forceFault(
            InlineEqCallbackCompletion::FaultCode::CommitFailure);
    }

    callbackCompletionState_.synchronousCommitFinished(
        static_cast<int>(
            doubleBufferIndex),
        threadToken);
}

ASIOError YamahaA1InlineEQProxy::createBuffers(
    ASIOBufferInfo* bufferInfos,
    long numChannels,
    long bufferSize,
    ASIOCallbacks* callbacks)
{
    appendLog(
        "createBuffers infos=%p numChannels=%ld bufferSize=%ld callbacks=%p",
        bufferInfos,
        numChannels,
        bufferSize,
        callbacks);

    if (!backend_ ||
        !bufferInfos ||
        !callbacks ||
        numChannels <= 0)
    {
        return ASE_InvalidParameter;
    }

    if (buffersCreated_)
        disposeBuffers();

    YamahaA1InlineEQProxy* expected =
        nullptr;

    if (!g_activeProxy.compare_exchange_strong(
            expected,
            this))
    {
        setError(
            "Another InlineEQ ASIO instance is active");
        appendLog(
            "createBuffers rejected: another active instance=%p",
            expected);
        return ASE_HWMalfunction;
    }

    ASIOSampleRate currentSampleRate =
        0.0;

    const ASIOError sampleRateRc =
        backend_->getSampleRate(
            &currentSampleRate);

    if ((sampleRateRc != ASE_OK &&
         sampleRateRc != ASE_SUCCESS) ||
        !preparePresetEq(
            static_cast<double>(
                currentSampleRate),
            bufferSize,
            bufferInfos,
            numChannels))
    {
        appendLog(
            "createBuffers rejected by EQ gate sampleRateRc=%ld sampleRate=%.6f error=%s",
            static_cast<long>(
                sampleRateRc),
            static_cast<double>(
                currentSampleRate),
            errorMessage_);

        YamahaA1InlineEQProxy* current =
            this;
        g_activeProxy.compare_exchange_strong(
            current,
            nullptr);
        return ASE_InvalidParameter;
    }

    if (!initializeShadowOutputBuffers(
            bufferSize))
    {
        setError(
            "InlineEQ could not allocate fixed selected-pair shadow buffers");

        YamahaA1InlineEQProxy* current =
            this;
        g_activeProxy.compare_exchange_strong(
            current,
            nullptr);
        return ASE_NoMemory;
    }

    callbackCompletionState_.reset();

    hostCallbacks_ =
        callbacks;

    backendBufferInfos_.assign(
        static_cast<std::size_t>(
            numChannels),
        ASIOBufferInfo{});

    for (long i = 0;
         i < numChannels;
         ++i)
    {
        const std::size_t entry =
            static_cast<std::size_t>(
                i);

        backendBufferInfos_[entry].isInput =
            bufferInfos[i].isInput;
        backendBufferInfos_[entry].channelNum =
            bufferInfos[i].channelNum;
        backendBufferInfos_[entry].buffers[0] =
            nullptr;
        backendBufferInfos_[entry].buffers[1] =
            nullptr;
    }

    const ASIOError rc =
        backend_->createBuffers(
            backendBufferInfos_.data(),
            numChannels,
            bufferSize,
            &backendCallbacks_);

    if (rc != ASE_OK &&
        rc != ASE_SUCCESS)
    {
        appendLog(
            "backend createBuffers failed rc=%ld",
            static_cast<long>(
                rc));

        hostCallbacks_ =
            nullptr;
        backendBufferInfos_.clear();
        clearShadowOutputBuffers();
        callbackCompletionState_.reset();
        eqReady_ =
            false;
        outputEntryL_ =
            -1;
        outputEntryR_ =
            -1;
        eqBufferSize_ =
            0;
        g_activeProxy.store(
            nullptr);
        return rc;
    }

    for (long i = 0;
         i < numChannels;
         ++i)
    {
        const std::size_t entry =
            static_cast<std::size_t>(
                i);

        if (i ==
            outputEntryL_)
        {
            bufferInfos[i].buffers[0] =
                shadowOutputLeft_[0];
            bufferInfos[i].buffers[1] =
                shadowOutputLeft_[1];
        }
        else if (i ==
                 outputEntryR_)
        {
            bufferInfos[i].buffers[0] =
                shadowOutputRight_[0];
            bufferInfos[i].buffers[1] =
                shadowOutputRight_[1];
        }
        else
        {
            bufferInfos[i].buffers[0] =
                backendBufferInfos_[entry]
                    .buffers[0];
            bufferInfos[i].buffers[1] =
                backendBufferInfos_[entry]
                    .buffers[1];
        }
    }

    const std::size_t selectedLeftEntry =
        static_cast<std::size_t>(
            outputEntryL_);

    const std::size_t selectedRightEntry =
        static_cast<std::size_t>(
            outputEntryR_);

    if (!backendBufferInfos_[
            selectedLeftEntry]
             .buffers[0] ||
        !backendBufferInfos_[
            selectedLeftEntry]
             .buffers[1] ||
        !backendBufferInfos_[
            selectedRightEntry]
             .buffers[0] ||
        !backendBufferInfos_[
            selectedRightEntry]
             .buffers[1])
    {
        appendLog(
            "backend selected output buffers are null");

        backend_->disposeBuffers();
        hostCallbacks_ =
            nullptr;
        backendBufferInfos_.clear();
        clearShadowOutputBuffers();
        callbackCompletionState_.reset();
        eqReady_ =
            false;
        outputEntryL_ =
            -1;
        outputEntryR_ =
            -1;
        eqBufferSize_ =
            0;

        YamahaA1InlineEQProxy* current =
            this;
        g_activeProxy.compare_exchange_strong(
            current,
            nullptr);
        return ASE_HWMalfunction;
    }

    buffersCreated_ =
        true;

    long inputLatency =
        0;
    long outputLatency =
        0;

    const ASIOError latRc =
        backend_->getLatencies(
            &inputLatency,
            &outputLatency);

    {
        std::lock_guard<std::mutex> guard(
            runtimeStatusMetadataMutex_);

        runtimeStatusMetadata_.streamActive =
            false;
        runtimeStatusMetadata_.sampleRate =
            static_cast<double>(
                currentSampleRate);
        runtimeStatusMetadata_.bufferSize =
            bufferSize;
        runtimeStatusMetadata_.inputLatency =
            (latRc == ASE_OK ||
             latRc == ASE_SUCCESS)
                ? inputLatency
                : 0;
        runtimeStatusMetadata_.outputLatency =
            (latRc == ASE_OK ||
             latRc == ASE_SUCCESS)
                ? outputLatency
                : 0;
        runtimeStatusMetadata_.outputChannelL =
            preset_.channels[0];
        runtimeStatusMetadata_.outputChannelR =
            preset_.channels[1];
        runtimeStatusMetadata_.outputEntryL =
            outputEntryL_;
        runtimeStatusMetadata_.outputEntryR =
            outputEntryR_;
        runtimeStatusMetadata_.sampleType =
            static_cast<long>(
                outputSampleFormat_.asioType);
    }

    if (!startLivePresetControl(
            static_cast<double>(
                currentSampleRate)))
    {
        appendLog(
            "createBuffers rejected: live preset control initialization failed");

        backend_->disposeBuffers();
        buffersCreated_ =
            false;
        hostCallbacks_ =
            nullptr;
        backendBufferInfos_.clear();
        clearShadowOutputBuffers();
        callbackCompletionState_.reset();
        eqReady_ =
            false;
        outputEntryL_ =
            -1;
        outputEntryR_ =
            -1;
        eqBufferSize_ =
            0;

        YamahaA1InlineEQProxy* current =
            this;
        g_activeProxy.compare_exchange_strong(
            current,
            nullptr);
        return ASE_HWMalfunction;
    }

    if (!startRuntimeStatusControl())
    {
        appendLog(
            "runtime status control unavailable; audio path remains active");
    }

    appendLog(
        "createBuffers shadowBridge=1 -> rc=%ld latencyRc=%ld inLatency=%ld outLatency=%ld",
        static_cast<long>(
            rc),
        static_cast<long>(
            latRc),
        inputLatency,
        outputLatency);

    return rc;
}

ASIOError YamahaA1InlineEQProxy::disposeBuffers()
{
    if (!backend_)
        return ASE_NotPresent;

    stopLivePresetControl();

    if (started_)
        stop();

    stopRuntimeStatusControl();

    ASIOError rc =
        ASE_OK;

    if (buffersCreated_)
    {
        rc =
            backend_->disposeBuffers();
    }

    appendLog(
        "disposeBuffers rc=%ld bridgeFaultCode=%u bridgeFaultCount=%llu",
        static_cast<long>(
            rc),
        static_cast<unsigned>(
            callbackCompletionState_.faultCode()),
        static_cast<unsigned long long>(
            callbackCompletionState_.faultCount()));

    buffersCreated_ =
        false;
    hostCallbacks_ =
        nullptr;
    backendBufferInfos_.clear();
    clearShadowOutputBuffers();
    callbackCompletionState_.reset();
    eqReady_ =
        false;
    sampleRateGate_.clear();
    outputEntryL_ =
        -1;
    outputEntryR_ =
        -1;
    outputSampleFormat_ =
        InlineEqSampleFormat::Format{};
    eqBufferSize_ =
        0;

    resetEqState();

    lastAppliedParameterGeneration_ =
        0;
    lastAppliedFilterStateSignature_ =
        0;

    committedParameterBank_ =
        PreparedParameterBank{};
    committedParameterBankReady_ =
        false;
    committedParameterGeneration_ =
        0;
    previewActive_ =
        false;
    activePreviewSignature_ =
        0;

    {
        std::lock_guard<std::mutex> guard(
            runtimeStatusMetadataMutex_);

        runtimeStatusMetadata_.streamActive =
            false;
        runtimeStatusMetadata_.bufferSize =
            0;
        runtimeStatusMetadata_.inputLatency =
            0;
        runtimeStatusMetadata_.outputLatency =
            0;
        runtimeStatusMetadata_.outputChannelL =
            -1;
        runtimeStatusMetadata_.outputChannelR =
            -1;
        runtimeStatusMetadata_.outputEntryL =
            -1;
        runtimeStatusMetadata_.outputEntryR =
            -1;
        runtimeStatusMetadata_.sampleType =
            -1;
    }

    YamahaA1InlineEQProxy* current =
        this;
    g_activeProxy.compare_exchange_strong(
        current,
        nullptr);

    return rc;
}

ASIOError YamahaA1InlineEQProxy::controlPanel()
{
    return backend_
        ? backend_->controlPanel()
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::future(
    long selector, void* opt)
{
    return backend_
        ? backend_->future(selector, opt)
        : ASE_NotPresent;
}

ASIOError YamahaA1InlineEQProxy::outputReady()
{
    if (!backend_)
        return ASE_NotPresent;

    const std::uint32_t threadToken =
        static_cast<std::uint32_t>(
            GetCurrentThreadId());

    const auto decision =
        callbackCompletionState_.beginOutputReady(
            threadToken);

    if (decision.action ==
        InlineEqCallbackCompletion::OutputReadyAction::Fault)
    {
        return ASE_InvalidMode;
    }

    if (decision.action ==
        InlineEqCallbackCompletion::OutputReadyAction::ForwardDirect)
    {
        callbackOutputReadyForwardDirect_.fetch_add(
            1u,
            std::memory_order_relaxed);
        return backend_->outputReady();
    }

    const long bufferIndex =
        static_cast<long>(
            decision.bufferIndex);

    const bool deferredCompletion =
        callbackCompletionState_.slotState(
            decision.bufferIndex) ==
        InlineEqCallbackCompletion::SlotState::Completing;

    if (deferredCompletion)
    {
        callbackOutputReadyDeferredCommit_.fetch_add(
            1u,
            std::memory_order_relaxed);
    }
    else
    {
        callbackOutputReadyActiveCommit_.fetch_add(
            1u,
            std::memory_order_relaxed);
    }

    if (!commitOutputBuffer(
            bufferIndex,
            true))
    {
        callbackCompletionState_.forceFault(
            InlineEqCallbackCompletion::FaultCode::CommitFailure);

        if (deferredCompletion)
        {
            callbackCompletionState_.deferredCommitFinished(
                decision.bufferIndex);
        }

        return ASE_HWMalfunction;
    }

    if (deferredCompletion)
    {
        // The data and IIR state are complete before backend outputReady().
        // If that backend call recursively issues the next callback, no
        // unresolved deferred slot remains.
        callbackCompletionState_.deferredCommitFinished(
            decision.bufferIndex);
    }

    // In the active-callback case beginOutputReady() changed the frame to
    // ActiveCommitted before the commit. This likewise permits a recursive
    // same-thread callback from backend outputReady().
    return backend_->outputReady();
}

void YamahaA1InlineEQProxy::BackendBufferSwitch(
    long doubleBufferIndex, ASIOBool directProcess)
{
    if (auto* proxy = g_activeProxy.load(std::memory_order_acquire))
        proxy->forwardBufferSwitch(doubleBufferIndex, directProcess);
}

void YamahaA1InlineEQProxy::BackendSampleRateDidChange(
    ASIOSampleRate sampleRate)
{
    if (auto* proxy = g_activeProxy.load(std::memory_order_acquire))
        proxy->forwardSampleRateDidChange(sampleRate);
}

long YamahaA1InlineEQProxy::BackendAsioMessage(
    long selector, long value, void* message, double* opt)
{
    if (auto* proxy = g_activeProxy.load(std::memory_order_acquire))
        return proxy->forwardAsioMessage(selector, value, message, opt);

    return 0;
}

ASIOTime* YamahaA1InlineEQProxy::BackendBufferSwitchTimeInfo(
    ASIOTime* params, long doubleBufferIndex, ASIOBool directProcess)
{
    if (auto* proxy = g_activeProxy.load(std::memory_order_acquire))
    {
        return proxy->forwardBufferSwitchTimeInfo(
            params, doubleBufferIndex, directProcess);
    }

    return params;
}

void YamahaA1InlineEQProxy::forwardBufferSwitch(
    long doubleBufferIndex,
    ASIOBool directProcess)
{
    ASIOCallbacks* callbacks =
        hostCallbacks_;

    if (!callbacks ||
        !callbacks->bufferSwitch)
    {
        return;
    }

    callbackBufferSwitchCalls_.fetch_add(
        1u,
        std::memory_order_relaxed);
    if (directProcess != ASIOFalse)
    {
        callbackDirectProcessTrue_.fetch_add(
            1u,
            std::memory_order_relaxed);
    }
    else
    {
        callbackDirectProcessFalse_.fetch_add(
            1u,
            std::memory_order_relaxed);
    }

    const std::uint64_t callbackStart =
        beginCallbackTiming();
    std::uint64_t hostStart = 0u;
    std::uint64_t hostEnd = 0u;

    const std::uint32_t threadToken =
        static_cast<std::uint32_t>(
            GetCurrentThreadId());

    const bool accepted =
        callbackCompletionState_.beginCallback(
            static_cast<int>(
                doubleBufferIndex),
            threadToken);

    if (accepted)
    {
        clearBackendOutputBuffer(
            doubleBufferIndex);

        hostStart =
            beginCallbackTiming();

        callbacks->bufferSwitch(
            doubleBufferIndex,
            directProcess);

        hostEnd =
            beginCallbackTiming();

#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
        const bool shadowPostCallbackNonzero =
            selectedShadowBufferHasNonzero(
                doubleBufferIndex);

        if (shadowPostCallbackNonzero)
        {
            callbackShadowPostCallbackNonzeroBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);

            if (callbackCompletionState_.slotState(
                    static_cast<int>(
                        doubleBufferIndex)) ==
                InlineEqCallbackCompletion::SlotState::ActiveCommitted)
            {
                callbackShadowPostActiveCommitNonzeroBlocks_.fetch_add(
                    1u,
                    std::memory_order_relaxed);
            }
        }

#endif

        completeForwardedCallback(
            doubleBufferIndex,
            directProcess,
            threadToken);
    }
    else if (doubleBufferIndex >= 0 &&
             doubleBufferIndex <= 1 &&
             callbackCompletionState_.slotState(
                 static_cast<int>(
                     doubleBufferIndex)) ==
                 InlineEqCallbackCompletion::SlotState::Idle)
    {
        // Fail closed only when this rejected half is not owned by an older
        // active frame. Never clear a slot another callback is still using.
        clearBackendOutputBuffer(
            doubleBufferIndex);
    }

    finishCallbackTiming(
        callbackStart,
        hostStart,
        hostEnd);
}

ASIOTime* YamahaA1InlineEQProxy::forwardBufferSwitchTimeInfo(
    ASIOTime* params,
    long doubleBufferIndex,
    ASIOBool directProcess)
{
    ASIOCallbacks* callbacks =
        hostCallbacks_;

    if (!callbacks)
        return params;

    callbackTimeInfoCalls_.fetch_add(
        1u,
        std::memory_order_relaxed);
    if (directProcess != ASIOFalse)
    {
        callbackDirectProcessTrue_.fetch_add(
            1u,
            std::memory_order_relaxed);
    }
    else
    {
        callbackDirectProcessFalse_.fetch_add(
            1u,
            std::memory_order_relaxed);
    }

    const std::uint64_t callbackStart =
        beginCallbackTiming();
    std::uint64_t hostStart = 0u;
    std::uint64_t hostEnd = 0u;

    const std::uint32_t threadToken =
        static_cast<std::uint32_t>(
            GetCurrentThreadId());

    ASIOTime* result =
        params;

    const bool accepted =
        callbackCompletionState_.beginCallback(
            static_cast<int>(
                doubleBufferIndex),
            threadToken);

    if (accepted)
    {
        clearBackendOutputBuffer(
            doubleBufferIndex);

        if (callbacks->bufferSwitchTimeInfo ||
            callbacks->bufferSwitch)
        {
            hostStart =
                beginCallbackTiming();

            if (callbacks->bufferSwitchTimeInfo)
            {
                result =
                    callbacks->bufferSwitchTimeInfo(
                        params,
                        doubleBufferIndex,
                        directProcess);
            }
            else
            {
                callbacks->bufferSwitch(
                    doubleBufferIndex,
                    directProcess);
            }

            hostEnd =
                beginCallbackTiming();
        }

#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
        const bool shadowPostCallbackNonzero =
            selectedShadowBufferHasNonzero(
                doubleBufferIndex);

        if (shadowPostCallbackNonzero)
        {
            callbackShadowPostCallbackNonzeroBlocks_.fetch_add(
                1u,
                std::memory_order_relaxed);

            if (callbackCompletionState_.slotState(
                    static_cast<int>(
                        doubleBufferIndex)) ==
                InlineEqCallbackCompletion::SlotState::ActiveCommitted)
            {
                callbackShadowPostActiveCommitNonzeroBlocks_.fetch_add(
                    1u,
                    std::memory_order_relaxed);
            }
        }

#endif

        completeForwardedCallback(
            doubleBufferIndex,
            directProcess,
            threadToken);
    }
    else if (doubleBufferIndex >= 0 &&
             doubleBufferIndex <= 1 &&
             callbackCompletionState_.slotState(
                 static_cast<int>(
                     doubleBufferIndex)) ==
                 InlineEqCallbackCompletion::SlotState::Idle)
    {
        clearBackendOutputBuffer(
            doubleBufferIndex);
    }

    finishCallbackTiming(
        callbackStart,
        hostStart,
        hostEnd);
    return result;
}

long YamahaA1InlineEQProxy::forwardAsioMessage(
    long selector, long value, void* message, double* opt)
{
    ASIOCallbacks* callbacks = hostCallbacks_;
    if (callbacks && callbacks->asioMessage)
        return callbacks->asioMessage(selector, value, message, opt);

    if (selector == kAsioEngineVersion)
        return 2;

    return 0;
}

void YamahaA1InlineEQProxy::forwardSampleRateDidChange(
    ASIOSampleRate sampleRate)
{
    // Atomic-only invalidation. No coefficient calculation, allocation,
    // logging or lifecycle work is performed from the backend callback.
    sampleRateGate_.observeSampleRateDidChange(
        static_cast<double>(
            sampleRate));

    ASIOCallbacks* callbacks = hostCallbacks_;
    if (callbacks && callbacks->sampleRateDidChange)
        callbacks->sampleRateDidChange(sampleRate);
}
