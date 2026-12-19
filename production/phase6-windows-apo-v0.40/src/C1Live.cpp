// C1 research host only, Windows build 20348+. Process loopback supplies
// real packets, NOT real graph placement. Never saves or plays any audio.
#include "C1Observation.h"
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wrl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>
#include <vector>

using namespace Microsoft::WRL;
using InlineEqApo::C1::Record;
HRESULT WrapLiveMix(const WAVEFORMATEX*, IAudioMediaType**);

namespace
{
#define CHECK_HR(expr) do { const auto code = (expr); if (code != S_OK) { \
    std::printf("LIVE_ERROR %s hr=0x%08lX\n", #expr, static_cast<unsigned long>(code)); return false; } } while (false)

class Activation final : public RuntimeClass<RuntimeClassFlags<ClassicCom>,
    IActivateAudioInterfaceCompletionHandler, FtmBase>
{
public:
    HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HRESULT result = E_PENDING;
    ComPtr<IAudioClient> client;
    ~Activation() { if (done) CloseHandle(done); }
    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* operation) override
    {
        ComPtr<IUnknown> activatedObject;
        HRESULT activated = E_FAIL;
        result = operation->GetActivateResult(&activated, &activatedObject);
        if (result == S_OK) result = activated;
        if (result == S_OK) result = activatedObject ? activatedObject.As(&client) : E_POINTER;
        SetEvent(done);
        return S_OK;
    }
};

// Require the named process to be the only active session at this endpoint.
// This does not identify a browser tab or constrain process-loopback to one device.
bool CheckTarget(IMMDevice* device, DWORD pid)
{
    ComPtr<IAudioSessionManager2> manager;
    CHECK_HR(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                             reinterpret_cast<void**>(manager.GetAddressOf())));
    ComPtr<IAudioSessionEnumerator> list;
    CHECK_HR(manager->GetSessionEnumerator(&list));
    int count = 0, matched = 0;
    CHECK_HR(list->GetCount(&count));
    for (int i = 0; i < count; ++i)
    {
        ComPtr<IAudioSessionControl> entry;
        CHECK_HR(list->GetSession(i, &entry));
        AudioSessionState state{};
        CHECK_HR(entry->GetState(&state));
        if (state != AudioSessionStateActive) continue;
        ComPtr<IAudioSessionControl2> control;
        CHECK_HR(entry.As(&control));
        DWORD actual = 0;
        CHECK_HR(control->GetProcessId(&actual));
        if (actual != pid)
        {
            std::printf("LIVE_TARGET unexpected_active_pid=%lu expected=%lu\n", actual, pid);
            return false;
        }
        ++matched;
    }
    std::printf("LIVE_TARGET active_matches=%d pid=%lu\n", matched, pid);
    return matched == 1;
}

bool InspectPackets(IAudioCaptureClient* capture, IAudioProcessingObjectRT* rt, Record& counts)
{
    // Bound a packet to one second; allocate scratch only before processing.
    std::vector<float> output(size_t(counts.rate) * counts.channels);
    const auto deadline = GetTickCount64() + 4500;
    UINT32 gaps = 0, nonzero = 0;
    while (GetTickCount64() < deadline && counts.validFrames + counts.silentFrames < 2ull * counts.rate)
    {
        UINT32 pending = 0;
        CHECK_HR(capture->GetNextPacketSize(&pending));
        if (!pending) { Sleep(2); continue; }
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        CHECK_HR(capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr));
        const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
        if (counts.calls && (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)) ++gaps;
        if (!frames || frames > counts.rate || (!silent && !data))
        {
            capture->ReleaseBuffer(frames);
            return false;
        }
        const auto bytes = size_t(frames) * sizeof(float) * counts.channels;
        APO_CONNECTION_PROPERTY input{reinterpret_cast<UINT_PTR>(data), frames,
            silent ? BUFFER_SILENT : BUFFER_VALID, APO_CONNECTION_PROPERTY_SIGNATURE};
        APO_CONNECTION_PROPERTY out{reinterpret_cast<UINT_PTR>(output.data()), 0,
            BUFFER_INVALID, APO_CONNECTION_PROPERTY_SIGNATURE};
        auto* src = &input;
        auto* dst = &out;
        std::memset(output.data(), 0xcd, bytes);
        rt->APOProcess(1, &src, 1, &dst);
        const bool equal = out.u32BufferFlags == (silent ? BUFFER_SILENT : BUFFER_VALID) &&
            out.u32ValidFrameCount == frames && out.pBuffer == reinterpret_cast<UINT_PTR>(output.data()) &&
            (silent || std::memcmp(data, output.data(), bytes) == 0);
        CHECK_HR(capture->ReleaseBuffer(frames));
        if (!equal) { std::puts("LIVE_PACKET_MISMATCH"); return false; }
        ++counts.calls;
        if (silent) counts.silentFrames += frames;
        else
        {
            counts.validFrames += frames;
            if (std::any_of(output.begin(), output.begin() + size_t(frames) * counts.channels,
                    [](float x) { return std::isfinite(x) && std::abs(x) > 0.00001f; })) ++nonzero;
        }
        SecureZeroMemory(output.data(), bytes);
    }
    counts.signalBlocks = nonzero;
    std::printf("LIVE_INPUT packets=%llu valid=%llu silent=%llu nonzero_packets=%u midstream_gaps=%u\n",
                counts.calls, counts.validFrames, counts.silentFrames, nonzero, gaps);
    return !gaps && nonzero && counts.validFrames >= counts.rate &&
           counts.validFrames + counts.silentFrames >= 2ull * counts.rate;
}
}

bool LiveChrome(IClassFactory* factory, REFCLSID clsid, DWORD pid, const wchar_t* endpoint, Record& counts)
{
    std::unique_ptr<void, decltype(&CloseHandle)> process(
        OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid), CloseHandle);
    wchar_t image[MAX_PATH]{};
    DWORD size = ARRAYSIZE(image);
    if (!process || !QueryFullProcessImageNameW(process.get(), 0, image, &size)) return false;
    const auto* slash = std::wcsrchr(image, L'\\');
    if (!slash || _wcsicmp(slash + 1, L"chrome.exe")) return false;
    ComPtr<IMMDeviceEnumerator> devices;
    CHECK_HR(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices)));
    ComPtr<IMMDevice> device;
    CHECK_HR(devices->GetDevice(endpoint, &device));
    ComPtr<IMMEndpoint> ep;
    EDataFlow flow{};
    CHECK_HR(device.As(&ep));
    CHECK_HR(ep->GetDataFlow(&flow));
    if (flow != eRender || !CheckTarget(device.Get(), pid)) return false;
    ComPtr<IAudioClient> query;
    CHECK_HR(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                             reinterpret_cast<void**>(query.GetAddressOf())));
    WAVEFORMATEX* raw = nullptr;
    CHECK_HR(query->GetMixFormat(&raw));
    std::unique_ptr<WAVEFORMATEX, decltype(&CoTaskMemFree)> mix(raw, CoTaskMemFree);
    InlineEqApo::LinearAudioFormat fmt{};
    if (!InlineEqApo::ParseLinearFormat(raw, fmt) || fmt.tag != WAVE_FORMAT_IEEE_FLOAT ||
        fmt.containerBits != 32 || fmt.channels > 32 || fmt.rate < 8000) return false;
    counts.channels = fmt.channels;
    counts.rate = fmt.rate;
    std::printf("LIVE_HOST_PID=%lu CHROME_TREE_PID=%lu mix_reference=%ls float32/%u/%u NATIVE_GRAPH=NOT_TESTED\n",
        GetCurrentProcessId(), pid, endpoint, counts.rate, counts.channels);

    AUDIOCLIENT_ACTIVATION_PARAMS parameters{};
    parameters.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    parameters.ProcessLoopbackParams.TargetProcessId = pid;
    parameters.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
    PROPVARIANT args{};
    args.vt = VT_BLOB;
    args.blob = {sizeof(parameters), reinterpret_cast<BYTE*>(&parameters)};
    auto callback = Make<Activation>();
    if (!callback || !callback->done) return false;
    ComPtr<IActivateAudioInterfaceAsyncOperation> operation;
    CHECK_HR(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient),
                                        &args, callback.Get(), &operation));
    if (WaitForSingleObject(callback->done, 5000) != WAIT_OBJECT_0) return false;
    CHECK_HR(callback->result);
    auto& client = callback->client;
    CHECK_HR(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM, 1000000, 0, raw, nullptr));
    ComPtr<IAudioCaptureClient> capture;
    CHECK_HR(client->GetService(IID_PPV_ARGS(&capture)));

    ComPtr<IAudioProcessingObject> apo;
    ComPtr<IAudioProcessingObjectConfiguration> config;
    ComPtr<IAudioProcessingObjectRT> rt;
    CHECK_HR(factory->CreateInstance(nullptr, IID_PPV_ARGS(&apo)));
    CHECK_HR(apo.As(&config));
    CHECK_HR(apo.As(&rt));
    APOInitSystemEffects init{};
    init.APOInit = {sizeof(init), clsid}; // no fake engine-selected mode or endpoint
    CHECK_HR(apo->Initialize(sizeof(init), reinterpret_cast<BYTE*>(&init)));
    ComPtr<IAudioMediaType> type;
    CHECK_HR(WrapLiveMix(raw, &type));
    APO_CONNECTION_DESCRIPTOR in{APO_CONNECTION_BUFFER_TYPE_ALLOCATED, 0, counts.rate,
                                  type.Get(), APO_CONNECTION_DESCRIPTOR_SIGNATURE};
    auto out = in;
    auto* pi = &in;
    auto* po = &out;
    CHECK_HR(config->LockForProcess(1, &pi, 1, &po));
    const HRESULT start = client->Start();
    const bool captured = start == S_OK && InspectPackets(capture.Get(), rt.Get(), counts);
    const auto stop = start == S_OK ? client->Stop() : start;
    CHECK_HR(config->UnlockForProcess());
    CHECK_HR(stop);
    // Drop the diagnostic activation before enumerating active sessions again.
    capture.Reset();
    client.Reset();
    operation.Reset();
    callback.Reset();
    query.Reset();
    const DWORD processWait = WaitForSingleObject(process.get(), 0);
    const bool targetOk = CheckTarget(device.Get(), pid);
    std::printf("LIVE_POST packet_check=%u process_wait=%lu expected_wait=%lu session_check=%u\n",
                unsigned(captured), processWait, static_cast<DWORD>(WAIT_TIMEOUT), unsigned(targetOk));
    return captured && processWait == WAIT_TIMEOUT && targetOk;
}
