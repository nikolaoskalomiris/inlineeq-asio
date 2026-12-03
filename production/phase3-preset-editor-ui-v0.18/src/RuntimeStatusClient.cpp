#include "RuntimeStatusClient.h"

#include <windows.h>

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

    HANDLE get() const { return value_; }

    void reset(HANDLE value = nullptr)
    {
        if (value_)
            CloseHandle(value_);
        value_ = value;
    }

private:
    HANDLE value_ = nullptr;
};

class MutexLease
{
public:
    explicit MutexLease(HANDLE mutex) : mutex_(mutex) {}

    ~MutexLease()
    {
        if (owned_ && mutex_)
            ReleaseMutex(mutex_);
    }

    void setOwned() { owned_ = true; }

private:
    HANDLE mutex_ = nullptr;
    bool owned_ = false;
};

class MappedView
{
public:
    explicit MappedView(void* value) : value_(value) {}

    ~MappedView()
    {
        if (value_)
            UnmapViewOfFile(value_);
    }

private:
    void* value_ = nullptr;
};

bool isUnavailableError(DWORD error)
{
    return error == ERROR_FILE_NOT_FOUND ||
           error == ERROR_INVALID_HANDLE;
}
} // namespace

namespace InlineEqRuntimeStatusClient
{
RequestResult request(Response& response)
{
    using namespace InlineEqRuntimeStatus;

    response = Response{};

    UniqueHandle clientMutex(
        CreateMutexW(nullptr, FALSE, kClientMutexName));

    if (!clientMutex.get())
    {
        response.error =
            L"Could not create/open runtime-status client mutex.";
        return RequestResult::SystemError;
    }

    MutexLease mutexLease(clientMutex.get());

    const DWORD mutexWait =
        WaitForSingleObject(
            clientMutex.get(),
            kClientTimeoutMs);

    if (mutexWait != WAIT_OBJECT_0 &&
        mutexWait != WAIT_ABANDONED)
    {
        response.error =
            L"Timed out acquiring runtime-status client mutex.";
        return RequestResult::Timeout;
    }

    mutexLease.setOwned();

    UniqueHandle mapping(
        OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            kMappingName));

    if (!mapping.get())
    {
        const DWORD error = GetLastError();
        response.error =
            L"Runtime status is unavailable. Is the InlineEQ ASIO stream "
            L"allocated?";
        return isUnavailableError(error)
            ? RequestResult::Unavailable
            : RequestResult::SystemError;
    }

    auto* control =
        static_cast<ControlBlock*>(
            MapViewOfFile(
                mapping.get(),
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(ControlBlock)));

    if (!control)
    {
        response.error =
            L"Could not map runtime-status control block.";
        return RequestResult::SystemError;
    }

    MappedView mapped(control);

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

    if (!requestEvent.get() || !responseEvent.get())
    {
        const DWORD error = GetLastError();
        response.error =
            L"Runtime-status control events are unavailable.";
        return isUnavailableError(error)
            ? RequestResult::Unavailable
            : RequestResult::SystemError;
    }

    if (control->magic != kMagic ||
        control->version != kVersion)
    {
        response.error =
            L"Unexpected runtime-status protocol version.";
        return RequestResult::ProtocolError;
    }

    ResetEvent(responseEvent.get());

    const LONG requestSequence =
        InterlockedIncrement(
            &control->requestSequence);

    if (!SetEvent(requestEvent.get()))
    {
        response.error =
            L"Could not signal runtime-status request.";
        return RequestResult::SystemError;
    }

    const DWORD responseWait =
        WaitForSingleObject(
            responseEvent.get(),
            kClientTimeoutMs);

    if (responseWait != WAIT_OBJECT_0)
    {
        response.error =
            L"Timed out waiting for runtime-status response.";
        return RequestResult::Timeout;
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

    const Snapshot snapshot = control->snapshot;

    if (responseSequence != requestSequence)
    {
        response.error =
            L"Runtime-status response sequence mismatch.";
        return RequestResult::ProtocolError;
    }

    if (resultValue !=
        static_cast<LONG>(Result::Success))
    {
        response.error =
            L"Runtime-status request failed.";
        return RequestResult::ServerError;
    }

    response.snapshot = snapshot;
    return RequestResult::Success;
}
} // namespace InlineEqRuntimeStatusClient
