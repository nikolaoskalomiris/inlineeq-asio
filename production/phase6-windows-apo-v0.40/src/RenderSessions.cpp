// Diagnostic only. Enumerate existing active render sessions without creating
// a stream or capturing content. A session is not an APO instance or a tab.
#include <windows.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <propsys.h>
#include <initguid.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <cstdio>
#include <cwchar>
#include <memory>

HRESULT InspectRenderCapabilities(IMMDevice* device);

namespace
{
using Microsoft::WRL::ComPtr;
using DeviceId = std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)>;

void PrintSession(IAudioSessionControl* session, const wchar_t* id)
{
    ComPtr<IAudioSessionControl2> control;
    DWORD pid = 0;
    HRESULT hr = session->QueryInterface(IID_PPV_ARGS(&control));
    if (SUCCEEDED(hr)) hr = control->GetProcessId(&pid);
    wchar_t image[MAX_PATH]{};
    const wchar_t* name = L"unknown";
    if (hr == S_OK && pid)
    {
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (process)
        {
            DWORD size = ARRAYSIZE(image);
            if (QueryFullProcessImageNameW(process, 0, image, &size))
            {
                const auto* slash = std::wcsrchr(image, L'\\');
                name = slash ? slash + 1 : image;
            }
            CloseHandle(process);
        }
    }
    std::printf("ACTIVE endpoint=%ls pid=%lu image=%ls pid_hr=0x%08lX ", id, pid, name,
                static_cast<unsigned long>(hr));
    ComPtr<IAudioMeterInformation> meter;
    hr = session->QueryInterface(IID_PPV_ARGS(&meter));
    float peak = 0;
    for (int i = 0; i < 10 && SUCCEEDED(hr); ++i)
    {
        if (i) Sleep(50);
        float value = 0;
        hr = meter->GetPeakValue(&value);
        if (value > peak) peak = value;
    }
    if (hr == S_OK) std::printf("session_peak=%.6f\n", peak);
    else std::printf("session_peak=unknown meter_hr=0x%08lX\n", static_cast<unsigned long>(hr));
}

HRESULT Inspect(IMMDevice* device, unsigned& active, bool capabilities)
{
    wchar_t* raw = nullptr;
    HRESULT hr = device->GetId(&raw);
    DeviceId id(raw, CoTaskMemFree);
    if (FAILED(hr) || !raw) return FAILED(hr) ? hr : E_POINTER;
    if (capabilities)
    {
        ComPtr<IPropertyStore> store;
        PROPVARIANT name{};
        hr = device->OpenPropertyStore(STGM_READ, &store);
        if (hr == S_OK && store) hr = store->GetValue(PKEY_Device_FriendlyName,&name);
        const bool known = hr == S_OK && name.vt == VT_LPWSTR && name.pwszVal;
        std::printf("RENDER_CAPS endpoint=%ls name=%ls\n",id.get(),known ? name.pwszVal : L"unknown");
        PropVariantClear(&name);
        return InspectRenderCapabilities(device);
    }
    ComPtr<IAudioSessionManager2> manager;
    hr = device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                          reinterpret_cast<void**>(manager.GetAddressOf()));
    if (FAILED(hr)) return hr;
    ComPtr<IAudioSessionEnumerator> sessions;
    hr = manager->GetSessionEnumerator(&sessions);
    if (FAILED(hr)) return hr;
    int count = 0;
    hr = sessions->GetCount(&count);
    if (FAILED(hr)) return hr;
    for (int i = 0; i < count; ++i)
    {
        ComPtr<IAudioSessionControl> session;
        hr = sessions->GetSession(i, &session);
        if (FAILED(hr)) return hr;
        AudioSessionState state{};
        hr = session->GetState(&state);
        if (FAILED(hr)) return hr;
        if (state != AudioSessionStateActive) continue;
        ++active;
        PrintSession(session.Get(), id.get());
    }
    return S_OK;
}

HRESULT Enumerate(bool capabilities)
{
    ComPtr<IMMDeviceEnumerator> devices;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices));
    if (FAILED(hr)) return hr;
    ComPtr<IMMDevice> current;
    if (devices->GetDefaultAudioEndpoint(eRender, eMultimedia, &current) == S_OK)
    {
        wchar_t* id = nullptr;
        if (current->GetId(&id) == S_OK) std::printf("DEFAULT_MULTIMEDIA=%ls\n", id);
        CoTaskMemFree(id);
    }
    ComPtr<IMMDeviceCollection> collection;
    hr = devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &collection);
    if (FAILED(hr)) return hr;
    UINT count = 0;
    hr = collection->GetCount(&count);
    if (FAILED(hr)) return hr;
    unsigned active = 0, errors = 0;
    for (UINT i = 0; i < count; ++i)
    {
        ComPtr<IMMDevice> device;
        hr = collection->Item(i, &device);
        if (hr == S_OK) hr = device ? Inspect(device.Get(), active, capabilities) : E_POINTER;
        if (hr != S_OK)
        {
            std::printf("%s_SCAN_ERROR index=%u hr=0x%08lX\n", capabilities ? "CAPS" : "SESSION", i, static_cast<unsigned long>(hr));
            ++errors;
        }
    }
    if (capabilities)
        std::printf("RENDER_ENDPOINTS=%u SCAN_ERRORS=%u STREAM_OPENED=NO ACTIVE_OFFLOAD=UNKNOWN APO_PROCESS=NOT_MEASURED\n",
                    count, errors);
    else
        std::printf("RENDER_ENDPOINTS=%u ACTIVE_SESSIONS=%u SCAN_ERRORS=%u APO_PROCESS=NOT_MEASURED\n",
                    count, active, errors);
    return errors ? E_FAIL : S_OK;
}
}

int ListActiveRender(bool capabilities)
{
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(hr))
    {
        hr = Enumerate(capabilities);
        CoUninitialize();
    }
    if (FAILED(hr)) std::printf("%s_SCAN_FAILED=0x%08lX\n", capabilities ? "CAPS" : "SESSION", static_cast<unsigned long>(hr));
    return hr == S_OK ? 0 : 1;
}
