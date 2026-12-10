#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

#include <windows.h>
#include <unknwn.h>

#include "asiosys.h"
#include "asio.h"
#include "BackendInstanceGuard.h"
#include "BackendPanelControl.h"
#include "BypassState.h"
#include "CallbackCompletionState.h"
#include "InlineEqControl.h"
#include "LivePresetControl.h"
#include "PreviewControl.h"
#include "RuntimeStatusControl.h"
#include "PresetLoader.h"
#include "RealtimeSampleRateGate.h"
#include "SampleRatePolicy.h"
#include "SampleFormatAdapter.h"
#include "FilterDesign.h"
#include "FilterCapacity.h"

#ifndef INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
#define INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS 0
#endif

#if INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS != 0 && \
    INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS != 1
#error INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS must be 0 or 1
#endif

// Minimal IASIO COM interface definition. This avoids requiring Steinberg's
// driver-side helper sources and builds against the same host-only SDK subset
// already used by the earlier probes.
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

class YamahaA1InlineEQProxy final : public IASIO
{
public:
    YamahaA1InlineEQProxy();
    ~YamahaA1InlineEQProxy();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // IASIO
    ASIOBool init(void* sysHandle) override;
    void getDriverName(char* name) override;
    long getDriverVersion() override;
    void getErrorMessage(char* string) override;

    ASIOError start() override;
    ASIOError stop() override;

    ASIOError getChannels(long* numInputChannels, long* numOutputChannels) override;
    ASIOError getLatencies(long* inputLatency, long* outputLatency) override;
    ASIOError getBufferSize(long* minSize, long* maxSize,
                            long* preferredSize, long* granularity) override;

    ASIOError canSampleRate(ASIOSampleRate sampleRate) override;
    ASIOError getSampleRate(ASIOSampleRate* sampleRate) override;
    ASIOError setSampleRate(ASIOSampleRate sampleRate) override;
    ASIOError getClockSources(ASIOClockSource* clocks, long* numSources) override;
    ASIOError setClockSource(long reference) override;

    ASIOError getSamplePosition(ASIOSamples* sPos, ASIOTimeStamp* tStamp) override;
    ASIOError getChannelInfo(ASIOChannelInfo* info) override;

    ASIOError createBuffers(ASIOBufferInfo* bufferInfos, long numChannels,
                            long bufferSize, ASIOCallbacks* callbacks) override;
    ASIOError disposeBuffers() override;

    ASIOError controlPanel() override;
    ASIOError future(long selector, void* opt) override;
    ASIOError outputReady() override;

private:
    bool openBackend(void* sysHandle);
    void closeBackend();
    bool startBackendPanelControl();
    void stopBackendPanelControl();
    LRESULT handleBackendPanelRequest(
        LONG requestSequence);
    static LRESULT CALLBACK BackendPanelWindowProc(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam);
    void setError(const char* message);

    static void BackendBufferSwitch(long doubleBufferIndex, ASIOBool directProcess);
    static void BackendSampleRateDidChange(ASIOSampleRate sampleRate);
    static long BackendAsioMessage(long selector, long value, void* message, double* opt);
    static ASIOTime* BackendBufferSwitchTimeInfo(ASIOTime* params,
                                                 long doubleBufferIndex,
                                                 ASIOBool directProcess);

    void forwardBufferSwitch(long doubleBufferIndex, ASIOBool directProcess);
    ASIOTime* forwardBufferSwitchTimeInfo(ASIOTime* params,
                                          long doubleBufferIndex,
                                          ASIOBool directProcess);
    long forwardAsioMessage(long selector, long value, void* message, double* opt);
    void forwardSampleRateDidChange(ASIOSampleRate sampleRate);

    using BiquadCoefficients =
        InlineEqFilterDesign::Coefficients;

    static constexpr InlineEqFilterDesign::Mode kFilterDesignMode =
        InlineEqFilterDesign::kCompatibilityMode;

    struct BiquadState
    {
        double x1 = 0.0;
        double x2 = 0.0;
        double y1 = 0.0;
        double y2 = 0.0;
    };

    static constexpr std::size_t kMaxEqBandCount =
        InlineEqFilterCapacity::kMaxFilterCount;

    struct PreparedParameterBank
    {
        double preampLinear = 1.0;
        InlineEqFilterDesign::Mode filterDesignMode = kFilterDesignMode;
        std::array<BiquadCoefficients, kMaxEqBandCount> coefficients{};
        std::size_t filterCount = 0;
        std::uint64_t sourceFnv1a64 = 0;
        std::uint64_t filterStateSignature = 0;
        std::uint64_t generation = 0;

        // Apply/restore may request one block-boundary IIR reset. Continuous
        // Listen preview preserves state across coefficient changes.
        bool resetStateOnGenerationChange = true;
    };

    static_assert(
        std::atomic<unsigned>::is_always_lock_free,
        "InlineEQ x64 realtime bank selection requires lock-free atomic unsigned");

    static_assert(
        std::atomic<std::uint64_t>::is_always_lock_free,
        "InlineEQ x64 callback telemetry requires lock-free 64-bit atomics");

    bool preparePresetEq(double sampleRate, long bufferSize,
                        const ASIOBufferInfo* bufferInfos, long numChannels);
    bool publishPreparedParameterBank(
        const PreparedParameterBank& prepared,
        unsigned& publishedBankIndex,
        std::uint64_t& publishedGeneration);
    bool configureCallbackTelemetry(double sampleRate, long bufferSize);
    bool startRuntimeStatusControl();
    void stopRuntimeStatusControl();
    static DWORD WINAPI RuntimeStatusControlThreadProc(void* context);
    void runtimeStatusControlLoop();
    bool fillRuntimeStatusSnapshot(
        InlineEqRuntimeStatus::Snapshot& snapshot);
    bool startLivePresetControl(double sampleRate);
    void stopLivePresetControl();
    static DWORD WINAPI LivePresetControlThreadProc(void* context);
    void livePresetControlLoop();
    bool applyLivePreset(
        const std::wstring& path,
        std::wstring& responseMessage,
        std::uint64_t& publishedGeneration);
    bool copyPreviewPayload(
        InlineEqPreviewControl::PresetPayload& payload);
    bool applyPreviewPreset(
        const InlineEqPreviewControl::PresetPayload& payload,
        std::wstring& responseMessage,
        std::uint64_t& publishedGeneration,
        std::uint64_t& previewSignature);
    bool restoreCommittedPreset(
        std::wstring& responseMessage,
        std::uint64_t& publishedGeneration);
    void completePreviewControlRequest(
        LONG requestSequence,
        InlineEqPreviewControl::Result result,
        const std::wstring& message,
        std::uint64_t activeGeneration,
        std::uint64_t previewSignature);
    void completeLivePresetControlRequest(
        LONG requestSequence,
        InlineEqLivePresetControl::Result result,
        const std::wstring& message,
        std::uint64_t generation);
    static std::uint64_t computeFilterStateSignature(
        const std::array<BiquadCoefficients, kMaxEqBandCount>& coefficients,
        std::size_t filterCount);
    static std::uint64_t computePreviewSignature(
        const InlineEqPreviewControl::PresetPayload& payload);
    void resetCallbackTelemetry();
    void recordCallbackDuration(std::uint64_t ticks);
    static void recordTimingPhase(
        std::atomic<std::uint64_t>& count,
        std::atomic<std::uint64_t>& totalTicks,
        std::atomic<std::uint64_t>& maxTicks,
        std::uint64_t ticks);
    void logCallbackTelemetry();
    std::uint64_t beginCallbackTiming() const;
    void finishCallbackTiming(
        std::uint64_t startTicks,
        std::uint64_t hostStartTicks,
        std::uint64_t hostEndTicks);
    void finishCommitTiming(std::uint64_t startTicks);
    void resetEqState();
    bool initializeShadowOutputBuffers(long bufferSize);
    void clearShadowOutputBuffers();
    void clearBackendOutputBuffer(long doubleBufferIndex);
    bool selectedShadowBufferHasNonzero(
        long doubleBufferIndex) const;
    bool commitOutputBuffer(
        long doubleBufferIndex,
        bool recordCallbackCounters);
    bool prepareInitialOutputBuffer();
    void completeForwardedCallback(
        long doubleBufferIndex,
        ASIOBool directProcess,
        std::uint32_t threadToken);
    bool initializeEqControl();
    void closeEqControl();
    bool isEqEnabled() const;
    static double processBiquad(double sample,
                                const BiquadCoefficients& coeffs,
                                BiquadState& state);

    struct RuntimeStatusMetadata
    {
        bool streamActive = false;
        std::wstring backendConfiguredName;
        std::wstring backendRegistryKey;
        std::wstring backendDescription;
        std::wstring backendClsidText;
        double sampleRate = 0.0;
        long bufferSize = 0;
        long inputLatency = 0;
        long outputLatency = 0;
        long outputChannelL = -1;
        long outputChannelR = -1;
        long outputEntryL = -1;
        long outputEntryR = -1;
        long sampleType = -1;
    };

    // Normal COM/backend state. These members are required by the transparent
    // ASIO shim and are unrelated to the removed Float64 transport experiment.
    std::atomic<ULONG> refCount_{1};

    InlineEqBackendInstanceGuard::Guard backendInstanceGuard_;
    IASIO* backend_ = nullptr;
    CLSID backendClsid_{};
    bool comInitializedHere_ = false;

    HANDLE backendPanelMapping_ = nullptr;
    HANDLE backendPanelAcceptedEvent_ = nullptr;
    HANDLE backendPanelCompletedEvent_ = nullptr;
    InlineEqBackendPanelControl::ControlBlock*
        backendPanelControl_ = nullptr;
    HWND backendPanelDispatchWindow_ = nullptr;
    DWORD backendPanelDispatchThreadId_ = 0;
    bool backendInitialized_ = false;
    bool buffersCreated_ = false;
    bool started_ = false;

    ASIOCallbacks* hostCallbacks_ = nullptr;
    ASIOCallbacks backendCallbacks_{};
    std::vector<ASIOBufferInfo> backendBufferInfos_;

    // The parsed schema describes an arbitrary stereo output pair and an
    // arbitrary filter count. The requested output pair is resolved from the
    // host buffer list during preparation, and the selected-pair transport is
    // generalised across all ASIO 2.3 PCM sample representations.
    //
    // Realtime storage is a fixed preallocated bank of kMaxEqBandCount slots.
    // The active filterCount carried by each prepared bank decides how many
    // biquads the callback actually processes, so a fixed-capacity array stays
    // allocation-free while the active count remains runtime-variable 0..64.
    InlineEqPreset::PresetDefinition preset_{};
    bool presetLoaded_ = false;

    // Parameter-bank publication is intentionally separate from IIR history.
    // A non-realtime writer prepares the entire inactive bank, then release-
    // publishes one active index. The callback pins one bank for the complete
    // block so a later writer cannot overwrite coefficients still in use.
    std::array<PreparedParameterBank, 2> parameterBanks_{};
    std::atomic<unsigned> activeParameterBank_{0u};
    std::atomic<unsigned> parameterBankReaders_[2] = {0u, 0u};
    std::mutex parameterBankPublishMutex_;
    std::uint64_t nextParameterGeneration_ = 1;

    // The committed bank is updated only by initial preparation or explicit
    // Apply. Listen preview never overwrites it, so Listen OFF can restore it.
    PreparedParameterBank committedParameterBank_{};
    bool committedParameterBankReady_ = false;
    std::uint64_t committedParameterGeneration_ = 0;
    bool previewActive_ = false;
    std::uint64_t activePreviewSignature_ = 0;

    // Callback timing is measured in QPC ticks. Phase-2 attribution uses the
    // existing whole-callback start/end pair plus host start/end and commit
    // start/end reads. Owner QPC qualification measured four additional reads
    // at 0.4 us p99 on the reference machine. All realtime aggregation remains
    // lock-free relaxed atomics; formatting/logging stays off the callback.
    std::uint64_t qpcFrequency_ = 0;
    std::uint64_t callbackDeadlineTicks_ = 0;
    double callbackDeadlineUs_ = 0.0;
    bool callbackTelemetryReady_ = false;
    std::atomic<std::uint64_t> callbackCount_{0};
    std::atomic<std::uint64_t> callbackTotalTicks_{0};
    std::atomic<std::uint64_t> callbackMaxTicks_{0};

    // Non-overlapping accepted-callback decomposition:
    // pre-host + host-inclusive + post-host ~= whole callback. Commit timing is
    // independent and may be nested inside host-inclusive or post-host,
    // depending on the ASIO completion path.
    std::atomic<std::uint64_t> callbackPreHostCount_{0};
    std::atomic<std::uint64_t> callbackPreHostTotalTicks_{0};
    std::atomic<std::uint64_t> callbackPreHostMaxTicks_{0};
    std::atomic<std::uint64_t> callbackHostCount_{0};
    std::atomic<std::uint64_t> callbackHostTotalTicks_{0};
    std::atomic<std::uint64_t> callbackHostMaxTicks_{0};
    std::atomic<std::uint64_t> callbackPostHostCount_{0};
    std::atomic<std::uint64_t> callbackPostHostTotalTicks_{0};
    std::atomic<std::uint64_t> callbackPostHostMaxTicks_{0};
    std::atomic<std::uint64_t> callbackCommitCount_{0};
    std::atomic<std::uint64_t> callbackCommitTotalTicks_{0};
    std::atomic<std::uint64_t> callbackCommitMaxTicks_{0};

    std::atomic<std::uint64_t> callbackDeadlineMisses_{0};
    std::atomic<std::uint64_t> callbackBankSwitches_{0};
    std::atomic<std::uint64_t> callbackBypassTransitions_{0};
    std::atomic<std::uint64_t> callbackBypassedBlocks_{0};
    std::atomic<std::uint64_t> callbackStateResets_{0};
    std::atomic<std::uint64_t> callbackStaleRateBypassedBlocks_{0};

    // Diagnostic-only publication counters. All callback/outputReady updates
    // are relaxed lock-free atomics; formatting remains post-stop only.
    std::atomic<std::uint64_t> callbackEqProcessedBlocks_{0};
    std::atomic<std::uint64_t> callbackEqChangedBlocks_{0};
    std::atomic<std::uint64_t> callbackSourceNonzeroBlocks_{0};
    std::atomic<std::uint64_t> callbackBufferSwitchCalls_{0};
    std::atomic<std::uint64_t> callbackTimeInfoCalls_{0};
    std::atomic<std::uint64_t> callbackDirectProcessTrue_{0};
    std::atomic<std::uint64_t> callbackDirectProcessFalse_{0};
    std::atomic<std::uint64_t> callbackReturnCommitNow_{0};
    std::atomic<std::uint64_t> callbackReturnDeferred_{0};
    std::atomic<std::uint64_t> callbackReturnAlreadyCommitted_{0};
    std::atomic<std::uint64_t> callbackOutputReadyActiveCommit_{0};
    std::atomic<std::uint64_t> callbackOutputReadyDeferredCommit_{0};
    std::atomic<std::uint64_t> callbackOutputReadyForwardDirect_{0};
    std::atomic<std::uint64_t> callbackBackendPreCommitNonzeroBlocks_{0};
    std::atomic<std::uint64_t> callbackShadowPostCallbackNonzeroBlocks_{0};
    std::atomic<std::uint64_t> callbackShadowPostActiveCommitNonzeroBlocks_{0};

    std::array<std::array<BiquadState, kMaxEqBandCount>, 2> eqState_{};
    std::uint64_t lastAppliedParameterGeneration_ = 0;
    std::uint64_t lastAppliedFilterStateSignature_ = 0;
    InlineEqSampleRate::RealtimeGate sampleRateGate_{};

    long eqBufferSize_ = 0;
    long outputEntryL_ = -1;
    long outputEntryR_ = -1;
    InlineEqSampleFormat::Format outputSampleFormat_{};
    bool eqReady_ = false;
    bool lastEqEnabled_ = true;

    HANDLE eqControlMapping_ = nullptr;
    YamahaInlineEqControl::ControlBlock* eqControl_ = nullptr;

    HANDLE livePresetServerMutex_ = nullptr;
    HANDLE livePresetMapping_ = nullptr;
    HANDLE livePresetRequestEvent_ = nullptr;
    HANDLE livePresetResponseEvent_ = nullptr;
    HANDLE livePresetStopEvent_ = nullptr;
    HANDLE livePresetThread_ = nullptr;
    InlineEqLivePresetControl::ControlBlock* livePresetControl_ = nullptr;

    HANDLE previewMapping_ = nullptr;
    HANDLE previewRequestEvent_ = nullptr;
    HANDLE previewResponseEvent_ = nullptr;
    HANDLE previewOwnerMutex_ = nullptr;
    InlineEqPreviewControl::ControlBlock* previewControl_ = nullptr;

    double livePresetSampleRate_ = 0.0;
    std::array<long, 2> livePresetChannels_{-1, -1};

    std::mutex runtimeStatusMetadataMutex_;
    RuntimeStatusMetadata runtimeStatusMetadata_{};
    HANDLE runtimeStatusServerMutex_ = nullptr;
    HANDLE runtimeStatusMapping_ = nullptr;
    HANDLE runtimeStatusRequestEvent_ = nullptr;
    HANDLE runtimeStatusResponseEvent_ = nullptr;
    HANDLE runtimeStatusStopEvent_ = nullptr;
    HANDLE runtimeStatusThread_ = nullptr;
    InlineEqRuntimeStatus::ControlBlock* runtimeStatusControl_ = nullptr;

    // Raw 64-byte-aligned storage is allocated before realtime processing.
    // Its byte width follows the selected ASIO PCM format. Only the selected
    // output pair is shadowed; all other channels remain backend-direct.
    std::array<std::uint8_t*, 2> shadowOutputLeft_{{nullptr, nullptr}};
    std::array<std::uint8_t*, 2> shadowOutputRight_{{nullptr, nullptr}};
    long shadowBufferFrames_ = 0;
    std::size_t shadowBufferBytes_ = 0;

    InlineEqCallbackCompletion::State callbackCompletionState_{};

    char errorMessage_[256]{};
};

// {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
extern const CLSID CLSID_YamahaA1InlineEQProxy;
