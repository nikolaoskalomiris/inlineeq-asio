#include "OriginalChild.h"
#include "LinearAudioFormat.h"
#include <cstring>

namespace InlineEqApo
{
namespace
{
    // Never treat a qualified success as a completed setup step.
    HRESULT strict(HRESULT hr) { return hr == S_OK || FAILED(hr) ? hr : E_UNEXPECTED; }
}

OriginalChild::~OriginalChild()
{
    if (state_ == State::Locked) Unlock();
}

HRESULT OriginalChild::Bind(REFCLSID original, REFCLSID expectedMetadata, IAudioProcessingObject* candidate)
{
    if (!candidate) return E_POINTER;
    if (apo_) return APOERR_ALREADY_INITIALIZED;
    APO_REG_PROPERTIES* info = nullptr;
    HRESULT hr = strict(candidate->GetRegistrationProperties(&info));
    if (hr == S_OK)
    {
        if (!info || info->clsid != expectedMetadata) hr = APOERR_INVALID_APO_CLSID;
        // The wrapper advertises in-place operation and exactly one connection each way.
        else if (!(info->Flags & APO_FLAG_INPLACE) || info->u32MinInputConnections > 1 ||
                 !info->u32MaxInputConnections || info->u32MinOutputConnections > 1 ||
                 !info->u32MaxOutputConnections) hr = APOERR_INVALID_CONNECTION_FORMAT;
    }
    CoTaskMemFree(info);
    if (FAILED(hr)) return hr;
    hr = strict(candidate->QueryInterface(IID_PPV_ARGS(&rt_)));
    if (FAILED(hr) || !rt_) return FAILED(hr) ? hr : E_NOINTERFACE;
    hr = strict(candidate->QueryInterface(IID_PPV_ARGS(&config_)));
    if (FAILED(hr) || !config_) return FAILED(hr) ? hr : E_NOINTERFACE;
    clsid_ = original;
    apo_ = candidate;
    return S_OK;
}

HRESULT OriginalChild::Initialize(UINT32 size, const BYTE* data)
{
    if (state_ != State::Bound) return E_UNEXPECTED;
    // Keep the original layout, including the borrowed v3 services. A v3
    // service provider must never be treated as a v2 effects property store.
#ifdef INLINEEQ_APO_C2_JBL
    APOInitSystemEffects3 copy{};
    if (size != sizeof(copy)) return E_INVALIDARG;
#else
    APOInitSystemEffects2 copy{};
    if (size != sizeof(APOInitSystemEffects) && size != sizeof(copy)) return E_INVALIDARG;
#endif
    std::memcpy(&copy, data, size);
    copy.APOInit.clsid = clsid_;
    const HRESULT hr = strict(apo_->Initialize(size, reinterpret_cast<BYTE*>(&copy)));
    state_ = SUCCEEDED(hr) ? State::Ready : State::Failed;
    return hr;
}

HRESULT OriginalChild::Supports(bool input, IAudioMediaType* opposite, IAudioMediaType* requested) const
{
    if (state_ != State::Ready && state_ != State::Locked) return APOERR_NOT_INITIALIZED;
    Microsoft::WRL::ComPtr<IAudioMediaType> reply;
    const HRESULT hr = input ? apo_->IsInputFormatSupported(opposite, requested, &reply)
                             : apo_->IsOutputFormatSupported(opposite, requested, &reply);
    if (FAILED(hr)) return hr;
    // A closest match would change the identity contract. Release any suggestion.
    if (hr != S_OK || !reply) return APOERR_FORMAT_NOT_SUPPORTED;
    if (reply.Get() != requested)
    {
        LinearAudioFormat a{}, b{};
        BOOL compressed = TRUE;
        if (reply->IsCompressedFormat(&compressed) != S_OK || compressed ||
            !ParseLinearFormat(reply->GetAudioFormat(), a) ||
            !ParseLinearFormat(requested->GetAudioFormat(), b) || !(a == b))
            return APOERR_FORMAT_NOT_SUPPORTED;
    }
    return S_OK;
}

HRESULT OriginalChild::Lock(const APO_CONNECTION_DESCRIPTOR& input, const APO_CONNECTION_DESCRIPTOR& output)
{
    if (state_ != State::Ready) return E_UNEXPECTED;
    // A caller can go directly to LockForProcess without negotiating first.
    HRESULT hr = Supports(true, output.pFormat, input.pFormat);
    if (FAILED(hr)) return hr;
    hr = Supports(false, input.pFormat, output.pFormat);
    if (FAILED(hr)) return hr;
    auto in = input, out = output;
    auto* pi = &in;
    auto* po = &out;
    hr = strict(config_->LockForProcess(1, &pi, 1, &po));
    if (FAILED(hr)) return hr;
    state_ = State::Locked;
    const UINT32 frames = input.u32MaxFrameCount;
    if (rt_->CalcInputFrames(frames) != frames || rt_->CalcOutputFrames(frames) != frames)
        hr = APOERR_INVALID_OUTPUT_MAXFRAMECOUNT;
    else
    {
        latency_ = -1;
        hr = strict(apo_->GetLatency(&latency_));
        if (SUCCEEDED(hr) && latency_ < 0) hr = E_UNEXPECTED;
    }
    if (SUCCEEDED(hr))
    {
#ifdef INLINEEQ_APO_C2_JBL
        observer_->ChildIdentity(clsid_, metadata_, latency_);
#endif
        resetFailed_.store(false, std::memory_order_relaxed);
        return S_OK;
    }
    // A successful child lock is owned even when a subsequent check fails.
    const HRESULT rollback = Unlock();
    return FAILED(rollback) ? rollback : hr;
}

HRESULT OriginalChild::Unlock()
{
    if (state_ != State::Locked) return APOERR_ALREADY_UNLOCKED;
    const HRESULT hr = strict(config_->UnlockForProcess());
    state_ = SUCCEEDED(hr) ? State::Ready : State::Failed;
    latency_ = 0;
    return hr;
}

HRESULT OriginalChild::Reset()
{
    if (state_ != State::Ready && state_ != State::Locked) return APOERR_NOT_INITIALIZED;
    const HRESULT hr = strict(apo_->Reset());
    // Never continue a failed processing interval; still owe the child its unlock.
    if (FAILED(hr)) resetFailed_.store(true, std::memory_order_relaxed);
    return hr;
}

HRESULT OriginalChild::GetLatency(HNSTIME* time) const
{
    if (state_ != State::Locked) return APOERR_ALREADY_UNLOCKED;
    *time = latency_; // InlineEQ adds no delay of its own.
    return S_OK;
}

bool OriginalChild::Process(const APO_CONNECTION_PROPERTY& input, APO_CONNECTION_PROPERTY& output,
                            UINT32 stride) const noexcept
{
    // Parent has checked the lock, flags and frame bound. A silent input can
    // generate a valid tail, so even then require real storage for a nonempty call.
    if (resetFailed_.load(std::memory_order_relaxed)) return false;
    const UINT32 frames = input.u32ValidFrameCount;
    const auto src = input.pBuffer, dst = output.pBuffer;
    if (frames && (!src || !dst)) return false;
    if (src != dst && (src < dst ? dst - src : src - dst) < size_t(frames) * stride) return false;
    const auto isV2 = [](const APO_CONNECTION_PROPERTY& p) {
        return p.u32Signature == APO_CONNECTION_PROPERTY_V2_SIGNATURE;
    };
    if ((!isV2(input) && input.u32Signature != APO_CONNECTION_PROPERTY_SIGNATURE) ||
        (!isV2(output) && output.u32Signature != APO_CONNECTION_PROPERTY_SIGNATURE)) return false;

    // The property structures may alias. Separate only the metadata; never
    // copy audio or read silent samples. Do not publish a redirected buffer.
    APO_CONNECTION_PROPERTY_V2 a{}, b{};
    a.property = input;
    if (isV2(input)) a.u64QPCTime = reinterpret_cast<const APO_CONNECTION_PROPERTY_V2&>(input).u64QPCTime;
    b.property = {dst, 0, BUFFER_INVALID, output.u32Signature};
    if (isV2(output)) b.u64QPCTime = reinterpret_cast<const APO_CONNECTION_PROPERTY_V2&>(output).u64QPCTime;
    auto* pi = &a.property;
    auto* po = &b.property;
    rt_->APOProcess(1, &pi, 1, &po);
#ifdef INLINEEQ_APO_C2_JBL
    observer_->ChildCalled(); // count actual returns, not parent attempts
#endif
    if (po != &b.property || po->pBuffer != dst || po->u32Signature != output.u32Signature ||
        po->u32ValidFrameCount != frames ||
        (po->u32BufferFlags != BUFFER_VALID && po->u32BufferFlags != BUFFER_SILENT)) return false;
#ifdef INLINEEQ_APO_C2_JBL
    observer_->ChildFrames(po->u32ValidFrameCount);
#endif
    output.u32ValidFrameCount = frames;
    output.u32BufferFlags = po->u32BufferFlags;
    if (isV2(output)) reinterpret_cast<APO_CONNECTION_PROPERTY_V2&>(output).u64QPCTime = b.u64QPCTime;
    return true;
}
} // namespace InlineEqApo
