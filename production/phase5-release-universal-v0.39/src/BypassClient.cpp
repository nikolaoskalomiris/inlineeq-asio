#include "BypassClient.h"

#include <windows.h>

#include "InlineEqControl.h"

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

    HANDLE get() const
    {
        return value_;
    }

private:
    HANDLE value_ = nullptr;
};

class MappedControl
{
public:
    explicit MappedControl(
        YamahaInlineEqControl::ControlBlock* value = nullptr)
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

    YamahaInlineEqControl::ControlBlock* get() const
    {
        return value_;
    }

private:
    YamahaInlineEqControl::ControlBlock* value_ = nullptr;
};

enum class Operation
{
    Status,
    SetEnabled,
    Toggle
};

InlineEqBypassClient::Result transact(
    Operation operation,
    bool requestedValue,
    InlineEqBypassClient::State& state)
{
    using namespace YamahaInlineEqControl;
    using InlineEqBypassClient::Result;

    state = InlineEqBypassClient::State{};

    UniqueHandle mapping(
        OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            kMappingName));

    if (!mapping.get())
    {
        state.systemError =
            static_cast<std::uint32_t>(
                GetLastError());
        state.error =
            L"Inline EQ proxy control mapping is not available. Is the proxy running?";
        return Result::Unavailable;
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
        state.systemError =
            static_cast<std::uint32_t>(
                GetLastError());
        state.error =
            L"MapViewOfFile failed: " +
            std::to_wstring(
                state.systemError);
        return Result::MappingError;
    }

    if (control->magic != kMagic ||
        control->version != kVersion)
    {
        state.error =
            L"Unexpected control block version.";
        return Result::ProtocolError;
    }

    if (operation == Operation::SetEnabled)
    {
        InterlockedExchange(
            &control->enabled,
            requestedValue ? 1 : 0);
    }
    else if (operation == Operation::Toggle)
    {
        for (;;)
        {
            const LONG oldValue =
                InterlockedCompareExchange(
                    &control->enabled,
                    0,
                    0);

            const LONG newValue =
                oldValue ? 0 : 1;

            if (InterlockedCompareExchange(
                    &control->enabled,
                    newValue,
                    oldValue) == oldValue)
            {
                break;
            }
        }
    }

    state.requestedEnabled =
        InterlockedCompareExchange(
            &control->enabled,
            0,
            0) != 0;

    state.appliedEnabled =
        InterlockedCompareExchange(
            &control->appliedEnabled,
            0,
            0) != 0;

    return Result::Success;
}
} // namespace

namespace InlineEqBypassClient
{
Result status(
    State& state)
{
    return transact(
        Operation::Status,
        true,
        state);
}

Result setEnabled(
    bool enabled,
    State& state)
{
    return transact(
        Operation::SetEnabled,
        enabled,
        state);
}

Result toggle(
    State& state)
{
    return transact(
        Operation::Toggle,
        true,
        state);
}
} // namespace InlineEqBypassClient
