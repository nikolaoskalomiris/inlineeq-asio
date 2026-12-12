#pragma once

// InlineEQ neutral pass-through APO (Step B research artefact).
//
// Purpose
// -------
// This is NOT the shipping EQ. It is the infrastructure proof required by
// Step B of docs/windows-apo-roadmap-v1.md:
//
//   Does the Windows audio engine load an unsigned InlineEQ APO at all, does
//   audio pass through unchanged, and does hardware offload bypass it?
//
// It therefore applies no filtering at all. Its only job is to occupy a real
// position in the endpoint effect graph.
//
// Why the interfaces are implemented directly
// -------------------------------------------
// The Windows SDK ships baseaudioprocessingobject.h, which DECLARES
// CBaseAudioProcessingObject but does not provide its implementations; those
// live in the Windows Driver Kit. Rather than take a WDK dependency for a
// research step, the two APO interfaces are implemented directly here. This
// also matches how the project already handles Steinberg's IASIO, which the ASIO
// proxy declares by hand for the same reason.
//
// Contract enforced by this class
// -------------------------------
//   GetLatency()            returns exactly zero
//   CalcInputFrames()       identity, n -> n
//   CalcOutputFrames()      identity, n -> n
//   Reset()                 succeeds and clears cached state
//
// Everything is allocation-free and lock-free so the same discipline can be
// reused when the real EQ lands in Step E.

#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <baseaudioprocessingobject.h>

#include <atomic>

namespace InlineEqApo
{
class NeutralPassThroughApo final
    : public IAudioProcessingObject,
      public IAudioProcessingObjectRT
{
public:
    NeutralPassThroughApo();

    // No override: the MIDL-generated APO interfaces derive from IUnknown and
    // declare no virtual destructor. Destruction is driven by Release().
    ~NeutralPassThroughApo();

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

    // IAudioProcessingObjectRT
    void STDMETHODCALLTYPE APOProcess(
        UINT32 u32NumInputConnections,
        APO_CONNECTION_PROPERTY** ppInputConnections,
        UINT32 u32NumOutputConnections,
        APO_CONNECTION_PROPERTY** ppOutputConnections) override;

    UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 u32OutputFrameCount) override;

    UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 u32InputFrameCount) override;

private:
    std::atomic<ULONG> refCount_{1};
    bool initialized_;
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