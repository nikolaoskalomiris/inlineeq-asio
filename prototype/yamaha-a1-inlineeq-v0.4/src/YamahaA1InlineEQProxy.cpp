// Yamaha A1 Inline EQ Proxy v0.4 - fixed DT770 inline EQ gate
//
// Milestone purpose:
//   Prove that a minimal in-process ASIO shim between Potato A1 and the real
//   Yamaha Steinberg USB ASIO driver remains artifact-free at 96 kHz / 64 samples.
//
// This v0.3 build keeps the same zero-FIFO ASIO shim, then applies the exact
// DT770 L/R correction in-place after Potato fills the Yamaha output buffer and
// before the backend callback returns. Coefficients and state are double
// precision; the Yamaha ASIO boundary remains signed Int32LSB. No shared memory,
// worker thread, FIFO, or realtime logging exists.

#include "YamahaA1InlineEQProxy.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>

#include <objbase.h>
#include <immintrin.h>

const CLSID CLSID_YamahaA1InlineEQProxy = {
    0xa7c1d55b, 0x0c4f, 0x4f86,
    {0x9d, 0x8a, 0x6e, 0x2c, 0x20, 0xa9, 0xd6, 0x41}
};

namespace
{
std::atomic<long> g_objectCount{0};
std::atomic<long> g_serverLocks{0};
std::atomic<YamahaA1InlineEQProxy*> g_activeProxy{nullptr};
HMODULE g_module = nullptr;

constexpr wchar_t kAsioRegistryName[] = L"Yamaha A1 Inline EQ Proxy";
constexpr wchar_t kDescription[] = L"Yamaha A1 Inline EQ Proxy";
constexpr wchar_t kBackendExactName[] = L"Yamaha Steinberg USB ASIO";

void appendLog(const char* fmt, ...)
{
    char tempPath[MAX_PATH]{};
    if (!GetTempPathA(MAX_PATH, tempPath))
        return;

    std::string path = std::string(tempPath) + "Yamaha_A1_InlineEQ_Proxy_v0_4.log";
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

    return S_OK;
}

HRESULT unregisterDriver()
{
    const std::wstring clsid = clsidString(CLSID_YamahaA1InlineEQProxy);
    if (!clsid.empty())
    {
        const std::wstring clsidBase = L"CLSID\\" + clsid;
        RegDeleteTreeW(HKEY_CLASSES_ROOT, clsidBase.c_str());
    }

    const std::wstring asioKey =
        L"SOFTWARE\\ASIO\\" + std::wstring(kAsioRegistryName);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, asioKey.c_str());
    return S_OK;
}

bool queryString(HKEY key, const wchar_t* valueName, std::wstring& value)
{
    DWORD type = 0;
    DWORD bytes = 0;

    LONG rc = RegQueryValueExW(
        key, valueName, nullptr, &type, nullptr, &bytes);

    if (rc != ERROR_SUCCESS || type != REG_SZ || bytes < sizeof(wchar_t))
        return false;

    std::wstring buffer(bytes / sizeof(wchar_t), L'\0');

    rc = RegQueryValueExW(
        key, valueName, nullptr, &type,
        reinterpret_cast<BYTE*>(buffer.data()), &bytes);

    if (rc != ERROR_SUCCESS)
        return false;

    while (!buffer.empty() && buffer.back() == L'\0')
        buffer.pop_back();

    value = buffer;
    return !value.empty();
}

bool equalsInsensitive(const std::wstring& a, const std::wstring& b)
{
    return _wcsicmp(a.c_str(), b.c_str()) == 0;
}

bool findBackendClsid(CLSID& clsidOut, std::wstring& matchedKeyOut)
{
    HKEY asioRoot = nullptr;
    const LONG openRc = RegOpenKeyExW(
        HKEY_LOCAL_MACHINE, L"SOFTWARE\\ASIO", 0,
        KEY_READ | KEY_WOW64_64KEY, &asioRoot);

    if (openRc != ERROR_SUCCESS)
        return false;

    bool found = false;
    DWORD index = 0;

    for (;;)
    {
        wchar_t keyName[256]{};
        DWORD keyChars = static_cast<DWORD>(
            sizeof(keyName) / sizeof(keyName[0]));

        const LONG enumRc = RegEnumKeyExW(
            asioRoot, index++, keyName, &keyChars,
            nullptr, nullptr, nullptr, nullptr);

        if (enumRc == ERROR_NO_MORE_ITEMS)
            break;
        if (enumRc != ERROR_SUCCESS)
            continue;

        HKEY sub = nullptr;
        if (RegOpenKeyExW(
                asioRoot, keyName, 0, KEY_READ | KEY_WOW64_64KEY, &sub) !=
            ERROR_SUCCESS)
        {
            continue;
        }

        std::wstring description;
        std::wstring clsidText;
        const bool hasDescription =
            queryString(sub, L"Description", description);
        const bool hasClsid =
            queryString(sub, L"CLSID", clsidText);

        RegCloseKey(sub);

        const std::wstring keyNameString(keyName);

        if (!hasClsid)
            continue;

        if (!equalsInsensitive(keyNameString, kBackendExactName) &&
            !(hasDescription &&
              equalsInsensitive(description, kBackendExactName)))
        {
            continue;
        }

        CLSID parsed{};
        if (CLSIDFromString(clsidText.c_str(), &parsed) != S_OK)
            continue;

        if (IsEqualCLSID(parsed, CLSID_YamahaA1InlineEQProxy))
            continue;

        clsidOut = parsed;
        matchedKeyOut = keyNameString;
        found = true;
        break;
    }

    RegCloseKey(asioRoot);
    return found;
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
    return registerDriver();
}

extern "C" HRESULT __stdcall DllUnregisterServer()
{
    return unregisterDriver();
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
    closeEqControl();
    closeBackend();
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

bool YamahaA1InlineEQProxy::openBackend(void* sysHandle)
{
    closeBackend();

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

    std::wstring matchedKey;
    if (!findBackendClsid(backendClsid_, matchedKey))
    {
        setError("Yamaha Steinberg USB ASIO registry entry not found");
        appendLog("backend registry entry not found");
        closeBackend();
        return false;
    }

    const HRESULT createRc = CoCreateInstance(
        backendClsid_, nullptr, CLSCTX_INPROC_SERVER,
        backendClsid_, reinterpret_cast<void**>(&backend_));

    if (createRc != S_OK || !backend_)
    {
        setError("Could not instantiate Yamaha Steinberg USB ASIO");
        appendLog("CoCreateInstance backend failed hr=0x%08lX key=%ls",
                  static_cast<unsigned long>(createRc),
                  matchedKey.c_str());
        closeBackend();
        return false;
    }

    if (backend_->init(sysHandle) != ASIOTrue)
    {
        char backendError[256]{};
        backend_->getErrorMessage(backendError);
        setError(
            backendError[0] ? backendError :
                              "Yamaha Steinberg USB ASIO init failed");
        appendLog("backend init failed key=%ls error=%s",
                  matchedKey.c_str(), errorMessage_);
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

    appendLog(
        "backend opened key=%ls name=%s version=%ld "
        "srRc=%ld sr=%.6f bufRc=%ld min=%ld max=%ld pref=%ld gran=%ld "
        "channelsRc=%ld in=%ld out=%ld",
        matchedKey.c_str(),
        backendName,
        backend_->getDriverVersion(),
        static_cast<long>(srRc),
        static_cast<double>(sr),
        static_cast<long>(bufRc),
        minSize, maxSize, preferred, granularity,
        static_cast<long>(channelRc),
        inputs, outputs);

    setError("No error");
    return true;
}

void YamahaA1InlineEQProxy::closeBackend()
{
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
}

ASIOBool YamahaA1InlineEQProxy::init(void* sysHandle)
{
    appendLog("init this=%p sysHandle=%p", this, sysHandle);
    return openBackend(sysHandle) ? ASIOTrue : ASIOFalse;
}

void YamahaA1InlineEQProxy::getDriverName(char* name)
{
    if (name)
        std::strcpy(name, "Yamaha A1 Inline EQ Proxy");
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

    const ASIOError rc = backend_->start();
    started_ = (rc == ASE_OK || rc == ASE_SUCCESS);
    appendLog("start rc=%ld", static_cast<long>(rc));
    return rc;
}

ASIOError YamahaA1InlineEQProxy::stop()
{
    if (!backend_)
        return ASE_NotPresent;

    const ASIOError rc = backend_->stop();
    started_ = false;
    appendLog("stop rc=%ld", static_cast<long>(rc));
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
    return backend_
        ? backend_->canSampleRate(sampleRate)
        : ASE_NotPresent;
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
    return backend_
        ? backend_->setSampleRate(sampleRate)
        : ASE_NotPresent;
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
        eqControl_->reserved = 0;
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

YamahaA1InlineEQProxy::BiquadCoefficients
YamahaA1InlineEQProxy::makeBiquad(
    EqFilterType type, double gainDb, double freqHz,
    double sampleRate, double q)
{
    const double pi = 3.141592653589793238462643383279502884;
    const double A = std::pow(10.0, gainDb / 40.0);
    const double omega = 2.0 * pi * freqHz / sampleRate;
    const double sn = std::sin(omega);
    const double cs = std::cos(omega);

    // Exact Equalizer APO semantics for the supplied profile: all ten bands
    // specify Q (not BW/S). LSC/HSC use the 'C' form, so no corner-frequency
    // conversion is applied before this coefficient calculation.
    const double alpha = sn / (2.0 * q);
    const double beta = 2.0 * std::sqrt(A) * alpha;

    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a0 = 1.0;
    double a1 = 0.0;
    double a2 = 0.0;

    switch (type)
    {
    case EqFilterType::Peaking:
        b0 = 1.0 + alpha * A;
        b1 = -2.0 * cs;
        b2 = 1.0 - alpha * A;
        a0 = 1.0 + alpha / A;
        a1 = -2.0 * cs;
        a2 = 1.0 - alpha / A;
        break;

    case EqFilterType::LowShelf:
        b0 = A * ((A + 1.0) - (A - 1.0) * cs + beta);
        b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cs);
        b2 = A * ((A + 1.0) - (A - 1.0) * cs - beta);
        a0 = (A + 1.0) + (A - 1.0) * cs + beta;
        a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cs);
        a2 = (A + 1.0) + (A - 1.0) * cs - beta;
        break;

    case EqFilterType::HighShelf:
        b0 = A * ((A + 1.0) + (A - 1.0) * cs + beta);
        b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cs);
        b2 = A * ((A + 1.0) + (A - 1.0) * cs - beta);
        a0 = (A + 1.0) - (A - 1.0) * cs + beta;
        a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cs);
        a2 = (A + 1.0) - (A - 1.0) * cs - beta;
        break;
    }

    BiquadCoefficients result{};
    result.b0 = b0 / a0;
    result.b1 = b1 / a0;
    result.b2 = b2 / a0;
    result.a1 = a1 / a0;
    result.a2 = a2 / a0;
    return result;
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

std::int32_t YamahaA1InlineEQProxy::doubleToInt32(double sample)
{
    // Full-scale signed Int32 normalization. Saturate explicitly at the final
    // hardware boundary. The -5.8 dB profile preamp supplies the intended EQ
    // headroom; saturation is only a final safety guard.
    if (sample >= 1.0)
        return INT32_MAX;
    if (sample <= -1.0)
        return INT32_MIN;

    const double scaled = sample * 2147483648.0;
    const double rounded = scaled >= 0.0 ? scaled + 0.5 : scaled - 0.5;
    const long long value = static_cast<long long>(rounded);

    if (value > INT32_MAX)
        return INT32_MAX;
    if (value < INT32_MIN)
        return INT32_MIN;
    return static_cast<std::int32_t>(value);
}

void YamahaA1InlineEQProxy::resetEqState()
{
    for (auto& channel : eqState_)
        for (auto& band : channel)
            band = BiquadState{};
}

bool YamahaA1InlineEQProxy::prepareDt770Eq(
    double sampleRate, long bufferSize,
    const ASIOBufferInfo* bufferInfos, long numChannels)
{
    eqReady_ = false;
    outputEntryL_ = -1;
    outputEntryR_ = -1;
    eqBufferSize_ = 0;
    resetEqState();

    // First production gate is deliberately exact. Do not silently run this
    // profile at a different rate until that state has been explicitly tested.
    if (std::fabs(sampleRate - 96000.0) > 0.01)
    {
        setError("DT770 inline EQ requires exactly 96 kHz");
        appendLog("EQ gate rejected sampleRate=%.6f", sampleRate);
        return false;
    }

    for (long i = 0; i < numChannels; ++i)
    {
        if (bufferInfos[i].isInput != ASIOFalse)
            continue;
        if (bufferInfos[i].channelNum == 0)
            outputEntryL_ = i;
        else if (bufferInfos[i].channelNum == 1)
            outputEntryR_ = i;
    }

    if (outputEntryL_ < 0 || outputEntryR_ < 0)
    {
        setError("DT770 inline EQ requires Yamaha output channels 0 and 1");
        appendLog("EQ gate rejected outputs Lentry=%ld Rentry=%ld",
                  outputEntryL_, outputEntryR_);
        return false;
    }

    ASIOChannelInfo left{};
    left.channel = 0;
    left.isInput = ASIOFalse;
    ASIOChannelInfo right{};
    right.channel = 1;
    right.isInput = ASIOFalse;

    const ASIOError leftRc = backend_->getChannelInfo(&left);
    const ASIOError rightRc = backend_->getChannelInfo(&right);
    if ((leftRc != ASE_OK && leftRc != ASE_SUCCESS) ||
        (rightRc != ASE_OK && rightRc != ASE_SUCCESS) ||
        left.type != ASIOSTInt32LSB || right.type != ASIOSTInt32LSB)
    {
        setError("DT770 inline EQ requires ASIOSTInt32LSB stereo output");
        appendLog(
            "EQ gate rejected channelInfo leftRc=%ld leftType=%ld rightRc=%ld rightType=%ld",
            static_cast<long>(leftRc), static_cast<long>(left.type),
            static_cast<long>(rightRc), static_cast<long>(right.type));
        return false;
    }

    preampLinear_ = std::pow(10.0, -5.8 / 20.0);

    // Exact DT770.txt profile supplied by the owner.
    eqCoeffs_[0] = makeBiquad(EqFilterType::Peaking,   -9.9,    47.0, sampleRate, 0.29);
    eqCoeffs_[1] = makeBiquad(EqFilterType::LowShelf,   5.5,   105.0, sampleRate, 0.71);
    eqCoeffs_[2] = makeBiquad(EqFilterType::Peaking,    7.0,   207.0, sampleRate, 1.50);
    eqCoeffs_[3] = makeBiquad(EqFilterType::Peaking,   -0.7,   970.0, sampleRate, 2.00);
    eqCoeffs_[4] = makeBiquad(EqFilterType::Peaking,   -2.6,  2600.0, sampleRate, 1.70);
    eqCoeffs_[5] = makeBiquad(EqFilterType::HighShelf,  1.0,  3000.0, sampleRate, 0.35);
    eqCoeffs_[6] = makeBiquad(EqFilterType::Peaking,    5.0,  3650.0, sampleRate, 1.50);
    eqCoeffs_[7] = makeBiquad(EqFilterType::Peaking,   -4.5,  6000.0, sampleRate, 1.40);
    eqCoeffs_[8] = makeBiquad(EqFilterType::Peaking,   -6.0, 10000.0, sampleRate, 1.70);
    eqCoeffs_[9] = makeBiquad(EqFilterType::HighShelf, -4.0, 10000.0, sampleRate, 0.71);

    eqBufferSize_ = bufferSize;
    eqReady_ = true;
    lastEqEnabled_ = isEqEnabled();

    appendLog(
        "EQ prepared profile=DT770 sampleRate=%.0f bufferSize=%ld "
        "preampDb=-5.8 outputEntries=%ld,%ld sampleType=%ld",
        sampleRate, bufferSize, outputEntryL_, outputEntryR_,
        static_cast<long>(left.type));
    return true;
}

void YamahaA1InlineEQProxy::processOutputBuffer(long doubleBufferIndex)
{
    if (!eqReady_ || doubleBufferIndex < 0 || doubleBufferIndex > 1 ||
        eqBufferSize_ <= 0 || outputEntryL_ < 0 || outputEntryR_ < 0)
    {
        return;
    }

    const bool enabled = isEqEnabled();
    if (!enabled)
    {
        lastEqEnabled_ = false;
        return;
    }

    // When re-enabling after bypass, restart the IIR state from zero. This
    // avoids reviving stale state accumulated before the A/B bypass interval.
    if (!lastEqEnabled_)
    {
        resetEqState();
        lastEqEnabled_ = true;
    }

    auto* left = static_cast<std::int32_t*>(
        backendBufferInfos_[static_cast<std::size_t>(outputEntryL_)]
            .buffers[doubleBufferIndex]);
    auto* right = static_cast<std::int32_t*>(
        backendBufferInfos_[static_cast<std::size_t>(outputEntryR_)]
            .buffers[doubleBufferIndex]);

    if (!left || !right)
        return;

#if !defined(_M_ARM64)
    const unsigned oldMxcsr = _mm_getcsr();
    _mm_setcsr(oldMxcsr | 0x8040u); // FTZ + DAZ, matching Equalizer APO RT policy.
#endif

    constexpr double kInt32ToDouble = 1.0 / 2147483648.0;

    for (long frame = 0; frame < eqBufferSize_; ++frame)
    {
        double l = static_cast<double>(left[frame]) * kInt32ToDouble * preampLinear_;
        double r = static_cast<double>(right[frame]) * kInt32ToDouble * preampLinear_;

        for (std::size_t band = 0; band < kEqBandCount; ++band)
        {
            l = processBiquad(l, eqCoeffs_[band], eqState_[0][band]);
            r = processBiquad(r, eqCoeffs_[band], eqState_[1][band]);
        }

        left[frame] = doubleToInt32(l);
        right[frame] = doubleToInt32(r);
    }

#if !defined(_M_ARM64)
    _mm_setcsr(oldMxcsr);
#endif
}

ASIOError YamahaA1InlineEQProxy::createBuffers(
    ASIOBufferInfo* bufferInfos, long numChannels,
    long bufferSize, ASIOCallbacks* callbacks)
{
    appendLog(
        "createBuffers infos=%p numChannels=%ld bufferSize=%ld callbacks=%p",
        bufferInfos, numChannels, bufferSize, callbacks);

    if (!backend_ || !bufferInfos || !callbacks || numChannels <= 0)
        return ASE_InvalidParameter;

    if (buffersCreated_)
        disposeBuffers();

    YamahaA1InlineEQProxy* expected = nullptr;
    if (!g_activeProxy.compare_exchange_strong(expected, this))
    {
        setError("Another Yamaha A1 Inline EQ Proxy instance is active");
        appendLog("createBuffers rejected: another active instance=%p", expected);
        return ASE_HWMalfunction;
    }

    ASIOSampleRate currentSampleRate = 0.0;
    const ASIOError sampleRateRc = backend_->getSampleRate(&currentSampleRate);
    if ((sampleRateRc != ASE_OK && sampleRateRc != ASE_SUCCESS) ||
        !prepareDt770Eq(static_cast<double>(currentSampleRate), bufferSize,
                        bufferInfos, numChannels))
    {
        appendLog(
            "createBuffers rejected by EQ gate sampleRateRc=%ld sampleRate=%.6f error=%s",
            static_cast<long>(sampleRateRc),
            static_cast<double>(currentSampleRate), errorMessage_);
        YamahaA1InlineEQProxy* current = this;
        g_activeProxy.compare_exchange_strong(current, nullptr);
        return ASE_InvalidParameter;
    }

    hostCallbacks_ = callbacks;
    backendBufferInfos_.assign(
        static_cast<size_t>(numChannels), ASIOBufferInfo{});

    for (long i = 0; i < numChannels; ++i)
    {
        backendBufferInfos_[static_cast<size_t>(i)].isInput =
            bufferInfos[i].isInput;
        backendBufferInfos_[static_cast<size_t>(i)].channelNum =
            bufferInfos[i].channelNum;
        backendBufferInfos_[static_cast<size_t>(i)].buffers[0] = nullptr;
        backendBufferInfos_[static_cast<size_t>(i)].buffers[1] = nullptr;
    }

    const ASIOError rc = backend_->createBuffers(
        backendBufferInfos_.data(), numChannels,
        bufferSize, &backendCallbacks_);

    if (rc != ASE_OK && rc != ASE_SUCCESS)
    {
        appendLog("backend createBuffers failed rc=%ld", static_cast<long>(rc));
        hostCallbacks_ = nullptr;
        backendBufferInfos_.clear();
        eqReady_ = false;
        outputEntryL_ = -1;
        outputEntryR_ = -1;
        eqBufferSize_ = 0;
        g_activeProxy.store(nullptr);
        return rc;
    }

    for (long i = 0; i < numChannels; ++i)
    {
        bufferInfos[i].buffers[0] =
            backendBufferInfos_[static_cast<size_t>(i)].buffers[0];
        bufferInfos[i].buffers[1] =
            backendBufferInfos_[static_cast<size_t>(i)].buffers[1];
    }

    buffersCreated_ = true;

    long inputLatency = 0;
    long outputLatency = 0;
    const ASIOError latRc =
        backend_->getLatencies(&inputLatency, &outputLatency);

    appendLog(
        "createBuffers -> rc=%ld latencyRc=%ld inLatency=%ld outLatency=%ld",
        static_cast<long>(rc),
        static_cast<long>(latRc),
        inputLatency,
        outputLatency);

    return rc;
}

ASIOError YamahaA1InlineEQProxy::disposeBuffers()
{
    if (!backend_)
        return ASE_NotPresent;

    if (started_)
        stop();

    ASIOError rc = ASE_OK;
    if (buffersCreated_)
        rc = backend_->disposeBuffers();

    appendLog("disposeBuffers rc=%ld", static_cast<long>(rc));

    buffersCreated_ = false;
    hostCallbacks_ = nullptr;
    backendBufferInfos_.clear();
    eqReady_ = false;
    outputEntryL_ = -1;
    outputEntryR_ = -1;
    eqBufferSize_ = 0;
    insideHostCallback_ = false;
    pendingOutputReady_ = false;
    resetEqState();

    YamahaA1InlineEQProxy* current = this;
    g_activeProxy.compare_exchange_strong(current, nullptr);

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

    if (insideHostCallback_)
    {
        pendingOutputReady_ = true;
        return ASE_OK;
    }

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
    long doubleBufferIndex, ASIOBool directProcess)
{
    ASIOCallbacks* callbacks = hostCallbacks_;
    if (!callbacks || !callbacks->bufferSwitch)
        return;

    pendingOutputReady_ = false;
    insideHostCallback_ = true;
    callbacks->bufferSwitch(doubleBufferIndex, directProcess);
    insideHostCallback_ = false;

    processOutputBuffer(doubleBufferIndex);

    if (pendingOutputReady_)
    {
        pendingOutputReady_ = false;
        backend_->outputReady();
    }
}

ASIOTime* YamahaA1InlineEQProxy::forwardBufferSwitchTimeInfo(
    ASIOTime* params, long doubleBufferIndex, ASIOBool directProcess)
{
    ASIOCallbacks* callbacks = hostCallbacks_;
    if (!callbacks)
        return params;

    pendingOutputReady_ = false;
    insideHostCallback_ = true;

    ASIOTime* result = params;
    if (callbacks->bufferSwitchTimeInfo)
        result = callbacks->bufferSwitchTimeInfo(
            params, doubleBufferIndex, directProcess);
    else if (callbacks->bufferSwitch)
        callbacks->bufferSwitch(doubleBufferIndex, directProcess);

    insideHostCallback_ = false;

    processOutputBuffer(doubleBufferIndex);

    if (pendingOutputReady_)
    {
        pendingOutputReady_ = false;
        backend_->outputReady();
    }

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
    ASIOCallbacks* callbacks = hostCallbacks_;
    if (callbacks && callbacks->sampleRateDidChange)
        callbacks->sampleRateDidChange(sampleRate);
}
