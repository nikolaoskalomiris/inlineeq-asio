#include "LivePresetClient.h"

#include <windows.h>

#include <cwchar>
#include <utility>

namespace
{
class UniqueHandle
{
public:
    UniqueHandle() = default;
    explicit UniqueHandle(HANDLE value) : value_(value) {}

    ~UniqueHandle()
    {
        if (value_)
            CloseHandle(value_);
    }

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;

    HANDLE get() const
    {
        return value_;
    }

private:
    HANDLE value_ = nullptr;
};

class MutexLease
{
public:
    explicit MutexLease(HANDLE mutex)
        : mutex_(mutex)
    {
    }

    ~MutexLease()
    {
        if (mutex_)
            ReleaseMutex(mutex_);
    }

    MutexLease(const MutexLease&) = delete;
    MutexLease& operator=(const MutexLease&) = delete;

private:
    HANDLE mutex_ = nullptr;
};

class MappedControl
{
public:
    explicit MappedControl(
        InlineEqLivePresetControl::ControlBlock* value)
        : value_(value)
    {
    }

    ~MappedControl()
    {
        if (value_)
            UnmapViewOfFile(value_);
    }

    MappedControl(const MappedControl&) = delete;
    MappedControl& operator=(const MappedControl&) = delete;

    InlineEqLivePresetControl::ControlBlock* get() const
    {
        return value_;
    }

private:
    InlineEqLivePresetControl::ControlBlock* value_ = nullptr;
};
} // namespace

namespace InlineEqLivePresetClient
{
RequestResult request(
    InlineEqLivePresetControl::Command command,
    const std::wstring& path,
    Response& response)
{
    using namespace InlineEqLivePresetControl;

    response = Response{};

    UniqueHandle clientMutex(
        CreateMutexW(
            nullptr,
            FALSE,
            kClientMutexName));

    if (!clientMutex.get())
    {
        response.error =
            L"Could not create/open live-preset client mutex.";
        return RequestResult::ClientMutexError;
    }

    const DWORD mutexWait =
        WaitForSingleObject(
            clientMutex.get(),
            kClientTimeoutMs);

    if (mutexWait != WAIT_OBJECT_0 &&
        mutexWait != WAIT_ABANDONED)
    {
        response.error =
            L"Timed out acquiring live-preset client mutex.";
        return RequestResult::ClientMutexTimeout;
    }

    MutexLease mutexLease(
        clientMutex.get());

    UniqueHandle mapping(
        OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            kMappingName));

    if (!mapping.get())
    {
        response.error =
            L"Live-preset control mapping is unavailable. Is the proxy stream active?";
        return RequestResult::Unavailable;
    }

    MappedControl mapped(
        static_cast<ControlBlock*>(
            MapViewOfFile(
                mapping.get(),
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(ControlBlock))));

    ControlBlock* control =
        mapped.get();

    if (!control)
    {
        response.error =
            L"Could not map live-preset control block.";
        return RequestResult::MappingError;
    }

    UniqueHandle requestEvent(
        OpenEventW(
            EVENT_MODIFY_STATE | SYNCHRONIZE,
            FALSE,
            kRequestEventName));

    UniqueHandle responseEvent(
        OpenEventW(
            EVENT_MODIFY_STATE | SYNCHRONIZE,
            FALSE,
            kResponseEventName));

    if (!requestEvent.get() ||
        !responseEvent.get())
    {
        response.error =
            L"Live-preset control events are unavailable.";
        return RequestResult::EventsUnavailable;
    }

    if (control->magic != kMagic ||
        control->version != kVersion)
    {
        response.error =
            L"Unexpected live-preset control version.";
        return RequestResult::ProtocolError;
    }

    if (path.size() >= kPathChars)
    {
        response.error =
            L"Preset path is too long for control protocol v1.";
        return RequestResult::PathTooLong;
    }

    ResetEvent(
        responseEvent.get());

    control->requestPath[0] = L'\0';

    if (!path.empty())
    {
        wcsncpy_s(
            control->requestPath,
            kPathChars,
            path.c_str(),
            _TRUNCATE);
    }

    InterlockedExchange(
        &control->command,
        static_cast<LONG>(
            command));

    const LONG requestSequence =
        InterlockedIncrement(
            &control->requestSequence);

    if (!SetEvent(
            requestEvent.get()))
    {
        response.error =
            L"Could not signal live-preset request event.";
        return RequestResult::SignalError;
    }

    const DWORD responseWait =
        WaitForSingleObject(
            responseEvent.get(),
            kClientTimeoutMs);

    if (responseWait != WAIT_OBJECT_0)
    {
        response.error =
            L"Timed out waiting for live-preset response.";
        return RequestResult::ResponseTimeout;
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

    response.serverResponded = true;
    response.message =
        control->responseMessage;
    response.generation =
        control->generation;
    response.sourceFnv1a64 =
        control->sourceFnv1a64;
    response.preampDb =
        control->preampDb;

    if (responseSequence !=
        requestSequence)
    {
        response.error =
            L"Live-preset response sequence mismatch.";
        return RequestResult::SequenceMismatch;
    }

    return
        resultValue ==
                static_cast<LONG>(
                    Result::Success)
            ? RequestResult::Success
            : RequestResult::ServerError;
}

RequestResult status(
    Response& response)
{
    return request(
        InlineEqLivePresetControl::Command::Status,
        {},
        response);
}

RequestResult loadPreset(
    const std::wstring& path,
    Response& response)
{
    return request(
        InlineEqLivePresetControl::Command::LoadPreset,
        path,
        response);
}
} // namespace InlineEqLivePresetClient
