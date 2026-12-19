#pragma once

// Step C0: one input, one output, identical linear format. No EQ, latency or
// conversion. Keep the direct COM implementation for exact PCM container support;
// the SDK base class defaults target float32. Only processing is realtime.

#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <baseaudioprocessingobject.h>

#include <atomic>
#ifdef INLINEEQ_APO_C1
#include "C1Observation.h"
#endif

namespace InlineEqApo
{
class NeutralPassThroughApo final
    : public IAudioProcessingObject,
      public IAudioProcessingObjectRT,
      public IAudioProcessingObjectConfiguration,
      public IAudioSystemEffects2
{
public:
    static HRESULT Create(IUnknown* outer, REFIID iid, void** result);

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