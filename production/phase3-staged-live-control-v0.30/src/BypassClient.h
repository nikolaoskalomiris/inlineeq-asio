#pragma once

#include <cstdint>
#include <string>

namespace InlineEqBypassClient
{
enum class Result : int
{
    Success = 0,
    Unavailable = 3,
    MappingError = 4,
    ProtocolError = 5
};

struct State
{
    bool requestedEnabled = true;
    bool appliedEnabled = true;
    std::uint32_t systemError = 0;
    std::wstring error;
};

Result status(State& state);
Result setEnabled(bool enabled, State& state);
Result toggle(State& state);
} // namespace InlineEqBypassClient
