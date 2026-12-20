#pragma once

// Manual diagnostics only. A process-tree tap is not evidence of endpoint
// placement and does not isolate a particular browser tab. No renderer.
#include <windows.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wrl.h>
#include <cstdio>
#include <cwchar>
#include <memory>

namespace InlineEqApo::Diagnostic
{
using Microsoft::WRL::ComPtr;

class ChromeTap final
{
    class Activation final : public Microsoft::WRL::RuntimeClass<
        Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        IActivateAudioInterfaceCompletionHandler, Microsoft::WRL::FtmBase>
    {
    public:
        HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        HRESULT result = E_PENDING;
        ComPtr<IAudioClient> client;
        ~Activation() { if (done) CloseHandle(done); }
        HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* operation) override
        {
            ComPtr<IUnknown> object;
            HRESULT activated = E_FAIL;
            result = operation->GetActivateResult(&activated, &object);
            if (result == S_OK) result = activated;
            if (result == S_OK) result = object ? object.As(&client) : E_POINTER;
            SetEvent(done);
            return S_OK;
        }
    };
    std::unique_ptr<void, decltype(&CloseHandle)> process_{nullptr, CloseHandle};
    ComPtr<Activation> activation_;
    ComPtr<IActivateAudioInterfaceAsyncOperation> operation_;
    DWORD pid_ = 0;
public:
    ComPtr<IAudioCaptureClient> capture;
    bool CheckChrome(DWORD pid)
    {
        process_.reset(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid));
        wchar_t image[MAX_PATH]{};
        DWORD size = ARRAYSIZE(image);
        if (!process_ || !QueryFullProcessImageNameW(process_.get(), 0, image, &size)) return false;
        const auto* slash = std::wcsrchr(image, L'\\');
        if (!slash || _wcsicmp(slash + 1, L"chrome.exe")) return false;
        pid_ = pid;
        return true;
    }
    DWORD ProcessWait() const { return WaitForSingleObject(process_.get(), 0); }
    bool OnlySession(IMMDevice* device) const
    {
        if (!pid_ || ProcessWait() != WAIT_TIMEOUT) return false;
        ComPtr<IAudioSessionManager2> manager;
        if (device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                             reinterpret_cast<void**>(manager.GetAddressOf())) != S_OK) return false;
        ComPtr<IAudioSessionEnumerator> list;
        if (manager->GetSessionEnumerator(&list) != S_OK) return false;
        int count = 0, matched = 0;
        if (list->GetCount(&count) != S_OK) return false;
        for (int i = 0; i < count; ++i)
        {
            ComPtr<IAudioSessionControl> entry;
            AudioSessionState state{};
            if (list->GetSession(i, &entry) != S_OK || entry->GetState(&state) != S_OK) return false;
            if (state != AudioSessionStateActive) continue;
            ComPtr<IAudioSessionControl2> control;
            DWORD actual = 0;
            if (entry.As(&control) != S_OK || control->GetProcessId(&actual) != S_OK) return false;
            if (actual != pid_)
            {
                std::printf("LIVE_TARGET unexpected_active_pid=%lu expected=%lu\n", actual, pid_);
                return false;
            }
            ++matched;
        }
        std::printf("LIVE_TARGET active_matches=%d pid=%lu\n", matched, pid_);
        return matched == 1;
    }
    HRESULT Open(const WAVEFORMATEX* mix)
    {
        if (!pid_ || ProcessWait() != WAIT_TIMEOUT || activation_) return E_UNEXPECTED;
        AUDIOCLIENT_ACTIVATION_PARAMS parameters{};
        parameters.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
        parameters.ProcessLoopbackParams.TargetProcessId = pid_;
        parameters.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
        PROPVARIANT args{};
        args.vt = VT_BLOB;
        args.blob = {sizeof(parameters), reinterpret_cast<BYTE*>(&parameters)};
        activation_ = Microsoft::WRL::Make<Activation>();
        if (!activation_ || !activation_->done) return E_OUTOFMEMORY;
        HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
            __uuidof(IAudioClient), &args, activation_.Get(), &operation_);
        if (hr != S_OK) return hr;
        if (WaitForSingleObject(activation_->done, 5000) != WAIT_OBJECT_0) return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        if (activation_->result != S_OK) return activation_->result;
        hr = activation_->client->Initialize(AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM, 1000000, 0, mix, nullptr);
        if (hr != S_OK) return hr;
        return activation_->client->GetService(IID_PPV_ARGS(&capture));
    }
    HRESULT Start() { return activation_->client->Start(); }
    HRESULT Stop() { return activation_->client->Stop(); }
    void Close()
    {
        capture.Reset();
        operation_.Reset();
        activation_.Reset();
    }
};
} // namespace InlineEqApo::Diagnostic
