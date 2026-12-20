#pragma once

// Probe-side stand-in for the Windows graph builder, NOT a transport or a
// model of Voicemeeter. One mode, two simultaneous streams, one mixed block.
#include "C2RenderPlan.h"
#include <wrl/client.h>
#include <array>
#include <initializer_list>

namespace InlineEqApo::C2
{
class TestGraph final
{
    struct Node
    {
        Microsoft::WRL::ComPtr<IAudioProcessingObject> apo;
        Microsoft::WRL::ComPtr<IAudioProcessingObjectConfiguration> config;
        Microsoft::WRL::ComPtr<IAudioProcessingObjectRT> rt;
        bool locked = false;

        HRESULT Start(CreateStage create, const RenderPlan& plan, REFCLSID role,
                      IAudioProcessingObject* child, const APOInitSystemEffects2& context,
                      IAudioMediaType* format, UINT32 capacity)
        {
            HRESULT hr = create(&plan, role, child, &apo);
            if (hr != S_OK) return hr;
            if (!apo) return E_UNEXPECTED;
            APO_REG_PROPERTIES* info = nullptr;
            hr = apo->GetRegistrationProperties(&info);
            const bool correct = hr == S_OK && info && info->clsid == role;
            CoTaskMemFree(info);
            if (!correct) return APOERR_INVALID_APO_CLSID;
            hr = apo.As(&config);
            if (hr != S_OK) return hr;
            hr = apo.As(&rt);
            if (hr != S_OK) return hr;
            auto init = context;
            const UINT32 size = plan.pre.slot == Slot::Lfx ? sizeof(APOInitSystemEffects) : sizeof(init);
            init.APOInit = {size, role};
            hr = apo->Initialize(size, reinterpret_cast<BYTE*>(&init));
            if (hr != S_OK) return hr;
            APO_CONNECTION_DESCRIPTOR input{APO_CONNECTION_BUFFER_TYPE_ALLOCATED, 0, capacity, format,
                                            APO_CONNECTION_DESCRIPTOR_SIGNATURE};
            auto output = input;
            auto* in = &input;
            auto* out = &output;
            hr = config->LockForProcess(1, &in, 1, &out);
            locked = hr == S_OK;
            return hr;
        }
        HRESULT Stop()
        {
            const auto hr = locked ? config->UnlockForProcess() : S_OK;
            locked = false;
            rt.Reset(); config.Reset(); apo.Reset();
            return hr;
        }
    };
    std::array<Node, 3> nodes_{};
    bool started_ = false;
    UINT32 capacity_ = 0; // nonzero only after all three locks succeed

    // Unlike a single in-place APO, this two-stream mixer needs independent
    // storage. Reject a malformed batch before touching either input.
    bool CanMix(const APO_CONNECTION_PROPERTY& a, const APO_CONNECTION_PROPERTY& b,
                const APO_CONNECTION_PROPERTY& mix) const noexcept
    {
        const auto frames = a.u32ValidFrameCount;
        if (!capacity_ || frames > capacity_ || frames != b.u32ValidFrameCount) return false;
        for (const auto* p : {&a, &b, &mix})
            if (p->u32Signature != APO_CONNECTION_PROPERTY_SIGNATURE || !p->pBuffer ||
                p->pBuffer % alignof(float)) return false;
        for (const auto* p : {&a, &b})
            if (p->u32BufferFlags != BUFFER_VALID && p->u32BufferFlags != BUFFER_SILENT) return false;
        const size_t bytes = size_t(frames) * 2 * sizeof(float);
        const auto separate = [bytes](UINT_PTR x, UINT_PTR y) {
            return (x < y ? y - x : x - y) >= bytes;
        };
        return separate(a.pBuffer, b.pBuffer) && separate(a.pBuffer, mix.pBuffer) &&
               separate(b.pBuffer, mix.pBuffer);
    }
public:
    TestGraph() = default;
    TestGraph(const TestGraph&) = delete;
    TestGraph& operator=(const TestGraph&) = delete;
    ~TestGraph() { Stop(); }

    // One attempt per graph. Do not expose a partially configured instance,
    // share child objects across streams or retry a failed child in place.
    // Snapshot one controller decision before even the first QueryInterface.
    // Child setup may reenter the controller and select a different next plan.
    HRESULT Start(CreateStage create, const RenderPlan plan,
                  const std::array<IAudioProcessingObject*, 3> children,
                  const APOInitSystemEffects2 context, IAudioMediaType* format, UINT32 capacity)
    {
        if (started_) return APOERR_ALREADY_INITIALIZED;
        started_ = true;
        if (!create || !format || !capacity || !plan.Valid() || context.InitializeForDiscoveryOnly)
            return E_INVALIDARG;
        std::array<Microsoft::WRL::ComPtr<IUnknown>, 3> identities;
        for (size_t i = 0; i < children.size(); ++i)
        {
            if (!children[i]) return E_POINTER;
            const HRESULT hr = children[i]->QueryInterface(IID_PPV_ARGS(&identities[i]));
            if (hr != S_OK || !identities[i]) return E_NOINTERFACE;
            for (size_t j = 0; j < i; ++j)
                if (identities[i].Get() == identities[j].Get()) return E_INVALIDARG;
        }
        for (size_t i = 0; i < nodes_.size(); ++i)
        {
            const auto hr = nodes_[i].Start(create, plan, i == 2 ? PostMix : PreMix,
                                            children[i], context, format, capacity);
            if (hr != S_OK)
            {
                const auto cleanup = Stop();
                if (FAILED(cleanup)) return cleanup;
                return FAILED(hr) ? hr : E_UNEXPECTED;
            }
        }
        capacity_ = capacity;
        return S_OK;
    }
    HRESULT Stop()
    {
        capacity_ = 0;
        HRESULT first = S_OK;
        for (auto i = nodes_.rbegin(); i != nodes_.rend(); ++i)
        {
            const auto hr = i->Stop();
            if (first == S_OK && hr != S_OK) first = FAILED(hr) ? hr : E_UNEXPECTED;
        }
        return first;
    }
    bool Ready() const noexcept { return capacity_ != 0; }
    HRESULT Latency(size_t index, HNSTIME* time) const
    {
        if (!Ready() || index >= nodes_.size()) return E_UNEXPECTED;
        return nodes_[index].apo->GetLatency(time);
    }

    // The host mixes only validated outputs. A bad block does not select a
    // different owner or forward the surviving stream on its own.
    bool Process(APO_CONNECTION_PROPERTY& a, APO_CONNECTION_PROPERTY& b,
                 APO_CONNECTION_PROPERTY& mix) const noexcept
    {
        mix.u32ValidFrameCount = 0;
        mix.u32BufferFlags = BUFFER_INVALID;
        if (!CanMix(a, b, mix)) return false;
        const auto frames = a.u32ValidFrameCount;
        const auto run = [this, frames](size_t i, APO_CONNECTION_PROPERTY& block) {
            auto* p = &block;
            nodes_[i].rt->APOProcess(1, &p, 1, &p);
            return block.u32ValidFrameCount == frames &&
                (block.u32BufferFlags == BUFFER_VALID || block.u32BufferFlags == BUFFER_SILENT);
        };
        if (!run(0, a) || !run(1, b)) return false;
        const auto* x = reinterpret_cast<const float*>(a.pBuffer);
        const auto* y = reinterpret_cast<const float*>(b.pBuffer);
        auto* z = reinterpret_cast<float*>(mix.pBuffer);
        mix.u32ValidFrameCount = frames;
        mix.u32BufferFlags = BUFFER_SILENT;
        if (a.u32BufferFlags == BUFFER_VALID || b.u32BufferFlags == BUFFER_VALID)
        {
            mix.u32BufferFlags = BUFFER_VALID;
            for (size_t i = 0; i < size_t(frames) * 2; ++i)
                z[i] = (a.u32BufferFlags == BUFFER_VALID ? x[i] : 0.0f) +
                       (b.u32BufferFlags == BUFFER_VALID ? y[i] : 0.0f);
        }
        return run(2, mix);
    }
};
} // namespace InlineEqApo::C2
