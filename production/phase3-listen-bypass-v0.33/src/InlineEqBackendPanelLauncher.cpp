#include "BackendCatalog.h"
#include "BackendInstanceGuard.h"
#include "BackendPanelLifetime.h"

#include "asiosys.h"
#include "asio.h"

#include <cwctype>
#include <string>
#include <vector>

#include <unknwn.h>
#include <windows.h>

namespace
{
constexpr CLSID kInlineEqProxyClsid = {
    0x2cf1e84c, 0x3ac5, 0x4a4d,
    {0x9b, 0x9f, 0x7c, 0x39, 0xda, 0x21, 0xe8, 0x01}
};

struct IASIO : public IUnknown
{
    virtual ASIOBool init(void* sysHandle) = 0;
    virtual void getDriverName(char* name) = 0;
    virtual long getDriverVersion() = 0;
    virtual void getErrorMessage(char* string) = 0;
    virtual ASIOError start() = 0;
    virtual ASIOError stop() = 0;
    virtual ASIOError getChannels(long* numInputChannels, long* numOutputChannels) = 0;
    virtual ASIOError getLatencies(long* inputLatency, long* outputLatency) = 0;
    virtual ASIOError getBufferSize(long* minSize, long* maxSize,
                                    long* preferredSize, long* granularity) = 0;
    virtual ASIOError canSampleRate(ASIOSampleRate sampleRate) = 0;
    virtual ASIOError getSampleRate(ASIOSampleRate* sampleRate) = 0;
    virtual ASIOError setSampleRate(ASIOSampleRate sampleRate) = 0;
    virtual ASIOError getClockSources(ASIOClockSource* clocks, long* numSources) = 0;
    virtual ASIOError setClockSource(long reference) = 0;
    virtual ASIOError getSamplePosition(ASIOSamples* sPos, ASIOTimeStamp* tStamp) = 0;
    virtual ASIOError getChannelInfo(ASIOChannelInfo* info) = 0;
    virtual ASIOError createBuffers(ASIOBufferInfo* bufferInfos, long numChannels,
                                    long bufferSize, ASIOCallbacks* callbacks) = 0;
    virtual ASIOError disposeBuffers() = 0;
    virtual ASIOError controlPanel() = 0;
    virtual ASIOError future(long selector, void* opt) = 0;
    virtual ASIOError outputReady() = 0;
};

enum ExitCode
{
    ExitSuccess = 0,
    ExitInvalidArguments = 20,
    ExitBackendMissing = 21,
    ExitBackendBusy = 22,
    ExitComInitFailed = 23,
    ExitOwnerWindowFailed = 24,
    ExitBackendCreateFailed = 25,
    ExitBackendInitFailed = 26,
    ExitControlPanelFailed = 27
};

std::wstring trim(
    const wchar_t* text)
{
    std::wstring result =
        text ? text : L"";

    std::size_t first = 0;
    while (first < result.size() &&
           std::iswspace(result[first]))
    {
        ++first;
    }

    std::size_t last =
        result.size();

    while (last > first &&
           std::iswspace(result[last - 1]))
    {
        --last;
    }

    result =
        result.substr(
            first,
            last - first);

    if (result.size() >= 2 &&
        result.front() == L'"' &&
        result.back() == L'"')
    {
        result =
            result.substr(
                1,
                result.size() - 2);
    }

    return result;
}

void showError(
    HWND owner,
    const std::wstring& message)
{
    MessageBoxW(
        owner,
        message.c_str(),
        L"InlineEQ ASIO Hardware Panel",
        MB_OK | MB_ICONERROR);
}

std::wstring backendName(
    const InlineEqBackendCatalog::BackendDescriptor& backend)
{
    if (!backend.description.empty())
        return backend.description;

    if (!backend.registryKey.empty())
        return backend.registryKey;

    return backend.clsidText;
}
} // namespace

int WINAPI wWinMain(
    HINSTANCE,
    HINSTANCE,
    PWSTR commandLine,
    int)
{
    const std::wstring clsidText =
        trim(commandLine);

    CLSID requested{};
    if (clsidText.empty() ||
        CLSIDFromString(
            const_cast<wchar_t*>(
                clsidText.c_str()),
            &requested) != S_OK)
    {
        showError(
            nullptr,
            L"InlineEQ hardware-panel launcher received an invalid backend CLSID.");
        return ExitInvalidArguments;
    }

    std::vector<
        InlineEqBackendCatalog::BackendDescriptor>
        backends;

    std::string catalogError;
    if (!InlineEqBackendCatalog::enumerateInstalledBackends(
            kInlineEqProxyClsid,
            backends,
            catalogError))
    {
        showError(
            nullptr,
            L"InlineEQ could not enumerate the installed 64-bit ASIO catalog.");
        return ExitBackendMissing;
    }

    const InlineEqBackendCatalog::BackendDescriptor*
        backend = nullptr;

    for (const auto& candidate :
         backends)
    {
        if (IsEqualCLSID(
                candidate.clsid,
                requested))
        {
            backend = &candidate;
            break;
        }
    }

    if (!backend)
    {
        showError(
            nullptr,
            L"The selected ASIO backend is no longer installed.");
        return ExitBackendMissing;
    }

    InlineEqBackendInstanceGuard::Guard
        backendGuard;

    std::string guardError;
    if (!backendGuard.tryAcquire(
            guardError))
    {
        showError(
            nullptr,
            L"Close the allocated InlineEQ stream or the already-open hardware panel before opening this ASIO device panel.");
        return ExitBackendBusy;
    }

    const HRESULT coRc =
        CoInitializeEx(
            nullptr,
            COINIT_APARTMENTTHREADED);

    if (FAILED(coRc))
    {
        showError(
            nullptr,
            L"COM initialization for the ASIO hardware-panel helper failed.");
        return ExitComInitFailed;
    }

    HWND owner =
        CreateWindowExW(
            WS_EX_TOOLWINDOW,
            L"STATIC",
            L"InlineEQ ASIO hardware-panel owner",
            WS_OVERLAPPED,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            1,
            1,
            nullptr,
            nullptr,
            GetModuleHandleW(nullptr),
            nullptr);

    if (!owner)
    {
        showError(
            nullptr,
            L"InlineEQ could not create the hardware-panel owner window.");
        CoUninitialize();
        return ExitOwnerWindowFailed;
    }

    IASIO* driver = nullptr;

    const HRESULT createRc =
        CoCreateInstance(
            requested,
            nullptr,
            CLSCTX_INPROC_SERVER,
            requested,
            reinterpret_cast<void**>(
                &driver));

    if (FAILED(createRc) ||
        !driver)
    {
        std::wstring message =
            L"InlineEQ could not instantiate the selected ASIO backend: ";
        message +=
            backendName(*backend);

        showError(
            owner,
            message);

        DestroyWindow(owner);
        CoUninitialize();
        return ExitBackendCreateFailed;
    }

    if (driver->init(owner) !=
        ASIOTrue)
    {
        char errorText[256]{};
        driver->getErrorMessage(
            errorText);

        std::wstring message =
            L"The selected ASIO backend could not initialize for its hardware panel.";

        if (errorText[0] != '\0')
        {
            const int count =
                MultiByteToWideChar(
                    CP_ACP,
                    0,
                    errorText,
                    -1,
                    nullptr,
                    0);

            if (count > 1)
            {
                std::wstring detail(
                    static_cast<std::size_t>(
                        count),
                    L'\0');

                MultiByteToWideChar(
                    CP_ACP,
                    0,
                    errorText,
                    -1,
                    detail.data(),
                    count);

                if (!detail.empty() &&
                    detail.back() == L'\0')
                {
                    detail.pop_back();
                }

                message += L"\n\n";
                message += detail;
            }
        }

        showError(
            owner,
            message);

        driver->Release();
        DestroyWindow(owner);
        CoUninitialize();
        return ExitBackendInitFailed;
    }

    const ASIOError panelRc =
        driver->controlPanel();

    // ASIO controlPanel() is not guaranteed to be modal. Some drivers return
    // immediately and keep a modeless vendor window alive. Hold the backend
    // object and pump this STA until any same-process visible panel closes.
    const bool observedModelessPanel =
        InlineEqBackendPanelLifetime::waitForPanelWindows(
            owner);

    if (!observedModelessPanel &&
        panelRc != ASE_OK &&
        panelRc != ASE_SUCCESS)
    {
        showError(
            owner,
            panelRc == ASE_NotPresent
                ? L"The selected ASIO backend reports that no hardware control panel is available."
                : L"The selected ASIO backend rejected controlPanel().");

        driver->Release();
        DestroyWindow(owner);
        CoUninitialize();
        return ExitControlPanelFailed;
    }

    driver->Release();
    DestroyWindow(owner);
    CoUninitialize();
    return ExitSuccess;
}
