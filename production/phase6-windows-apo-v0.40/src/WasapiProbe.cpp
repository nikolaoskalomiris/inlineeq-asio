// Diagnostic client only, never linked into the APO. No default endpoint,
// registration, service control, module polling, or exclusive opens.
#include "LinearAudioFormat.h"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>

namespace
{
using Microsoft::WRL::ComPtr;
using InlineEqApo::LinearAudioFormat;
static_assert(AUDCLNT_SHAREMODE_SHARED == 0 && AUDCLNT_SHAREMODE_EXCLUSIVE == 1);

// A fresh activation per command, exactly one format, no retry/fallback. An
// exclusive query is informational only and never initializes the device.
template<class Client>
HRESULT CheckFormat(Client& client, WAVEFORMATEX* mix, bool exclusiveQuery, const char*& stage)
{
    stage = "IsFormatSupported";
    if (exclusiveQuery)
        return client.IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE, mix, nullptr);
    WAVEFORMATEX* closest = nullptr;
    const HRESULT hr = client.IsFormatSupported(AUDCLNT_SHAREMODE_SHARED, mix, &closest);
    CoTaskMemFree(closest);
    if (hr != S_OK) return hr; // S_FALSE is not an exact match.
    stage = "Initialize";
    return client.Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 1000000, 0, mix, nullptr);
}

// Only called with a validated linear mix. For a nonzero speaker mask Windows
// orders channels by increasing bit, so a present FL/FR pair is always first.
// Direct-out multichannel has no known pair. Don't guess, or excite LFE.
bool CanRender(const LinearAudioFormat& f)
{
    if (f.rate < 8000 || f.validBits < 8) return false;
    if (f.channels == 1) return !f.mask || f.mask == SPEAKER_FRONT_CENTER;
    constexpr DWORD frontPair = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    return (f.channels == 2 && !f.mask) || (f.mask & frontPair) == frontPair;
}

// Diagnostic signal only (|value| < .008), NOT a general DSP sample converter.
// Windows PCM is little-endian, valid bits left-aligned. Eight-bit PCM is biased.
void WriteToneSample(BYTE* dest, double value, const LinearAudioFormat& f)
{
    if (f.tag == WAVE_FORMAT_IEEE_FLOAT)
    {
        if (f.containerBits == 64) std::memcpy(dest, &value, sizeof(value));
        else
        {
            const float sample = static_cast<float>(value);
            std::memcpy(dest, &sample, sizeof(sample));
        }
        return;
    }
    const auto scaled = std::lround(value * (1u << (f.validBits - 1)));
    UINT32 packed = static_cast<UINT32>(scaled) << (f.containerBits - f.validBits);
    if (f.containerBits == 8) packed += 128;
    std::memcpy(dest, &packed, f.containerBits / 8u);
}

// One second of nominal -42 dBFS, 997 Hz, 10 ms fades. The absolute position
// keeps phase continuous across arbitrary WASAPI buffer splits.
void Fill(BYTE* data, UINT32 start, UINT32 frames, const LinearAudioFormat& f)
{
    const auto width = f.containerBits / 8u;
    if (f.channels > 2)
        std::memset(data, f.containerBits == 8 ? 0x80 : 0, size_t(frames) * f.stride);
    for (UINT32 i = 0; i < frames; ++i, data += f.stride)
    {
        const UINT32 pos = start + i;
        const double edge = (std::min)(pos, static_cast<UINT32>(f.rate - 1u - pos)) * 100.0 / f.rate;
        const double value = 0.00794328 * (std::min)(1.0, edge) *
            std::sin(6.283185307179586 * 997.0 * pos / f.rate);
        WriteToneSample(data, value, f);
        if (f.channels > 1) std::memcpy(data + width, data, width);
    }
}

template<class Client, class Renderer>
HRESULT Render(Client& client, Renderer& renderer, const LinearAudioFormat& format, UINT32& written)
{
    written = 0;
    if (!CanRender(format)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
    UINT32 capacity = 0;
    HRESULT hr = client.GetBufferSize(&capacity);
    if (hr != S_OK || !capacity) return hr == S_OK ? E_UNEXPECTED : hr;
    bool started = false;
    bool drained = false;
    const auto deadline = GetTickCount64() + 5000;
    while (GetTickCount64() < deadline)
    {
        UINT32 pending = 0;
        hr = client.GetCurrentPadding(&pending);
        if (hr != S_OK) break;
        if (pending > capacity) { hr = E_UNEXPECTED; break; }
        if (written == format.rate && !pending) { drained = true; break; }
        const auto frames = (std::min)(capacity - pending, static_cast<UINT32>(format.rate - written));
        if (!frames) { Sleep(1); continue; }
        BYTE* data = nullptr;
        hr = renderer.GetBuffer(frames, &data);
        if (hr != S_OK) break;
        if (!data) { renderer.ReleaseBuffer(0, 0); hr = E_POINTER; break; }
        Fill(data, written, frames, format);
        hr = renderer.ReleaseBuffer(frames, 0);
        if (hr != S_OK) break;
        written += frames;
        if (!started)
        {
            hr = client.Start();
            if (hr != S_OK) break;
            started = true;
        }
    }
    if (started)
    {
        const auto stop = client.Stop();
        if (hr == S_OK) hr = stop;
    }
    if (hr != S_OK) return hr;
    return drained && written == format.rate ? S_OK : HRESULT_FROM_WIN32(ERROR_TIMEOUT);
}

// Informational before the check opens its own stream. Never request a period
// change. Engine scheduling period is neither processing time nor path latency.
void ReportPeriods(IAudioClient2* client, const WAVEFORMATEX* mix)
{
    ComPtr<IAudioClient3> engine;
    HRESULT hr = client->QueryInterface(IID_PPV_ARGS(&engine));
    if (hr != S_OK)
    {
        std::printf("ENGINE_PERIOD unavailable hr=0x%08lX\n", static_cast<unsigned long>(hr));
        return;
    }
    UINT32 current = 0;
    WAVEFORMATEX* actual = nullptr;
    hr = engine->GetCurrentSharedModeEnginePeriod(&actual, &current);
    if (hr == S_OK && actual && actual->nSamplesPerSec && current)
        std::printf("ENGINE_CURRENT rate=%lu frames=%u period_ms=%.4f\n", actual->nSamplesPerSec,
                    current, 1000.0 * current / actual->nSamplesPerSec);
    else std::printf("ENGINE_CURRENT unknown hr=0x%08lX\n", static_cast<unsigned long>(hr));
    CoTaskMemFree(actual);
    UINT32 normal = 0, quantum = 0, minimum = 0, maximum = 0;
    hr = engine->GetSharedModeEnginePeriod(mix, &normal, &quantum, &minimum, &maximum);
    if (hr == S_OK)
        std::printf("MIX_PERIOD_FRAMES default=%u fundamental=%u min=%u max=%u\n",
                    normal, quantum, minimum, maximum);
    else std::printf("MIX_PERIOD_FRAMES unknown hr=0x%08lX\n", static_cast<unsigned long>(hr));
}

HRESULT Run(IMMDevice* device, bool exclusiveQuery, bool play, AUDIO_STREAM_CATEGORY category,
            const char*& stage)
{
    stage = "ActiveRenderEndpoint";
    ComPtr<IMMEndpoint> endpoint;
    EDataFlow flow{};
    HRESULT hr = device->QueryInterface(IID_PPV_ARGS(&endpoint));
    if (hr != S_OK) return hr;
    hr = endpoint->GetDataFlow(&flow);
    if (hr != S_OK || flow != eRender) return hr == S_OK ? E_INVALIDARG : hr;
    DWORD state = 0;
    hr = device->GetState(&state);
    if (hr != S_OK || state != DEVICE_STATE_ACTIVE) return hr == S_OK ? AUDCLNT_E_DEVICE_INVALIDATED : hr;
    stage = "Activate";
    ComPtr<IAudioClient2> client;
    hr = device->Activate(__uuidof(IAudioClient2), CLSCTX_ALL, nullptr,
                          reinterpret_cast<void**>(client.GetAddressOf()));
    if (hr != S_OK) return hr;
    if (!exclusiveQuery)
    {
        AudioClientProperties props{};
        props.cbSize = sizeof(props);
        props.bIsOffload = FALSE;
        props.eCategory = category;
        stage = "SetClientProperties";
        hr = client->SetClientProperties(&props);
        if (hr != S_OK) return hr;
    }
    stage = "GetMixFormat";
    WAVEFORMATEX* raw = nullptr;
    hr = client->GetMixFormat(&raw);
    std::unique_ptr<WAVEFORMATEX, decltype(&CoTaskMemFree)> mix(raw, CoTaskMemFree);
    if (hr != S_OK) return hr;
    stage = "ValidateLinearMix";
    LinearAudioFormat fmt{};
    if (!InlineEqApo::ParseLinearFormat(mix.get(), fmt)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
    std::printf("MIX tag=%u valid=%u container=%u rate=%lu channels=%u mask=0x%08lX\n",
        fmt.tag, fmt.validBits, fmt.containerBits, fmt.rate, fmt.channels, fmt.mask);
    stage = "DiagnosticRouting";
    if (play && !CanRender(fmt)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
    if (!exclusiveQuery && !play) ReportPeriods(client.Get(), mix.get());
    hr = CheckFormat(*client.Get(), mix.get(), exclusiveQuery, stage);
    if (hr != S_OK || !play) return hr;
    stage = "GetRenderService";
    ComPtr<IAudioRenderClient> renderer;
    hr = client->GetService(IID_PPV_ARGS(&renderer));
    if (hr != S_OK) return hr;
    UINT32 written = 0;
    stage = "RenderAndDrain";
    hr = Render(*client.Get(), *renderer.Get(), fmt, written);
    std::printf("RELEASED_FRAMES=%u/%lu\n", written, fmt.rate);
    return hr;
}

// An offline spy exercises the same paths without COM activation or playback.
struct FakeClient
{
    int queryMode = -1, openMode = -1;
    HRESULT queryResult = S_OK, releaseResult = S_OK, stopResult = S_OK;
    bool started = false, stopped = false;
    BYTE samples[2 * sizeof(float) * 257]{};
    HRESULT IsFormatSupported(AUDCLNT_SHAREMODE mode, WAVEFORMATEX*, WAVEFORMATEX** closest)
    {
        queryMode = mode;
        return (mode == AUDCLNT_SHAREMODE_SHARED) == (closest != nullptr) ? queryResult : E_POINTER;
    }
    HRESULT Initialize(AUDCLNT_SHAREMODE mode, DWORD, REFERENCE_TIME, REFERENCE_TIME,
                       WAVEFORMATEX*, const GUID*) { openMode = mode; return S_OK; }
    HRESULT GetBufferSize(UINT32* size) { *size = 257; return S_OK; }
    HRESULT GetCurrentPadding(UINT32* padding) { *padding = 0; return S_OK; }
    HRESULT GetBuffer(UINT32 n, BYTE** data)
    { *data = samples; return n <= 257 ? S_OK : E_INVALIDARG; }
    HRESULT ReleaseBuffer(UINT32, DWORD) { return releaseResult; }
    HRESULT Start() { started = true; return S_OK; }
    HRESULT Stop() { stopped = true; return stopResult; }
};

bool SignalTest()
{
    // Exact bytes of -2^-7, including packed 24, 20-in-24 and 24-in-32.
    constexpr struct { WORD tag, container, valid; std::uint64_t negative; } cases[] = {
        {1,8,8,0x7f}, {1,16,16,0xff00}, {1,24,20,0xff0000}, {1,24,24,0xff0000},
        {1,32,24,0xff000000}, {1,32,32,0xff000000}, {3,32,32,0xbc000000},
        {3,64,64,0xbf80000000000000ull}};
    for (const auto& c : cases)
    {
        const auto width = c.container / 8u;
        LinearAudioFormat f{c.tag, 6, 48000, c.container, c.valid, 0x3f, static_cast<WORD>(width * 6)};
        if (!CanRender(f)) return false;
        BYTE sample[9]{};
        sample[width] = 0xfe;
        WriteToneSample(sample, -1.0 / 128, f);
        if (std::memcmp(sample, &c.negative, width) || sample[width] != 0xfe) return false;

        constexpr size_t frames = 65;
        BYTE whole[frames * 6 * 8 + 1]{}, split[sizeof(whole)]{};
        std::memset(whole, 0xfe, sizeof(whole));
        Fill(whole, 500, frames, f);
        Fill(split, 500, 13, f);
        Fill(split + 13 * f.stride, 513, frames - 13, f);
        if (std::memcmp(whole, split, frames * f.stride) || whole[frames * f.stride] != 0xfe) return false;
        const BYTE silence = width == 1 ? 128 : 0;
        bool nonSilent = false;
        for (size_t i = 0; i < frames; ++i)
        {
            const BYTE* frame = whole + i * f.stride;
            if (std::memcmp(frame, frame + width, width)) return false;
            for (unsigned j = 0; j < width; ++j) nonSilent |= frame[j] != silence;
            for (unsigned j = 2 * width; j < f.stride; ++j) if (frame[j] != silence) return false;
            if (c.valid < c.container && (frame[0] & ((1u << (c.container - c.valid)) - 1))) return false;
        }
        if (!nonSilent) return false;
    }
    return !CanRender({1,1,48000,16,16,8,2}) && !CanRender({1,2,48000,16,16,0x30,4}) &&
           CanRender({1,1,48000,16,16,4,2}) && CanRender({3,8,48000,32,32,0x63f,32});
}

// A category capability isn't the mode or offload state of a running stream.
// A failed query must not disguise an unknown as a negative capability.
const char* OffloadLabel(HRESULT hr, BOOL value)
{
    if (hr != S_OK) return "unknown";
    return value == TRUE ? "yes" : value == FALSE ? "no" : "unknown";
}

bool SelfTest()
{
    if (std::strcmp(OffloadLabel(S_OK,TRUE),"yes") || std::strcmp(OffloadLabel(S_OK,FALSE),"no") ||
        std::strcmp(OffloadLabel(E_FAIL,FALSE),"unknown") || std::strcmp(OffloadLabel(S_FALSE,TRUE),"unknown") ||
        std::strcmp(OffloadLabel(S_OK,-1),"unknown")) return false;
    if (!SignalTest()) { std::puts("DIAGNOSTIC_SAMPLE_LAYOUT=FAIL"); return false; }
    std::puts("DIAGNOSTIC_SAMPLE_LAYOUT=PASS");
    FakeClient shared, exclusive, closest, rejected, stopped;
    WAVEFORMATEX wave{};
    const char* stage = nullptr;
    if (CheckFormat(shared, &wave, false, stage) != S_OK || shared.queryMode != 0 || shared.openMode != 0 ||
        std::strcmp(stage, "Initialize")) return false;
    if (CheckFormat(exclusive, &wave, true, stage) != S_OK || exclusive.queryMode != 1 || exclusive.openMode != -1) return false;
    closest.queryResult = S_FALSE;
    if (CheckFormat(closest, &wave, false, stage) != S_FALSE || closest.openMode != -1 ||
        std::strcmp(stage, "IsFormatSupported")) return false;
    LinearAudioFormat f{WAVE_FORMAT_IEEE_FLOAT, 2, 44100, 32, 32, 3, 8};
    UINT32 written = 0;
    if (Render(shared, shared, f, written) != S_OK || written != f.rate || !shared.started || !shared.stopped) return false;
    rejected.releaseResult = E_FAIL;
    if (Render(rejected, rejected, f, written) != E_FAIL || written || rejected.started) return false;
    stopped.stopResult = E_FAIL;
    if (Render(stopped, stopped, f, written) != E_FAIL || !stopped.stopped) return false;
    f = {WAVE_FORMAT_IEEE_FLOAT, 8, 48000, 32, 32, 0, 32};
    return Render(shared, shared, f, written) == AUDCLNT_E_UNSUPPORTED_FORMAT && !written;
}
}

// Read-only survey. Never initialize a client, force a format/period or set
// properties. Report software mix periods separately from offload capability.
HRESULT InspectRenderCapabilities(IMMDevice* device)
{
    ComPtr<IAudioClient2> client;
    HRESULT hr = device->Activate(__uuidof(IAudioClient2), CLSCTX_INPROC_SERVER, nullptr,
                                  reinterpret_cast<void**>(client.GetAddressOf()));
    if (hr != S_OK || !client) return hr != S_OK ? hr : E_POINTER;
    for (const auto category : {AudioCategory_Media, AudioCategory_Other})
    {
        BOOL capable = -1;
        hr = client->IsOffloadCapable(category,&capable);
        std::printf("OFFLOAD_CAPABLE category=%s value=%s hr=0x%08lX\n",
            category == AudioCategory_Media ? "media" : "other", OffloadLabel(hr,capable),
            static_cast<unsigned long>(hr));
    }
    WAVEFORMATEX* raw = nullptr;
    hr = client->GetMixFormat(&raw);
    std::unique_ptr<WAVEFORMATEX, decltype(&CoTaskMemFree)> mix(raw,CoTaskMemFree);
    if (hr != S_OK || !raw) return hr != S_OK ? hr : E_POINTER;
    std::printf("MIX rate=%lu channels=%u bits=%u\n",raw->nSamplesPerSec,raw->nChannels,raw->wBitsPerSample);
    ReportPeriods(client.Get(),raw);
    return S_OK;
}

int ListActiveRender(bool capabilities);

int wmain(int argc, wchar_t** argv)
{
    if (argc == 2 && !std::wcscmp(argv[1], L"--active-sessions"))
        return ListActiveRender(false);
    if (argc == 2 && !std::wcscmp(argv[1], L"--render-capabilities"))
        return ListActiveRender(true);
    if (argc == 2 && !std::wcscmp(argv[1], L"--self-test"))
    {
        const bool ok = SelfTest();
        std::printf("WASAPI_OFFLINE_CONTRACT=%s\n", ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    }
    const bool query = argc == 3 && !std::wcscmp(argv[1], L"--exclusive-query");
    const bool play = argc == 4 && !std::wcscmp(argv[1], L"--render-shared");
    const bool check = argc == 4 && !std::wcscmp(argv[1], L"--check-shared");
    if ((!query && !play && !check) || !*argv[2] ||
        (!query && std::wcscmp(argv[3], L"media") && std::wcscmp(argv[3], L"other")))
    {
        std::puts("Use --self-test, --active-sessions, --render-capabilities, --exclusive-query <endpoint-id>, or --check-shared|--render-shared <endpoint-id> other|media. Only --render-shared plays a tone.");
        return 2;
    }
    const auto category = !query && !std::wcscmp(argv[3], L"media") ? AudioCategory_Media : AudioCategory_Other;
    std::printf("REQUEST=%ls ENDPOINT=%ls CATEGORY=%ls\n", argv[1], argv[2], query ? L"n/a" : argv[3]);
    const char* stage = "CoInitializeEx";
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hr))
    {
        {
            ComPtr<IMMDeviceEnumerator> enumerator;
            ComPtr<IMMDevice> device;
            stage = "MMDeviceEnumerator";
            hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
            if (hr == S_OK)
            {
                stage = "GetDevice";
                hr = enumerator->GetDevice(argv[2], &device);
            }
            if (hr == S_OK) hr = device ? Run(device.Get(), query, play, category, stage) : E_POINTER;
        }
        CoUninitialize();
    }
    std::printf("%s=%s STAGE=%s HR=0x%08lX APO_PROCESS=NOT_MEASURED\n",
        query ? "EXCLUSIVE_MIX_QUERY" : play ? "SHARED_RENDER" : "SHARED_INITIALIZE",
        hr == S_OK ? "PASS" : "FAIL", stage, static_cast<unsigned long>(hr));
    return hr == S_OK ? 0 : 1;
}
