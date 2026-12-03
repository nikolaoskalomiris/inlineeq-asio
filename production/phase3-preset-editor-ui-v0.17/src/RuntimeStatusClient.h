#pragma once

#include <string>

#include "RuntimeStatusControl.h"

namespace InlineEqRuntimeStatusClient
{
enum class RequestResult
{
    Success,
    Unavailable,
    Timeout,
    ProtocolError,
    ServerError,
    SystemError
};

struct Response
{
    InlineEqRuntimeStatus::Snapshot snapshot{};
    std::wstring error;
};

RequestResult request(Response& response);
} // namespace InlineEqRuntimeStatusClient
