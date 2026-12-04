#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <windows.h>
#include <unknwn.h>

#include "asiosys.h"
#include "asio.h"
#include "BypassState.h"
#include "InlineEqControl.h"
#include "LivePresetControl.h"
#include "RuntimeStatusControl.h"
#include "PresetLoader.h"
#include "ProxyLifecycleObserverLogic.h"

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

    struct BiquadCoefficients
    {
        double b0 = 1.0;
        double b1 = 0.0;
        double b2 = 0.0;
        double a1 = 0.0;
        double a2 = 0.0;
    };

    struct BiquadState
    {
        double x1 = 0.0;
        double x2 = 0.0;
        double y1 = 0.0;
        double y2 = 0.0;
    };

    // Portable schema validity is broader than the currently validated live
    // DSP. Keep the realtime bank fixed at 10 bands until the dedicated
    // Phase-2 runtime-generalization step is validated.
    static constexpr std::size_t kEqBandCount = 10;

    struct PreparedParameterBank
    {
        double preampLinear = 1.0;
        std::array<BiquadCoefficients, kEqBandCount> coefficients{};
        std::uint64_t sourceFnv1a64 = 0;
        std::uint64_t filterStateSignature = 0;
        std::uint64_t generation = 0;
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
    void completeLivePresetControlRequest(
        LONG requestSequence,
        InlineEqLivePresetControl::Result result,
        const std::wstring& message,
        std::uint64_t generation);
    static std::uint64_t computeFilterStateSignature(
        const std::array<BiquadCoefficients, kEqBandCount>& coefficients);
    void resetCallbackTelemetry();
    void recordCallbackDuration(std::uint64_t ticks);
    void logCallbackTelemetry();
    std::uint64_t beginCallbackTiming() const;
    void finishCallbackTiming(std::uint64_t startTicks);
    void resetEqState();
    void resetLifecycleObserver();
    std::uint64_t observeCallbackEnter(
        long doubleBufferIndex, ASIOBool directProcess, bool timeInfoMode,
        const ASIOTime* params, std::uint64_t callbackStartTicks);
    void observeCallbackExit();
    void observeHostCallbackEnter();
    void observeHostCallbackExit();
    void observeBackendOutputReadyResult(
        InlineEqLifecycleObserver::BackendOutputReadyRoute route,
        ASIOError result);
    void observeAsioMessage(long selector);
    void processOutputBuffer(
        long doubleBufferIndex, std::uint64_t observerCallbackSequence);
    bool initializeEqControl();
    void closeEqControl();
    bool isEqEnabled() const;
    static BiquadCoefficients makeBiquad(InlineEqPreset::FilterType type,
                                         double gainDb, double freqHz,
                                         double sampleRate, double q);
    static double processBiquad(double sample,
                                const BiquadCoefficients& coeffs,
                                BiquadState& state);
    static std::int32_t doubleToInt32(double sample);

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

    IASIO* backend_ = nullptr;
    CLSID backendClsid_{};
    bool comInitializedHere_ = false;
    bool backendInitialized_ = false;
    bool buffersCreated_ = false;
    bool started_ = false;

    ASIOCallbacks* hostCallbacks_ = nullptr;
    ASIOCallbacks backendCallbacks_{};
    std::vector<ASIOBufferInfo> backendBufferInfos_;

    // The parsed schema can describe arbitrary stereo output pairs and filter
    // counts. Phase 2 step 3 resolves the requested output pair from the host
    // buffer list; fixed 10-band/96-kHz/Int32 capability gates remain.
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

    // Callback timing is measured in QPC ticks. The callback performs only two
    // timestamp reads plus lock-free relaxed atomic updates; formatting and
    // file logging happen after backend_->stop() returns.
    std::uint64_t qpcFrequency_ = 0;
    std::uint64_t callbackDeadlineTicks_ = 0;
    double callbackDeadlineUs_ = 0.0;
    bool callbackTelemetryReady_ = false;
    std::atomic<std::uint64_t> callbackCount_{0};
    std::atomic<std::uint64_t> callbackTotalTicks_{0};
    std::atomic<std::uint64_t> callbackMaxTicks_{0};
    std::atomic<std::uint64_t> callbackDeadlineMisses_{0};
    std::atomic<std::uint64_t> callbackBankSwitches_{0};
    std::atomic<std::uint64_t> callbackBypassTransitions_{0};
    std::atomic<std::uint64_t> callbackBypassedBlocks_{0};
    std::atomic<std::uint64_t> callbackStateResets_{0};

    std::atomic<std::uint64_t> observerCallbackEntries_{0};
    std::atomic<std::uint64_t> observerDirectProcessTrue_{0};
    std::atomic<std::uint64_t> observerDirectProcessFalse_{0};
    std::atomic<std::uint64_t> observerActiveCallbacks_{0};
    std::atomic<std::uint64_t> observerMaximumConcurrentCallbacks_{0};
    std::atomic<std::uint64_t> observerOverlapEntries_{0};
    std::atomic<std::uint64_t> observerSameThreadRecursiveEntries_{0};
    std::atomic<std::uint32_t> observerActiveCallbackThreadId_{0};
    std::atomic<std::uint32_t> observerLastCallbackThreadId_{0};
    std::atomic<std::uint64_t> observerCallbackThreadChanges_{0};
    std::atomic<std::uint64_t> observerTimeInfoCallbacks_{0};
    std::atomic<std::uint64_t> observerLegacyCallbacks_{0};
    std::atomic<std::int32_t> observerLastBufferIndex_{-1};
    std::atomic<std::uint64_t> observerNonAlternatingBufferTransitions_{0};
    std::atomic<std::uint64_t> observerSamplePositionSeen_{0};
    std::atomic<std::uint64_t> observerLastSamplePosition_{0};
    std::atomic<std::uint64_t> observerSamplePositionDeltaMismatches_{0};
    std::atomic<std::uint64_t> observerLastCallbackStartTicks_{0};
    std::atomic<std::uint64_t> observerMaximumCallbackStartGapTicks_{0};
    std::atomic<std::uint64_t> observerHostCallbackEntries_{0};
    std::atomic<std::uint64_t> observerHostCallbackReturns_{0};
    std::atomic<std::uint64_t> observerHostCallbackDepth_{0};
    std::atomic<std::uint64_t> observerMaximumHostCallbackDepth_{0};
    std::atomic<std::uint64_t> observerHostOutputReadyCalls_{0};
    std::atomic<std::uint64_t> observerHostOutputReadySemanticInside_{0};
    std::atomic<std::uint64_t> observerHostOutputReadySemanticOutside_{0};
    std::atomic<std::uint64_t> observerHostOutputReadyWhileHostCallbackActive_{0};
    std::atomic<std::uint64_t> observerHostOutputReadySameCallbackThread_{0};
    std::atomic<std::uint64_t> observerHostOutputReadyOtherThread_{0};
    std::atomic<std::uint64_t> observerHostOutputReadyPendingAlreadyTrue_{0};
    std::atomic<std::uint64_t> observerBackendOutputReadyDeferredCalls_{0};
    std::atomic<std::uint64_t> observerBackendOutputReadyDirectCalls_{0};
    std::atomic<std::uint64_t> observerBackendOutputReadyAseOk_{0};
    std::atomic<std::uint64_t> observerBackendOutputReadyNotPresent_{0};
    std::atomic<std::uint64_t> observerBackendOutputReadyOther_{0};
    std::atomic<std::uint64_t> observerAsioOverloadMessages_{0};
    std::atomic<std::uint64_t> observerAsioResyncRequests_{0};
    std::atomic<std::uint64_t> observerAsioResetRequests_{0};
    std::atomic<std::uint64_t> observerAsioLatencyChanges_{0};
    std::atomic<std::uint64_t> observerAsioBufferSizeChanges_{0};
    std::atomic<std::uint64_t> observerSampleRateDidChangeCallbacks_{0};
    std::atomic<std::uint64_t> observerPreEqNonZeroBlocks_{0};
    std::atomic<std::uint64_t> observerPreEqAllZeroBlocks_{0};
    std::atomic<std::uint64_t> observerLastNonZeroCallbackSequence_{0};

    std::array<std::array<BiquadState, kEqBandCount>, 2> eqState_{};
    std::uint64_t lastAppliedParameterGeneration_ = 0;
    std::uint64_t lastAppliedFilterStateSignature_ = 0;
    long eqBufferSize_ = 0;
    long outputEntryL_ = -1;
    long outputEntryR_ = -1;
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

    // Some ASIO hosts call outputReady() from inside the buffer callback.
    // Defer it until after the in-place EQ has completed so Yamaha never sees
    // a buffer marked ready before correction is applied.
    bool insideHostCallback_ = false;
    bool pendingOutputReady_ = false;

    char errorMessage_[256]{};
};

// {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
extern const CLSID CLSID_YamahaA1InlineEQProxy;
