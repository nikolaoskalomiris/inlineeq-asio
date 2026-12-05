#pragma once

#include <cstddef>
#include <cstdint>

#include <windows.h>

namespace InlineEqBackendPanelControl
{
constexpr wchar_t kMappingName[] =
    L"Local\\InlineEQBackendPanelControl_v1";
constexpr wchar_t kAcceptedEventName[] =
    L"Local\\InlineEQBackendPanelAccepted_v1";
constexpr wchar_t kCompletedEventName[] =
    L"Local\\InlineEQBackendPanelCompleted_v1";
constexpr wchar_t kClientMutexName[] =
    L"Local\\InlineEQBackendPanelClient_v1";
constexpr wchar_t kWindowClassName[] =
    L"InlineEQBackendPanelDispatchWindow_v1";
constexpr wchar_t kWindowMessageName[] =
    L"InlineEQBackendPanelInvoke_v1";

constexpr std::uint32_t kMagic = 0x50424549u; // "IEBP"
constexpr std::uint32_t kVersion = 1u;
constexpr std::size_t kClsidChars = 64;
constexpr std::size_t kMessageChars = 256;
constexpr DWORD kClientTimeoutMs = 2000;

enum class Result : LONG
{
    None = 0,
    Accepted = 1,
    Completed = 2,
    Failed = 3,
    Busy = 4
};

struct alignas(64) ControlBlock
{
    std::uint32_t magic;
    std::uint32_t version;
    volatile LONG requestSequence;
    volatile LONG acceptedSequence;
    volatile LONG completedSequence;
    volatile LONG inProgress;
    volatile LONG result;
    volatile LONG asioResult;
    std::uint64_t dispatcherHwnd;
    DWORD dispatcherThreadId;
    wchar_t backendClsid[kClsidChars];
    wchar_t responseMessage[kMessageChars];
};

inline UINT messageId()
{
    static const UINT value =
        RegisterWindowMessageW(
            kWindowMessageName);

    return value;
}
} // namespace InlineEqBackendPanelControl
