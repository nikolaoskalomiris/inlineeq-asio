// C2 native experiment only. No driver lookup via the displaced current SFX
// slot, no mutable child selection and no registration entry point for this build.
#include "InlineEqNeutralApo.h"
#ifdef INLINEEQ_APO_C2_PAIR_HOST
#include "C2WmRoles.h"
#endif

namespace InlineEqApo
{
HRESULT OriginalChild::BindJbl(IPropertyStore* endpoint, C1::Observation& observer, [[maybe_unused]] REFCLSID role)
{
    // See docs/evidence/2026-12-20-apo-c2-wm-host.md. Validate the factory
    // against the pre-attachment journal and the loaded class against an
    // independently measured registration ID. The DLL always uses slot 5.
    constexpr GUID target{0xa241e400,0xaaa6,0x4120,{0x8b,0xb8,0xd6,0x75,0x42,0x19,0x85,0x60}};
    constexpr CLSID lfx{0xc9453e73,0x8c5c,0x4463,{0x99,0x84,0xaf,0x8b,0xab,0x2f,0x54,0x47}};
    constexpr CLSID lfxMetadata{0x62dc1a93,0xae24,0x464c,{0xa4,0x3e,0x45,0x2f,0x82,0x4c,0x42,0x50}};
#ifdef INLINEEQ_APO_C2_PAIR_HOST
    if (role != WmPair::Pre && role != WmPair::Post) return APOERR_INVALID_APO_CLSID;
    const auto& factory = role == WmPair::Post ? WmPair::Gfx : lfx;
    const auto& metadata = role == WmPair::Post ? WmPair::GfxMetadata : lfxMetadata;
#else
    const auto& factory = lfx;
    const auto& metadata = lfxMetadata;
#endif
    if (C1::EndpointId(endpoint) != target) return E_INVALIDARG;
    if (apo_) return APOERR_ALREADY_INITIALIZED;
    Microsoft::WRL::ComPtr<IAudioProcessingObject> object;
    HRESULT hr = CoCreateInstance(factory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&object));
    if (hr != S_OK) return FAILED(hr) ? hr : E_UNEXPECTED;
    hr = object.As(&effects_);
    if (hr != S_OK || !effects_) return FAILED(hr) ? hr : E_NOINTERFACE;
    hr = object.As(&notifications_);
    if (hr != S_OK && hr != E_NOINTERFACE) return FAILED(hr) ? hr : E_UNEXPECTED;
    hr = Bind(factory, metadata, object.Get());
    if (FAILED(hr)) return hr;
    observer_ = &observer;
    metadata_ = metadata;
    return S_OK;
}

// Advertise v3 only on this Win11 research build. The child owns all effects;
// do not invent entries, absorb its failures or intercept state changes.
HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::GetControllableSystemEffectsList(
    AUDIO_SYSTEMEFFECT** effects, UINT* count, HANDLE event)
{
    if (!effects || !count) return E_POINTER;
    *effects = nullptr;
    *count = 0;
    if (!initialized_ || !child_) return APOERR_NOT_INITIALIZED;
    return child_.Effects()->GetControllableSystemEffectsList(effects, count, event);
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::SetAudioSystemEffectState(GUID id, AUDIO_SYSTEMEFFECT_STATE state)
{
    if (!initialized_ || !child_) return APOERR_NOT_INITIALIZED;
    return child_.Effects()->SetAudioSystemEffectState(id, state);
}

HRESULT STDMETHODCALLTYPE NeutralPassThroughApo::GetApoNotificationRegistrationInfo(
    APO_NOTIFICATION_DESCRIPTOR** info, DWORD* count)
{
    if (!info || !count) return E_POINTER;
    *info = nullptr;
    *count = 0;
    if (!initialized_ || !child_) return APOERR_NOT_INITIALIZED;
    auto* notifications = child_.Notifications();
    return notifications ? notifications->GetApoNotificationRegistrationInfo(info, count) : S_OK;
}

void STDMETHODCALLTYPE NeutralPassThroughApo::HandleNotification(APO_NOTIFICATION* notification)
{
    if (initialized_ && notification && child_.Notifications())
        child_.Notifications()->HandleNotification(notification);
}
} // namespace InlineEqApo
