#pragma once

#include <cstdint>
#include <string>

#include "LivePresetControl.h"

namespace InlineEqLivePresetClient
{
enum class RequestResult : int
{
    Success = 0,
    ClientMutexError = 3,
    ClientMutexTimeout = 4,
    Unavailable = 5,
    MappingError = 6,
    EventsUnavailable = 7,
    ProtocolError = 8,
    PathTooLong = 9,
    SignalError = 10,
    ResponseTimeout = 11,
    SequenceMismatch = 12,
    ServerError = 13
};

struct Response
{
    bool serverResponded = false;
    std::wstring message;
    std::wstring error;
    std::uint64_t generation = 0;
    std::uint64_t sourceFnv1a64 = 0;
    double preampDb = 0.0;
};

RequestResult request(
    InlineEqLivePresetControl::Command command,
    const std::wstring& path,
    Response& response);

RequestResult status(Response& response);

RequestResult loadPreset(
    const std::wstring& path,
    Response& response);
} // namespace InlineEqLivePresetClient
