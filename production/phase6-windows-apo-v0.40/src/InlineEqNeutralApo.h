#pragma once

// Step C0: one input, one output, identical linear format. No EQ, latency or
// conversion. Keep the direct COM implementation for exact PCM container support;
// the SDK base class defaults target float32. Only processing is realtime.

#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <baseaudioprocessingobject.h>

#include <atomic>
#ifdef INLINEEQ_APO_CHILD
#include "OriginalChild.h"
#endif
#ifdef INLINEEQ_APO_C2_OFFLINE
#include "C2RenderPlan.h"
#endif
#ifdef INLINEEQ_APO_C1
#include "C1Observation.h"
#endif

namespace InlineEqApo
{
#ifdef INLINEEQ_APO_C2_PAIR_HOST
// Same-EXE inspection only, never registered or marshalled. An aggregated
// controller can inspect a quiescent stage without downcasting a COM pointer.
struct __declspec(uuid("9B41116C-A696-40C2-9823-449650D6CE76")) HostInspection : IUnknown
{
    virtual C1::Record HostRecord() const noexcept = 0;
    virtual HRESULT HostChildIdentity(IUnknown** out) const = 0;
};
#endif

class NeutralPassThroughApo final
    : public IAudioProcessingObject,
      public IAudioProcessingObjectRT,
      public IAudioProcessingObjectConfiguration,
#ifdef INLINEEQ_APO_C2_PAIR_HOST
      public HostInspection,
#endif
#ifdef INLINEEQ_APO_C2_JBL
      public IAudioSystemEffects3,
      public IAudioProcessingObjectNotifications
#else
      public IAudioSystemEffects2
#endif
{
public:
    static HRESULT Create(REFCLSID role, IUnknown* outer, REFIID iid, void** result);
#ifdef INLINEEQ_APO_C2_PAIR_HOST
    C1::Record HostRecord() const noexcept override { return observation_.HostRecord(); }
    HRESULT HostChildIdentity(IUnknown** out) const override { return child_.HostIdentity(out); }
#endif
#ifdef INLINEEQ_APO_C2_OFFLINE
    static HRESULT CreateWithChild(REFCLSID original, REFCLSID expectedMetadata,
                                   IAudioProcessingObject* candidate, IAudioProcessingObject** result,
                                   REFCLSID role = GUID_NULL, bool ownsPass = false);
#endif

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // IAudioProcessingObject
    HRESULT STDMETHODCALLTYPE Reset() override;
    HRESULT STDMETHODCALLTYPE GetLatency(HNSTIME* pTime) override;
    HRESULT STDMETHODCALLTYPE GetRegistrationProperties(APO_REG_PROPERTIES** ppRegProps) override;
    HRESULT STDMETHODCALLTYPE Initialize(UINT32 cbDataSize, BYTE* pbyData) override;
    HRESULT STDMETHODCALLTYPE IsInputFormatSupported(
        IAudioMediaType* pOppositeFormat,
        IAudioMediaType* pRequestedInputFormat,
        IAudioMediaType** ppSupportedInputFormat) override;
    HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(
        IAudioMediaType* pOppositeFormat,
        IAudioMediaType* pRequestedOutputFormat,
        IAudioMediaType** ppSupportedOutputFormat) override;
    HRESULT STDMETHODCALLTYPE GetInputChannelCount(UINT32* pu32ChannelCount) override;

    HRESULT STDMETHODCALLTYPE GetEffectsList(GUID** effects, UINT* count, HANDLE event) override;
#ifdef INLINEEQ_APO_C2_JBL
    HRESULT STDMETHODCALLTYPE GetControllableSystemEffectsList(AUDIO_SYSTEMEFFECT** effects, UINT* count, HANDLE event) override;
    HRESULT STDMETHODCALLTYPE SetAudioSystemEffectState(GUID id, AUDIO_SYSTEMEFFECT_STATE state) override;
    HRESULT STDMETHODCALLTYPE GetApoNotificationRegistrationInfo(APO_NOTIFICATION_DESCRIPTOR** info, DWORD* count) override;
    void STDMETHODCALLTYPE HandleNotification(APO_NOTIFICATION* notification) override;
#endif
    HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 inputCount, APO_CONNECTION_DESCRIPTOR** inputs,
        UINT32 outputCount, APO_CONNECTION_DESCRIPTOR** outputs) override;
    HRESULT STDMETHODCALLTYPE UnlockForProcess() override;

    // IAudioProcessingObjectRT
    void STDMETHODCALLTYPE APOProcess(
        UINT32 u32NumInputConnections,
        APO_CONNECTION_PROPERTY** ppInputConnections,
        UINT32 u32NumOutputConnections,
        APO_CONNECTION_PROPERTY** ppOutputConnections) override;

    UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 u32OutputFrameCount) override;

    UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 u32InputFrameCount) override;

private:
    explicit NeutralPassThroughApo(IUnknown* outer);
    ~NeutralPassThroughApo();
    const CLSID& ClassId() const noexcept;
    HRESULT Negotiate(bool input, IAudioMediaType* opposite, IAudioMediaType* requested,
                      IAudioMediaType** supported) const;

    // The engine can aggregate this object. Only this private IUnknown owns
    // the inner lifetime. Public interfaces delegate identity to the controller.
    class Inner final : public IUnknown
    {
    public:
        explicit Inner(NeutralPassThroughApo& owner) : owner_(owner) {}
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override;
        ULONG STDMETHODCALLTYPE AddRef() override;
        ULONG STDMETHODCALLTYPE Release() override;
    private:
        NeutralPassThroughApo& owner_;
        std::atomic<ULONG> refs_{1};
    } inner_;
    IUnknown* const controller_; // borrowed; an AddRef here would create a cycle
#ifdef INLINEEQ_APO_C1
    C1::Observation observation_;
#endif
#ifdef INLINEEQ_APO_CHILD
    OriginalChild child_;
#endif
#if defined(INLINEEQ_APO_C2_OFFLINE) || defined(INLINEEQ_APO_C2_PAIR_HOST)
    CLSID role_{}; // null for the neutral control and original C2.1 fixture
#endif
#ifdef INLINEEQ_APO_C2_OFFLINE
    bool ownsPass_ = false; // resolved at construction; no callback-time selection
#endif
    bool initialized_ = false;
    bool discoveryOnly_ = false;
    GUID processingMode_{}; // unknown for legacy initialization, not assumed DEFAULT
    // Written only outside the engine's locked processing interval.
    UINT32 maxFrames_ = 0; // zero means unlocked
    UINT32 bytesPerFrame_ = 0;
    UINT32 channels_ = 0;
};

// COM factory entry points, exported by the DLL.
extern "C"
{
    STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv);
    STDAPI DllCanUnloadNow();
    STDAPI DllRegisterServer();
    STDAPI DllUnregisterServer();
}

} // namespace InlineEqApo