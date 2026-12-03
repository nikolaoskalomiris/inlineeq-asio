#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

#include "LivePresetControl.h"

namespace
{
struct HandleCloser
{
    HANDLE value = nullptr;

    ~HandleCloser()
    {
        if (value)
            CloseHandle(value);
    }
};

std::wstring fullPath(const wchar_t* input)
{
    if (!input || !*input)
        return {};

    const DWORD required =
        GetFullPathNameW(input, 0, nullptr, nullptr);
    if (required == 0)
        return {};

    std::vector<wchar_t> buffer(
        static_cast<std::size_t>(required) + 1u);

    const DWORD written =
        GetFullPathNameW(
            input,
            static_cast<DWORD>(buffer.size()),
            buffer.data(),
            nullptr);

    if (written == 0 || written >= buffer.size())
        return {};

    return std::wstring(buffer.data(), written);
}

int runRequest(
    InlineEqLivePresetControl::Command command,
    const std::wstring& path)
{
    using namespace InlineEqLivePresetControl;

    HandleCloser clientMutex;
    clientMutex.value =
        CreateMutexW(nullptr, FALSE, kClientMutexName);
    if (!clientMutex.value)
    {
        std::fwprintf(stderr, L"Could not create/open live-preset client mutex.\n");
        return 3;
    }

    const DWORD mutexWait =
        WaitForSingleObject(clientMutex.value, kClientTimeoutMs);
    if (mutexWait != WAIT_OBJECT_0 &&
        mutexWait != WAIT_ABANDONED)
    {
        std::fwprintf(stderr, L"Timed out acquiring live-preset client mutex.\n");
        return 4;
    }

    HANDLE mapping =
        OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, kMappingName);
    if (!mapping)
    {
        ReleaseMutex(clientMutex.value);
        std::fwprintf(
            stderr,
            L"Live-preset control mapping is unavailable. Is the proxy stream active?\n");
        return 5;
    }
    HandleCloser mappingCloser{mapping};

    auto* control = static_cast<ControlBlock*>(
        MapViewOfFile(
            mapping,
            FILE_MAP_ALL_ACCESS,
            0,
            0,
            sizeof(ControlBlock)));

    if (!control)
    {
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Could not map live-preset control block.\n");
        return 6;
    }

    HandleCloser requestEvent;
    requestEvent.value = OpenEventW(
        EVENT_MODIFY_STATE | SYNCHRONIZE,
        FALSE,
        kRequestEventName);

    HandleCloser responseEvent;
    responseEvent.value = OpenEventW(
        EVENT_MODIFY_STATE | SYNCHRONIZE,
        FALSE,
        kResponseEventName);

    if (!requestEvent.value || !responseEvent.value)
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Live-preset control events are unavailable.\n");
        return 7;
    }

    if (control->magic != kMagic ||
        control->version != kVersion)
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Unexpected live-preset control version.\n");
        return 8;
    }

    if (path.size() >= kPathChars)
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Preset path is too long for control protocol v1.\n");
        return 9;
    }

    ResetEvent(responseEvent.value);

    control->requestPath[0] = L'\0';
    if (!path.empty())
        wcsncpy_s(
            control->requestPath,
            kPathChars,
            path.c_str(),
            _TRUNCATE);

    InterlockedExchange(
        &control->command,
        static_cast<LONG>(command));

    const LONG requestSequence =
        InterlockedIncrement(&control->requestSequence);

    if (!SetEvent(requestEvent.value))
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Could not signal live-preset request event.\n");
        return 10;
    }

    const DWORD responseWait =
        WaitForSingleObject(
            responseEvent.value,
            kClientTimeoutMs);

    if (responseWait != WAIT_OBJECT_0)
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Timed out waiting for live-preset response.\n");
        return 11;
    }

    const LONG responseSequence =
        InterlockedCompareExchange(
            &control->responseSequence,
            0,
            0);

    const LONG resultValue =
        InterlockedCompareExchange(
            &control->result,
            0,
            0);

    std::wprintf(
        L"%ls\n"
        L"generation=%llu\n"
        L"sourceFnv1a64=%016llX\n"
        L"preampDb=%.6f\n",
        control->responseMessage,
        static_cast<unsigned long long>(control->generation),
        static_cast<unsigned long long>(control->sourceFnv1a64),
        control->preampDb);

    const bool sequenceMatches =
        responseSequence == requestSequence;

    UnmapViewOfFile(control);
    ReleaseMutex(clientMutex.value);

    if (!sequenceMatches)
    {
        std::fwprintf(stderr, L"Live-preset response sequence mismatch.\n");
        return 12;
    }

    return
        resultValue == static_cast<LONG>(Result::Success)
            ? 0
            : 13;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    using namespace InlineEqLivePresetControl;

    if (argc == 2 && _wcsicmp(argv[1], L"status") == 0)
        return runRequest(Command::Status, {});

    if (argc == 3 && _wcsicmp(argv[1], L"load") == 0)
    {
        const std::wstring path = fullPath(argv[2]);
        if (path.empty())
        {
            std::fwprintf(stderr, L"Could not resolve preset path.\n");
            return 2;
        }

        return runRequest(Command::LoadPreset, path);
    }

    std::fwprintf(
        stderr,
        L"Usage:\n"
        L"  InlineEqPresetControl.exe status\n"
        L"  InlineEqPresetControl.exe load <preset.json>\n");
    return 2;
}
