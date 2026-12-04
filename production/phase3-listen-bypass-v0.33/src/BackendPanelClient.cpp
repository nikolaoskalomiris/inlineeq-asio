#include "BackendPanelClient.h"

#include <cwchar>

#include <windows.h>

namespace
{
class UniqueHandle
{
public:
    UniqueHandle() = default;
    explicit UniqueHandle(HANDLE value)
        : value_(value)
    {
    }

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
        if (owned_ &&
            mutex_)
        {
            ReleaseMutex(
                mutex_);
        }
    }

    void setOwned()
    {
        owned_ = true;
    }

private:
    HANDLE mutex_ = nullptr;
    bool owned_ = false;
};

class MappedView
{
public:
    explicit MappedView(void* value)
        : value_(value)
    {
    }

    ~MappedView()
    {
        if (value_)
            UnmapViewOfFile(value_);
    }

private:
    void* value_ = nullptr;
};

bool isProtocolValid(
    const InlineEqBackendPanelControl::ControlBlock* control)
{
    return
        control &&
        control->magic ==
            InlineEqBackendPanelControl::kMagic &&
        control->version ==
            InlineEqBackendPanelControl::kVersion;
}

bool sameClsidText(
    const std::wstring& left,
    const std::wstring& right)
{
    return
        !left.empty() &&
        !right.empty() &&
        _wcsicmp(
            left.c_str(),
            right.c_str()) == 0;
}

void copyState(
    InlineEqBackendPanelControl::ControlBlock* control,
    InlineEqBackendPanelClient::State& state)
{
    state.liveControlAvailable = true;
    state.requestInProgress =
        InterlockedCompareExchange(
            &control->inProgress,
            0,
            0) != 0;
    state.asioResult =
        InterlockedCompareExchange(
            &control->asioResult,
            0,
            0);

    const HWND dispatcher =
        reinterpret_cast<HWND>(
            static_cast<std::uintptr_t>(
                control->dispatcherHwnd));

    if (dispatcher &&
        IsWindow(
            dispatcher))
    {
        DWORD processId = 0;
        GetWindowThreadProcessId(
            dispatcher,
            &processId);
        state.dispatcherProcessId =
            processId;
    }

    state.backendClsid =
        control->backendClsid;
    state.message =
        control->responseMessage;
}
} // namespace

namespace InlineEqBackendPanelClient
{
RequestResult status(
    State& state)
{
    using namespace InlineEqBackendPanelControl;

    state =
        State{};

    UniqueHandle mapping(
        OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            kMappingName));

    if (!mapping.get())
    {
        state.error =
            L"Live backend hardware-panel control is unavailable.";
        return RequestResult::Unavailable;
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
        state.error =
            L"Could not map live backend hardware-panel control.";
        return RequestResult::SystemError;
    }

    MappedView mapped(
        control);

    if (!isProtocolValid(
            control))
    {
        state.error =
            L"Unexpected live backend hardware-panel protocol version.";
        return RequestResult::ProtocolError;
    }

    copyState(
        control,
        state);

    return RequestResult::Success;
}

RequestResult open(
    const std::wstring& expectedBackendClsid,
    State& state)
{
    using namespace InlineEqBackendPanelControl;

    state =
        State{};

    UniqueHandle clientMutex(
        CreateMutexW(
            nullptr,
            FALSE,
            kClientMutexName));

    if (!clientMutex.get())
    {
        state.error =
            L"Could not create/open live hardware-panel client mutex.";
        return RequestResult::SystemError;
    }

    MutexLease lease(
        clientMutex.get());

    const DWORD mutexWait =
        WaitForSingleObject(
            clientMutex.get(),
            kClientTimeoutMs);

    if (mutexWait != WAIT_OBJECT_0 &&
        mutexWait != WAIT_ABANDONED)
    {
        state.error =
            L"Timed out acquiring live hardware-panel client ownership.";
        return RequestResult::Busy;
    }

    lease.setOwned();

    UniqueHandle mapping(
        OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            kMappingName));

    if (!mapping.get())
    {
        state.error =
            L"Live backend hardware-panel control is unavailable.";
        return RequestResult::Unavailable;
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
        state.error =
            L"Could not map live backend hardware-panel control.";
        return RequestResult::SystemError;
    }

    MappedView mapped(
        control);

    if (!isProtocolValid(
            control))
    {
        state.error =
            L"Unexpected live backend hardware-panel protocol version.";
        return RequestResult::ProtocolError;
    }

    copyState(
        control,
        state);

    if (!sameClsidText(
            expectedBackendClsid,
            state.backendClsid))
    {
        state.error =
            L"The selected ASIO device is not the backend owned by the live InlineEQ instance.";
        return RequestResult::BackendMismatch;
    }

    if (state.requestInProgress)
    {
        state.error =
            L"The live backend is already processing a hardware-panel request.";
        return RequestResult::Busy;
    }

    const HWND dispatcher =
        reinterpret_cast<HWND>(
            static_cast<std::uintptr_t>(
                control->dispatcherHwnd));

    if (!dispatcher ||
        !IsWindow(
            dispatcher))
    {
        state.error =
            L"The live backend hardware-panel dispatcher is unavailable.";
        return RequestResult::Unavailable;
    }

    UniqueHandle acceptedEvent(
        OpenEventW(
            EVENT_MODIFY_STATE |
                SYNCHRONIZE,
            FALSE,
            kAcceptedEventName));

    if (!acceptedEvent.get())
    {
        state.error =
            L"The live backend hardware-panel acceptance event is unavailable.";
        return RequestResult::Unavailable;
    }

    ResetEvent(
        acceptedEvent.get());

    if (state.dispatcherProcessId != 0)
    {
        // The user explicitly initiated this action from the foreground
        // InlineEQ panel. Allow the ASIO host process to foreground a vendor
        // control-panel window if the driver attempts to do so itself.
        AllowSetForegroundWindow(
            state.dispatcherProcessId);
    }

    const LONG requestSequence =
        InterlockedIncrement(
            &control->requestSequence);

    if (!PostMessageW(
            dispatcher,
            messageId(),
            static_cast<WPARAM>(
                requestSequence),
            0))
    {
        state.error =
            L"Could not post the live backend hardware-panel request.";
        return RequestResult::SignalError;
    }

    const DWORD acceptedWait =
        WaitForSingleObject(
            acceptedEvent.get(),
            kClientTimeoutMs);

    if (acceptedWait !=
        WAIT_OBJECT_0)
    {
        state.error =
            L"The audio host did not service the live hardware-panel request in time.";
        return RequestResult::AcceptanceTimeout;
    }

    const LONG acceptedSequence =
        InterlockedCompareExchange(
            &control->acceptedSequence,
            0,
            0);

    const LONG resultValue =
        InterlockedCompareExchange(
            &control->result,
            0,
            0);

    copyState(
        control,
        state);

    if (acceptedSequence !=
        requestSequence)
    {
        state.error =
            L"Live hardware-panel acceptance sequence mismatch.";
        return RequestResult::ProtocolError;
    }

    if (resultValue ==
        static_cast<LONG>(
            Result::Busy))
    {
        state.error =
            state.message.empty()
                ? L"The live backend hardware panel is already busy."
                : state.message;
        return RequestResult::Busy;
    }

    if (resultValue !=
            static_cast<LONG>(
                Result::Accepted) &&
        resultValue !=
            static_cast<LONG>(
                Result::Completed))
    {
        state.error =
            state.message.empty()
                ? L"The live backend rejected the hardware-panel request."
                : state.message;
        return RequestResult::SystemError;
    }

    return RequestResult::Success;
}
} // namespace InlineEqBackendPanelClient
