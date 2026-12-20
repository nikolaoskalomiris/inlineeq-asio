// C1 research host only, Windows build 20348+. Process loopback supplies
// real packets, NOT real graph placement. Never saves or plays any audio.
#include "C1Observation.h"
#include "ChromeTap.h"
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
    InlineEqApo::Diagnostic::ChromeTap tap;
    if (!tap.CheckChrome(pid)) return false;
    ComPtr<IMMDeviceEnumerator> devices;
    CHECK_HR(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices)));
    ComPtr<IMMDevice> device;
    CHECK_HR(devices->GetDevice(endpoint, &device));
    ComPtr<IMMEndpoint> ep;
    EDataFlow flow{};
    CHECK_HR(device.As(&ep));
    CHECK_HR(ep->GetDataFlow(&flow));
    if (flow != eRender || !tap.OnlySession(device.Get())) return false;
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

    CHECK_HR(tap.Open(raw));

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
    const HRESULT start = tap.Start();
    const bool captured = start == S_OK && InspectPackets(tap.capture.Get(), rt.Get(), counts);
    const auto stop = start == S_OK ? tap.Stop() : start;
    CHECK_HR(config->UnlockForProcess());
    CHECK_HR(stop);
    // Drop the diagnostic activation before enumerating active sessions again.
    tap.Close();
    query.Reset();
    const DWORD processWait = tap.ProcessWait();
    const bool targetOk = tap.OnlySession(device.Get());
    std::printf("LIVE_POST packet_check=%u process_wait=%lu expected_wait=%lu session_check=%u\n",
                unsigned(captured), processWait, static_cast<DWORD>(WAIT_TIMEOUT), unsigned(targetOk));
    return captured && processWait == WAIT_TIMEOUT && targetOk;
}
