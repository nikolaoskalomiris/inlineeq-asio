#pragma once

#include <string>

#include "BackendPanelControl.h"

namespace InlineEqBackendPanelClient
{
enum class RequestResult
{
    Success,
    Unavailable,
    Busy,
    BackendMismatch,
    ProtocolError,
    SignalError,
    AcceptanceTimeout,
    SystemError
};

struct State
{
    bool liveControlAvailable = false;
    bool requestInProgress = false;
    LONG asioResult = 0;
    DWORD dispatcherProcessId = 0;
    std::wstring backendClsid;
    std::wstring message;
    std::wstring error;
};

RequestResult status(
    State& state);

RequestResult open(
    const std::wstring& expectedBackendClsid,
    State& state);
} // namespace InlineEqBackendPanelClient
