#include "BackendInstanceGuard.h"
#include "BackendSelection.h"
#include "BufferSizePolicy.h"

#include "asiosys.h"
#include "asio.h"

#include <array>
#include <iomanip>
#include <iostream>
#include <string>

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

bool ok(
    ASIOError value)
{
    return value == ASE_OK ||
           value == ASE_SUCCESS;
}

std::string utf8(
    const std::wstring& value)
{
    if (value.empty())
        return {};

    const int bytes =
        WideCharToMultiByte(
            CP_UTF8,
            0,
            value.data(),
            static_cast<int>(
                value.size()),
            nullptr,
            0,
            nullptr,
            nullptr);

    if (bytes <= 0)
        return {};

    std::string result(
        static_cast<std::size_t>(
            bytes),
        '\0');

    WideCharToMultiByte(
        CP_UTF8,
        0,
        value.data(),
        static_cast<int>(
            value.size()),
        result.data(),
        bytes,
        nullptr,
        nullptr);

    return result;
}

std::string clsidText(
    REFCLSID clsid)
{
    wchar_t text[64]{};
    const int count =
        StringFromGUID2(
            clsid,
            text,
            static_cast<int>(
                sizeof(text) /
                sizeof(text[0])));

    if (count <= 1)
        return {};

    return utf8(
        std::wstring(text));
}

struct CandidateRate
{
    long hz;
};

constexpr std::array<CandidateRate, 6> kCandidateRates = {{
    {44100},
    {48000},
    {88200},
    {96000},
    {176400},
    {192000}
}};

const char* supportText(
    InlineEqStreamConfig::ConstraintSupport support)
{
    return InlineEqStreamConfig::constraintSupportText(
        support);
}
} // namespace

int wmain()
{
    std::cout
        << "SAMPLE_RATE_PROBE_MODE=READ_ONLY_CAPABILITY\n"
        << "SAMPLE_RATE_PROBE_CALLS_SET_SAMPLE_RATE=0\n"
        << "SAMPLE_RATE_PROBE_CALLS_START=0\n"
        << "SAMPLE_RATE_PROBE_CALLS_CREATE_BUFFERS=0\n"
        << "SAMPLE_RATE_PROBE_CALLS_CONTROL_PANEL=0\n";

    InlineEqBackend::BackendSelection selection;
    std::string selectionError;
    if (!InlineEqBackend::resolveConfiguredBackend(
            kInlineEqProxyClsid,
            selection,
            selectionError))
    {
        std::cerr
            << "SAMPLE_RATE_CAPABILITY_ERROR="
            << selectionError
            << "\n";
        return 20;
    }

    std::cout
        << "BACKEND_CONFIGURED_NAME="
        << utf8(
               selection.configuredName)
        << "\n"
        << "BACKEND_REGISTRY_KEY="
        << utf8(
               selection.registryKey)
        << "\n"
        << "BACKEND_DESCRIPTION="
        << utf8(
               selection.description)
        << "\n"
        << "BACKEND_CLSID="
        << clsidText(
               selection.clsid)
        << "\n";

    InlineEqBackendInstanceGuard::Guard guard;
    std::string guardError;
    if (!guard.tryAcquire(
            guardError))
    {
        std::cerr
            << "SAMPLE_RATE_CAPABILITY_ERROR="
            << guardError
            << "\n";
        return 21;
    }

    // Use the conventional single-threaded apartment used by common
    // Windows ASIO hosts. The production proxy tolerates a pre-existing STA
    // host apartment via RPC_E_CHANGED_MODE; this standalone probe must not
    // force MTA because some vendor ASIO COM classes reject their ASIO
    // interface when activated from MTA.
    const HRESULT coRc =
        CoInitialize(
            nullptr);

    std::cout
        << "SAMPLE_RATE_CAPABILITY_COM_APARTMENT=STA\n"
        << "SAMPLE_RATE_CAPABILITY_COM_INIT_HRESULT="
        << static_cast<unsigned long>(
               coRc)
        << "\n";

    if (FAILED(coRc))
    {
        return 22;
    }

    HWND owner =
        CreateWindowExW(
            WS_EX_TOOLWINDOW,
            L"STATIC",
            L"InlineEQ sample-rate capability probe owner",
            WS_OVERLAPPED,
            0,
            0,
            1,
            1,
            nullptr,
            nullptr,
            GetModuleHandleW(nullptr),
            nullptr);

    if (!owner)
    {
        std::cerr
            << "SAMPLE_RATE_CAPABILITY_OWNER_WINDOW_ERROR="
            << GetLastError()
            << "\n";
        CoUninitialize();
        return 23;
    }

    IASIO* driver =
        nullptr;

    const HRESULT createRc =
        CoCreateInstance(
            selection.clsid,
            nullptr,
            CLSCTX_INPROC_SERVER,
            selection.clsid,
            reinterpret_cast<void**>(
                &driver));

    if (FAILED(createRc) ||
        !driver)
    {
        std::cerr
            << "SAMPLE_RATE_CAPABILITY_CREATE_HRESULT="
            << static_cast<unsigned long>(
                   createRc)
            << "\n"
            << "SAMPLE_RATE_CAPABILITY_CREATE_HRESULT_HEX=0x"
            << std::hex
            << std::uppercase
            << static_cast<unsigned long>(
                   createRc)
            << std::dec
            << "\n";

        if (createRc == E_NOINTERFACE)
        {
            std::cerr
                << "SAMPLE_RATE_CAPABILITY_CREATE_CLASSIFICATION=E_NOINTERFACE\n";
        }

        DestroyWindow(owner);
        CoUninitialize();
        return 24;
    }

    if (driver->init(owner) !=
        ASIOTrue)
    {
        char errorText[256]{};
        driver->getErrorMessage(
            errorText);

        std::cerr
            << "SAMPLE_RATE_CAPABILITY_INIT_ERROR="
            << errorText
            << "\n";

        driver->Release();
        DestroyWindow(owner);
        CoUninitialize();
        return 25;
    }

    char driverName[128]{};
    driver->getDriverName(
        driverName);

    std::cout
        << "BACKEND_DRIVER_NAME="
        << driverName
        << "\n";

    ASIOSampleRate currentRate =
        0.0;
    const ASIOError currentRateRc =
        driver->getSampleRate(
            &currentRate);

    std::cout
        << "CURRENT_SAMPLE_RATE_RC="
        << static_cast<long>(
               currentRateRc)
        << "\n";

    if (ok(currentRateRc))
    {
        std::cout
            << std::fixed
            << std::setprecision(6)
            << "CURRENT_SAMPLE_RATE="
            << static_cast<double>(
                   currentRate)
            << "\n";
    }

    long minSize = 0;
    long maxSize = 0;
    long preferredSize = 0;
    long granularity = 0;

    const ASIOError bufferRc =
        driver->getBufferSize(
            &minSize,
            &maxSize,
            &preferredSize,
            &granularity);

    std::cout
        << "BUFFER_SIZE_RC="
        << static_cast<long>(
               bufferRc)
        << "\n";

    if (ok(bufferRc))
    {
        std::cout
            << "BUFFER_MIN="
            << minSize
            << "\n"
            << "BUFFER_MAX="
            << maxSize
            << "\n"
            << "BUFFER_PREFERRED="
            << preferredSize
            << "\n"
            << "BUFFER_GRANULARITY="
            << granularity
            << "\n"
            << "BUFFER_TARGET_COUNT="
            << InlineEqStreamConfig::kTargetBufferSizes.size()
            << "\n";

        for (const long target :
             InlineEqStreamConfig::kTargetBufferSizes)
        {
            const auto support =
                InlineEqStreamConfig::classifyBufferSizeFromAsioConstraints(
                    target,
                    minSize,
                    maxSize,
                    preferredSize,
                    granularity);

            std::cout
                << "BUFFER_TARGET_"
                << target
                << "_CURRENT_CONSTRAINT="
                << supportText(
                       support)
                << "\n";
        }
    }

    long inputs = 0;
    long outputs = 0;

    const ASIOError channelsRc =
        driver->getChannels(
            &inputs,
            &outputs);

    std::cout
        << "CHANNELS_RC="
        << static_cast<long>(
               channelsRc)
        << "\n";

    if (ok(channelsRc))
    {
        std::cout
            << "INPUT_CHANNELS="
            << inputs
            << "\n"
            << "OUTPUT_CHANNELS="
            << outputs
            << "\n";
    }

    for (const auto& candidate :
         kCandidateRates)
    {
        const ASIOError rc =
            driver->canSampleRate(
                static_cast<ASIOSampleRate>(
                    candidate.hz));

        std::cout
            << "RATE_"
            << candidate.hz
            << "_RC="
            << static_cast<long>(
                   rc)
            << "\n"
            << "RATE_"
            << candidate.hz
            << "_SUPPORTED="
            << (ok(rc) ? 1 : 0)
            << "\n";
    }

    driver->Release();
    DestroyWindow(owner);
    CoUninitialize();

    std::cout
        << "SAMPLE_RATE_CAPABILITY_PROBE=PASS\n"
        << "BUFFER_SIZE_CAPABILITY_PROBE=PASS\n";
    return 0;
}
