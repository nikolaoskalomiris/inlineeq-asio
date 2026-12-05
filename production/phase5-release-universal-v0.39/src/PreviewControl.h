#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>

#include "FilterCapacity.h"

namespace InlineEqPreviewControl
{
constexpr wchar_t kMappingName[] =
    L"Local\\InlineEQPreviewControl_v2";
constexpr wchar_t kRequestEventName[] =
    L"Local\\InlineEQPreviewRequest_v2";
constexpr wchar_t kResponseEventName[] =
    L"Local\\InlineEQPreviewResponse_v2";
constexpr wchar_t kClientMutexName[] =
    L"Local\\InlineEQPreviewClient_v2";
constexpr wchar_t kListenOwnerMutexName[] =
    L"Local\\InlineEQPreviewListenOwner_v2";

constexpr std::uint32_t kMagic = 0x56504549u; // "IEPV"
constexpr std::uint32_t kVersion = 2u;
constexpr std::size_t kMaxFilterCount =
    InlineEqFilterCapacity::kMaxFilterCount;
constexpr std::size_t kMessageChars = 512u;
constexpr DWORD kSynchronousTimeoutMs = 2000u;

enum class Command : LONG
{
    None = 0,
    Status = 1,
    Preview = 2,
    RestoreCommitted = 3
};

enum class Result : LONG
{
    None = 0,
    Success = 1,
    Failure = 2
};

enum class FilterType : LONG
{
    Peaking = 1,
    LowShelf = 2,
    HighShelf = 3
};

struct FilterPayload
{
    LONG type = 0;
    double frequencyHz = 0.0;
    double gainDb = 0.0;
    double q = 1.0;
};

struct PresetPayload
{
    LONG channel0 = -1;
    LONG channel1 = -1;
    LONG filterCount = 0;
    LONG reserved = 0;
    double preampDb = 0.0;
    FilterPayload filters[kMaxFilterCount]{};
};

struct alignas(64) ControlBlock
{
    std::uint32_t magic = 0;
    std::uint32_t version = 0;

    // Seqlock-style payload publication. Odd means a client write is active;
    // even means the payload can be copied and rechecked by the non-RT worker.
    volatile LONG payloadVersion = 0;
    volatile LONG requestSequence = 0;
    volatile LONG responseSequence = 0;
    volatile LONG command = 0;
    volatile LONG result = 0;
    volatile LONG previewActive = 0;

    PresetPayload payload{};

    wchar_t responseMessage[kMessageChars]{};

    std::uint64_t activeGeneration = 0;
    std::uint64_t committedGeneration = 0;
    std::uint64_t previewSignature = 0;
};
} // namespace InlineEqPreviewControl
