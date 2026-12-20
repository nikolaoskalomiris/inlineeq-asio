#pragma once

// One required original effect per stage. Offline C2 supplies the object, never a path,
// registry location, factory callback or audio transport.
#include <windows.h>
#include <audiomediatype.h>
#include <audioenginebaseapo.h>
#include <wrl/client.h>
#include <atomic>
#ifdef INLINEEQ_APO_C2_JBL
#include "C1Observation.h"
#include <audioengineextensionapo.h>
#endif

namespace InlineEqApo
{
class OriginalChild final
{
public:
    OriginalChild() = default;
    ~OriginalChild();
    OriginalChild(const OriginalChild&) = delete;
    OriginalChild& operator=(const OriginalChild&) = delete;

    explicit operator bool() const noexcept { return apo_.Get() != nullptr; }
    // A verified activation ID and the expected APO metadata ID are not
    // necessarily the same. Never derive the expected ID from the candidate.
    HRESULT Bind(REFCLSID original, REFCLSID expectedMetadata, IAudioProcessingObject* candidate);
#ifdef INLINEEQ_APO_C2_JBL
    HRESULT BindJbl(IPropertyStore* endpoint, C1::Observation& observer, REFCLSID role);
#ifdef INLINEEQ_APO_C2_PAIR_HOST
    HRESULT HostIdentity(IUnknown** out) const { return apo_ ? apo_.CopyTo(out) : E_UNEXPECTED; }
#endif
    IAudioSystemEffects3* Effects() const noexcept { return effects_.Get(); }
    IAudioProcessingObjectNotifications* Notifications() const noexcept { return notifications_.Get(); }
#endif
    HRESULT Initialize(UINT32 size, const BYTE* data);
    HRESULT Supports(bool input, IAudioMediaType* opposite, IAudioMediaType* requested) const;
    HRESULT Lock(const APO_CONNECTION_DESCRIPTOR& input, const APO_CONNECTION_DESCRIPTOR& output);
    HRESULT Unlock();
    HRESULT Reset();
    HRESULT GetLatency(HNSTIME* time) const;

    // Only the RT interface is called here. Audio stays in the engine buffers.
    bool Process(const APO_CONNECTION_PROPERTY& input, APO_CONNECTION_PROPERTY& output,
                 UINT32 stride) const noexcept;

private:
    enum class State { Bound, Ready, Locked, Failed };
    State state_ = State::Bound;
    CLSID clsid_{};
#ifdef INLINEEQ_APO_C2_JBL
    C1::Observation* observer_ = nullptr; // owned by the enclosing APO
    CLSID metadata_{};
    Microsoft::WRL::ComPtr<IAudioSystemEffects3> effects_;
    Microsoft::WRL::ComPtr<IAudioProcessingObjectNotifications> notifications_;
#endif
    HNSTIME latency_ = 0;
    static_assert(std::atomic<bool>::is_always_lock_free);
    std::atomic<bool> resetFailed_{false};
    Microsoft::WRL::ComPtr<IAudioProcessingObject> apo_;
    Microsoft::WRL::ComPtr<IAudioProcessingObjectConfiguration> config_;
    Microsoft::WRL::ComPtr<IAudioProcessingObjectRT> rt_;
};
} // namespace InlineEqApo
