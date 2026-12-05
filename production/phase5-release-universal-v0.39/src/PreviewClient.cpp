#include "PreviewClient.h"

#include <windows.h>

#include <cwchar>

#include "PreviewControl.h"

namespace
{
class UniqueHandle
{
public:
    explicit UniqueHandle(HANDLE value = nullptr)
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

    UniqueHandle(UniqueHandle&& other) noexcept
        : value_(other.value_)
    {
        other.value_ = nullptr;
    }

    UniqueHandle& operator=(UniqueHandle&& other) noexcept
    {
        if (this != &other)
        {
            if (value_)
                CloseHandle(value_);

            value_ = other.value_;
            other.value_ = nullptr;
        }

        return *this;
    }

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
        InlineEqPreviewControl::ControlBlock* value = nullptr)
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

    MappedControl(MappedControl&& other) noexcept
        : value_(other.value_)
    {
        other.value_ = nullptr;
    }

    MappedControl& operator=(MappedControl&& other) noexcept
    {
        if (this != &other)
        {
            if (value_)
                UnmapViewOfFile(value_);

            value_ = other.value_;
            other.value_ = nullptr;
        }

        return *this;
    }

    InlineEqPreviewControl::ControlBlock* get() const
    {
        return value_;
    }

private:
    InlineEqPreviewControl::ControlBlock* value_ = nullptr;
};

bool encodeFilterType(
    InlineEqPreset::FilterType input,
    LONG& output)
{
    using WireType = InlineEqPreviewControl::FilterType;

    switch (input)
    {
    case InlineEqPreset::FilterType::Peaking:
        output = static_cast<LONG>(WireType::Peaking);
        return true;

    case InlineEqPreset::FilterType::LowShelf:
        output = static_cast<LONG>(WireType::LowShelf);
        return true;

    case InlineEqPreset::FilterType::HighShelf:
        output = static_cast<LONG>(WireType::HighShelf);
        return true;
    }

    return false;
}

InlineEqPreviewClient::RequestResult openControl(
    UniqueHandle& mapping,
    MappedControl& mapped,
    UniqueHandle& requestEvent,
    UniqueHandle& responseEvent,
    InlineEqPreviewControl::ControlBlock*& control,
    InlineEqPreviewClient::State& state)
{
    using InlineEqPreviewClient::RequestResult;
    using namespace InlineEqPreviewControl;

    mapping = UniqueHandle(
        OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            kMappingName));

    if (!mapping.get())
    {
        state.error =
            L"Preview control mapping is unavailable. Is the compatible InlineEQ proxy stream active?";
        return RequestResult::Unavailable;
    }

    mapped = MappedControl(
        static_cast<ControlBlock*>(
            MapViewOfFile(
                mapping.get(),
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(ControlBlock))));

    control = mapped.get();

    if (!control)
    {
        state.error =
            L"Could not map preview control block.";
        return RequestResult::MappingError;
    }

    requestEvent = UniqueHandle(
        OpenEventW(
            EVENT_MODIFY_STATE | SYNCHRONIZE,
            FALSE,
            kRequestEventName));

    responseEvent = UniqueHandle(
        OpenEventW(
            EVENT_MODIFY_STATE | SYNCHRONIZE,
            FALSE,
            kResponseEventName));

    if (!requestEvent.get() ||
        !responseEvent.get())
    {
        state.error =
            L"Preview control events are unavailable.";
        return RequestResult::EventsUnavailable;
    }

    if (control->magic != kMagic ||
        control->version != kVersion)
    {
        state.error =
            L"Unexpected preview control version.";
        return RequestResult::ProtocolError;
    }

    return RequestResult::Success;
}

void fillState(
    InlineEqPreviewControl::ControlBlock* control,
    InlineEqPreviewClient::State& state)
{
    state.previewActive =
        InterlockedCompareExchange(
            &control->previewActive,
            0,
            0) != 0;

    state.activeGeneration =
        control->activeGeneration;

    state.committedGeneration =
        control->committedGeneration;

    state.previewSignature =
        control->previewSignature;

    state.message =
        control->responseMessage;
}

InlineEqPreviewClient::RequestResult synchronousCommand(
    InlineEqPreviewControl::Command command,
    InlineEqPreviewClient::State& state)
{
    using InlineEqPreviewClient::RequestResult;
    using namespace InlineEqPreviewControl;

    state = InlineEqPreviewClient::State{};

    UniqueHandle clientMutex(
        CreateMutexW(
            nullptr,
            FALSE,
            kClientMutexName));

    if (!clientMutex.get())
    {
        state.error =
            L"Could not create/open preview client mutex.";
        return RequestResult::Busy;
    }

    const DWORD mutexWait =
        WaitForSingleObject(
            clientMutex.get(),
            kSynchronousTimeoutMs);

    if (mutexWait != WAIT_OBJECT_0 &&
        mutexWait != WAIT_ABANDONED)
    {
        state.error =
            L"Timed out acquiring preview client mutex.";
        return RequestResult::Busy;
    }

    MutexLease lease(
        clientMutex.get());

    UniqueHandle mapping;
    MappedControl mapped;
    UniqueHandle requestEvent;
    UniqueHandle responseEvent;
    ControlBlock* control = nullptr;

    const RequestResult opened =
        openControl(
            mapping,
            mapped,
            requestEvent,
            responseEvent,
            control,
            state);

    if (opened != RequestResult::Success)
        return opened;

    ResetEvent(
        responseEvent.get());

    InterlockedExchange(
        &control->command,
        static_cast<LONG>(command));

    const LONG sequence =
        InterlockedIncrement(
            &control->requestSequence);

    if (!SetEvent(
            requestEvent.get()))
    {
        state.error =
            L"Could not signal preview request event.";
        return RequestResult::SignalError;
    }

    const ULONGLONG deadline =
        GetTickCount64() +
        static_cast<ULONGLONG>(
            kSynchronousTimeoutMs);

    for (;;)
    {
        const ULONGLONG now =
            GetTickCount64();

        if (now >= deadline)
        {
            state.error =
                L"Timed out waiting for preview response.";
            return RequestResult::ResponseTimeout;
        }

        const DWORD remaining =
            static_cast<DWORD>(
                deadline - now);

        const DWORD wait =
            WaitForSingleObject(
                responseEvent.get(),
                remaining);

        if (wait != WAIT_OBJECT_0)
        {
            state.error =
                L"Timed out waiting for preview response.";
            return RequestResult::ResponseTimeout;
        }

        const LONG responseSequence =
            InterlockedCompareExchange(
                &control->responseSequence,
                0,
                0);

        // An asynchronous Preview that was already being prepared can finish
        // after this synchronous command is submitted. Ignore that stale
        // response and keep waiting for this command's sequence.
        if (responseSequence != sequence)
            continue;

        const LONG result =
            InterlockedCompareExchange(
                &control->result,
                0,
                0);

        state.serverResponded = true;
        fillState(
            control,
            state);

        return
            result ==
                    static_cast<LONG>(
                        Result::Success)
                ? RequestResult::Success
                : RequestResult::ServerError;
    }
}
} // namespace

namespace InlineEqPreviewClient
{
RequestResult status(
    State& state)
{
    return synchronousCommand(
        InlineEqPreviewControl::Command::Status,
        state);
}

RequestResult submitPreview(
    const InlineEqPreset::PresetDefinition& preset,
    State& state)
{
    using namespace InlineEqPreviewControl;

    state = State{};

    if (preset.channels[0] < 0 ||
        preset.channels[1] < 0 ||
        preset.channels[0] == preset.channels[1] ||
        preset.filters.size() > kMaxFilterCount)
    {
        state.error =
            L"Preview preset exceeds the v2 filter capacity.";
        return RequestResult::InvalidPreset;
    }

    PresetPayload payload{};
    payload.channel0 =
        static_cast<LONG>(
            preset.channels[0]);
    payload.channel1 =
        static_cast<LONG>(
            preset.channels[1]);
    payload.filterCount =
        static_cast<LONG>(
            preset.filters.size());
    payload.preampDb =
        preset.preampDb;

    for (std::size_t index = 0;
         index < preset.filters.size();
         ++index)
    {
        LONG type = 0;
        if (!encodeFilterType(
                preset.filters[index].type,
                type))
        {
            state.error =
                L"Preview preset contains an unsupported filter type.";
            return RequestResult::InvalidPreset;
        }

        payload.filters[index].type =
            type;
        payload.filters[index].frequencyHz =
            preset.filters[index].frequencyHz;
        payload.filters[index].gainDb =
            preset.filters[index].gainDb;
        payload.filters[index].q =
            preset.filters[index].q;
    }

    UniqueHandle clientMutex(
        CreateMutexW(
            nullptr,
            FALSE,
            kClientMutexName));

    if (!clientMutex.get())
    {
        state.error =
            L"Could not create/open preview client mutex.";
        return RequestResult::Busy;
    }

    const DWORD mutexWait =
        WaitForSingleObject(
            clientMutex.get(),
            0);

    if (mutexWait != WAIT_OBJECT_0 &&
        mutexWait != WAIT_ABANDONED)
    {
        return RequestResult::Busy;
    }

    MutexLease lease(
        clientMutex.get());

    UniqueHandle mapping;
    MappedControl mapped;
    UniqueHandle requestEvent;
    UniqueHandle responseEvent;
    ControlBlock* control = nullptr;

    const RequestResult opened =
        openControl(
            mapping,
            mapped,
            requestEvent,
            responseEvent,
            control,
            state);

    if (opened != RequestResult::Success)
        return opened;

    // Publish payload with an odd/even seqlock. The non-realtime worker copies
    // only a stable even version; no callback observes this shared structure.
    InterlockedIncrement(
        &control->payloadVersion);
    MemoryBarrier();

    control->payload =
        payload;

    MemoryBarrier();
    InterlockedIncrement(
        &control->payloadVersion);

    InterlockedExchange(
        &control->command,
        static_cast<LONG>(
            Command::Preview));

    (void)InterlockedIncrement(
        &control->requestSequence);

    if (!SetEvent(
            requestEvent.get()))
    {
        state.error =
            L"Could not signal preview request event.";
        return RequestResult::SignalError;
    }

    // Submission is intentionally asynchronous. Do not read worker-owned
    // response/status fields here; status/restore commands synchronize through
    // the response event when those values are needed.
    return RequestResult::Success;
}

RequestResult restoreCommitted(
    State& state)
{
    return synchronousCommand(
        InlineEqPreviewControl::Command::RestoreCommitted,
        state);
}
} // namespace InlineEqPreviewClient
