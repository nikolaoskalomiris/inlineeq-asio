#pragma once
// Manual C2.6 diagnostics. C2Host.cpp supplies the read-only v3 fixture and
// C2PairHost.h the independent direct/wrapped paths. Never renders audio.
#include "C2PairTrace.h"
#include "ChromeTap.h"
#include <thread>

namespace
{
struct Inputs
{
    Factory factory;
    const APOInitSystemEffects3& init;
    IAudioMediaType* format;
    bool asynchronous = false;
};

// Private host only. The first and last captures bound the full run. For
// --check-async take the eight interior captures from a separate controller
// thread. The producer publishes progress but never waits for a request or
// acknowledgement. A late reader, torn record or missing member fails the run.
class WindowSampler final
{
    std::atomic<unsigned> progress_{0};
    std::atomic<bool> done_{false};
    unsigned collected_ = 0;
    std::thread reader_;

    void Read() noexcept
    {
        // Four blocks per repeat. Leave an unscored guard on each side of
        // every boundary. Do not retry a capture, including on contention.
        for (unsigned group = 2; group <= 9; ++group)
        {
            const unsigned start = ((group - 1) / 2) * repeats;
            const unsigned request = start + (group % 2 ? repeats / 4 : 3 * repeats / 4);
            while (progress_.load(std::memory_order_acquire) < request)
            {
                if (done_.load(std::memory_order_acquire)) return;
                Sleep(1);
            }
            if (progress_.load(std::memory_order_acquire) >= start + repeats ||
                !InlineEqApo::C1::Observation::CaptureGroup(group) ||
                progress_.load(std::memory_order_acquire) >= start + repeats) return;
            ++collected_;
        }
    }
    void Join() noexcept
    {
        done_.store(true,std::memory_order_release);
        if (reader_.joinable()) reader_.join();
    }
public:
    static constexpr unsigned repeats = 32;
    void Start() { reader_ = std::thread([this]{ Read(); }); }
    void Tick()
    {
        progress_.fetch_add(1,std::memory_order_release);
        Sleep(2); // host pacing only, outside all APO processing calls
    }
    bool Finish()
    {
        Join();
        std::printf("PAIR_ASYNC interior_groups=%u/8 repeats=%u\n",collected_,progress_.load());
        return collected_ == 8 && progress_.load() == 5 * repeats;
    }
    ~WindowSampler() { Join(); }
};

// The trace session brackets exactly the three processing instances. Discovery
// and the C2.4 controls run separately, before starting this scenario.
bool RunWindows(void* opaque)
{
    const auto& input = *static_cast<const Inputs*>(opaque);
    Node a(pre), b(pre), sum(post);
    for (auto* node : {&a,&b,&sum})
        if (!node->Start(input.factory,input.init,input.format)) return false;

    constexpr unsigned masks[]{0,1,3,2,0};
    UINT32 group = 0;
    WindowSampler sampler; // joins before Node teardown even on failure
    if (input.asynchronous)
    {
        if (!InlineEqApo::C1::Observation::CaptureGroup(1)) return false;
        sampler.Start();
    }
    const unsigned repeats = input.asynchronous ? WindowSampler::repeats : 8u;
    UINT64 quietFrames = 0;
    float quietPeak = 0;
    for (unsigned active : masks)
    {
        if (!input.asynchronous && !InlineEqApo::C1::Observation::CaptureGroup(++group)) return false;
        for (unsigned repeat = 0; repeat < repeats; ++repeat)
        {
            for (UINT32 n : {64u,128u,256u,capacity})
            {
                // A continues with valid zeros. B alternates real signal and
                // logical silence. No device plays any of these samples.
                for (UINT32 i = 0; i < n; ++i)
                {
                    const float left = (active & 1) ? float(int(i % 23) - 11) / 512.f : 0.f;
                    const float right = (active & 2) ? float(int(i % 17) - 8) / 512.f : 0.f;
                    for (auto* p : {&a.control,&a.wrapped})
                    {
                        p->samples[2*i] = left;
                        p->samples[2*i+1] = 0;
                    }
                    for (auto* p : {&b.control,&b.wrapped})
                    {
                        p->samples[2*i] = 0;
                        p->samples[2*i+1] = right;
                    }
                }
                if (!a.Run(n,BUFFER_VALID) || !b.Run(n,(active & 2) ? BUFFER_VALID : BUFFER_SILENT)) return false;
                const auto flags = Mix(a,b,sum,n);
                if (flags == BUFFER_INVALID || (active == 3 && !BothContribute(a,b,sum,n)) ||
                    !sum.Run(n,flags)) return false;
                if (!active)
                {
                    quietFrames += n;
                    if (sum.flags == BUFFER_VALID)
                        for (size_t i = 0; i < size_t(n) * 2; ++i)
                            quietPeak = std::max(quietPeak,std::abs(sum.wrapped.samples[i]));
                }
            }
            if (input.asynchronous) sampler.Tick();
        }
        if (!input.asynchronous && !InlineEqApo::C1::Observation::CaptureGroup(++group)) return false;
    }
    if (input.asynchronous && (!sampler.Finish() || !InlineEqApo::C1::Observation::CaptureGroup(10))) return false;
    const bool postOk = sum.Stop("post"), bOk = b.Stop("preB"), aOk = a.Stop("preA");
    std::printf("PAIR_DIGITAL_QUIET frames=%llu peak=%.9g\n",quietFrames,quietPeak);
    return postOk && bOk && aOk && quietFrames && quietPeak == 0.f;
}

// Separate live-input control: one real, unsplit browser source, not a
// manufactured second stream. Neither the samples nor the output are saved.
bool LiveBlocks(IAudioCaptureClient* capture, Node& stream, Node& mix)
{
    constexpr UINT32 goal = 10 * 44100;
    const auto deadline = GetTickCount64() + 14000;
    UINT32 total = 0, packets = 0, gaps = 0, changed = 0, signal = 0;
    float peakError = 0;
    while (total < goal && GetTickCount64() < deadline)
    {
        UINT32 pending = 0;
        CHECK(capture->GetNextPacketSize(&pending));
        if (!pending) { Sleep(2); continue; }
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        CHECK(capture->GetBuffer(&data,&frames,&flags,nullptr,nullptr));
        if (packets && (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)) ++gaps;
        ++packets;
        const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
        bool ok = frames && frames <= 44100 && (silent || data);
        for (UINT32 pos = 0; ok && pos < frames && total < goal; )
        {
            const UINT32 n = std::min({capacity,frames-pos,goal-total});
            const size_t bytes = size_t(n) * 2 * sizeof(float);
            const BYTE* src = silent ? nullptr : data + size_t(pos) * 2 * sizeof(float);
            if (src)
            {
                std::memcpy(stream.control.samples.get(),src,bytes);
                std::memcpy(stream.wrapped.samples.get(),src,bytes);
            }
            ok = stream.Run(n,silent ? BUFFER_SILENT : BUFFER_VALID);
            if (!ok) break;
            if (stream.flags == BUFFER_VALID)
            {
                std::memcpy(mix.control.samples.get(),stream.control.samples.get(),bytes);
                std::memcpy(mix.wrapped.samples.get(),stream.wrapped.samples.get(),bytes);
            }
            ok = mix.Run(n,stream.flags);
            if (!ok) break;
            for (size_t i = 0; i < size_t(n) * 2; ++i)
            {
                float dry = 0;
                if (src) std::memcpy(&dry,src + i * sizeof(float),sizeof(float));
                if (!std::isfinite(dry)) { ok = false; break; }
                if (std::abs(dry) > 0.00001f) ++signal;
                const float wet = mix.flags == BUFFER_VALID ? mix.wrapped.samples[i] : 0.f;
                if (wet != dry) ++changed;
                peakError = std::max(peakError,std::abs(wet-dry));
            }
            pos += n;
            total += n;
        }
        CHECK(capture->ReleaseBuffer(frames));
        if (!ok) return false;
    }
    std::printf("LIVE_PAIR frames=%u packets=%u midstream_gaps=%u input_signal_samples=%u "
                "dry_changed_samples=%u dry_peak_difference=%.9g\n",total,packets,gaps,signal,changed,peakError);
    // WM itself may transform the signal. Dry deltas describe this configuration;
    // Node::Run has already compared each wrapped output with the direct control.
    return total == goal && signal && !gaps;
}

bool LivePair(const Inputs& input, IMMDevice* device, DWORD pid)
{
    InlineEqApo::Diagnostic::ChromeTap tap;
    if (!tap.CheckChrome(pid) || !tap.OnlySession(device)) return false;
    Node stream(pre), mix(post);
    if (!stream.Start(input.factory,input.init,input.format) || !mix.Start(input.factory,input.init,input.format))
        return false;
    CHECK(tap.Open(input.format->GetAudioFormat()));
    CHECK(tap.Start());
    const bool match = LiveBlocks(tap.capture.Get(),stream,mix);
    const auto stop = tap.Stop();
    tap.Close();
    CHECK(stop);
    const bool end = tap.OnlySession(device);
    const bool postOk = mix.Stop("live_post"), preOk = stream.Stop("live_pre");
    stream.control.Report("direct_pre");
    stream.wrapped.Report("wrapped_pre");
    mix.control.Report("direct_post");
    mix.wrapped.Report("wrapped_post");
    return match && end && postOk && preOk;
}
} // namespace
