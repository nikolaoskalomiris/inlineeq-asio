#pragma once

#include <cstdint>
#include <string>

#include "PresetLoader.h"

namespace InlineEqPreviewClient
{
enum class RequestResult : int
{
    Success = 0,
    Busy = 2,
    Unavailable = 3,
    MappingError = 4,
    EventsUnavailable = 5,
    ProtocolError = 6,
    InvalidPreset = 7,
    SignalError = 8,
    ResponseTimeout = 9,
    SequenceMismatch = 10,
    ServerError = 11
};

struct State
{
    bool serverResponded = false;
    bool previewActive = false;
    std::uint64_t activeGeneration = 0;
    std::uint64_t committedGeneration = 0;
    std::uint64_t previewSignature = 0;
    std::wstring message;
    std::wstring error;
};

RequestResult status(State& state);

// Latest-value-wins submission. This validates/copies the local model into the
// shared-memory payload and signals the non-realtime proxy worker, but does not
// wait for coefficient preparation to finish.
RequestResult submitPreview(
    const InlineEqPreset::PresetDefinition& preset,
    State& state);

// Synchronous rollback to the last committed Apply/initial runtime bank.
RequestResult restoreCommitted(State& state);
} // namespace InlineEqPreviewClient
