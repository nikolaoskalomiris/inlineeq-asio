#pragma once

#include <windows.h>
#include <cstddef>
#include <cstdint>

namespace InlineEqRuntimeStatus
{
constexpr wchar_t kMappingName[] =
    L"Local\\InlineEQRuntimeStatusControl_v1";
constexpr wchar_t kRequestEventName[] =
    L"Local\\InlineEQRuntimeStatusRequest_v1";
constexpr wchar_t kResponseEventName[] =
    L"Local\\InlineEQRuntimeStatusResponse_v1";
constexpr wchar_t kServerMutexName[] =
    L"Local\\InlineEQRuntimeStatusServer_v1";
constexpr wchar_t kClientMutexName[] =
    L"Local\\InlineEQRuntimeStatusClient_v1";

constexpr std::uint32_t kMagic = 0x53524549u; // "IERS"
constexpr std::uint32_t kVersion = 1u;
constexpr DWORD kClientTimeoutMs = 5000;

constexpr std::size_t kBackendTextChars = 256;
constexpr std::size_t kClsidTextChars = 64;

enum class Result : LONG
{
    None = 0,
    Success = 1,
    Failure = 2
};

struct Snapshot
{
    std::uint32_t protocolVersion = kVersion;
    LONG streamActive = 0;

    wchar_t backendConfiguredName[kBackendTextChars]{};
    wchar_t backendRegistryKey[kBackendTextChars]{};
    wchar_t backendDescription[kBackendTextChars]{};
    wchar_t backendClsid[kClsidTextChars]{};

    double sampleRate = 0.0;
    LONG bufferSize = 0;
    LONG inputLatency = 0;
    LONG outputLatency = 0;
    LONG outputChannelL = -1;
    LONG outputChannelR = -1;
    LONG outputEntryL = -1;
    LONG outputEntryR = -1;
    LONG sampleType = -1;

    std::uint64_t activeGeneration = 0;
    std::uint64_t activeSourceFnv1a64 = 0;
    double activePreampDb = 0.0;

    LONG requestedEnabled = 1;
    LONG appliedEnabled = 1;

    std::uint64_t callbackCount = 0;
    double callbackAverageUs = 0.0;
    double callbackMaximumUs = 0.0;
    double callbackDeadlineUs = 0.0;
    double callbackMaximumLoadPercent = 0.0;
    std::uint64_t callbackDeadlineMisses = 0;
    std::uint64_t callbackBankSwitches = 0;
    std::uint64_t callbackBypassTransitions = 0;
    std::uint64_t callbackBypassedBlocks = 0;
    std::uint64_t callbackStateResets = 0;

    // Phase-2 callback timing attribution. These fields are append-only so the
    // established version-1 prefix remains readable by older status clients.
    std::uint64_t timingQpcFrequency = 0;
    std::uint64_t callbackTotalTicks = 0;

    std::uint64_t callbackPreHostCount = 0;
    std::uint64_t callbackPreHostTotalTicks = 0;
    std::uint64_t callbackPreHostMaxTicks = 0;
    double callbackPreHostAverageUs = 0.0;
    double callbackPreHostMaximumUs = 0.0;

    std::uint64_t callbackHostCount = 0;
    std::uint64_t callbackHostTotalTicks = 0;
    std::uint64_t callbackHostMaxTicks = 0;
    double callbackHostAverageUs = 0.0;
    double callbackHostMaximumUs = 0.0;

    std::uint64_t callbackPostHostCount = 0;
    std::uint64_t callbackPostHostTotalTicks = 0;
    std::uint64_t callbackPostHostMaxTicks = 0;
    double callbackPostHostAverageUs = 0.0;
    double callbackPostHostMaximumUs = 0.0;

    std::uint64_t callbackCommitCount = 0;
    std::uint64_t callbackCommitTotalTicks = 0;
    std::uint64_t callbackCommitMaxTicks = 0;
    double callbackCommitAverageUs = 0.0;
    double callbackCommitMaximumUs = 0.0;

    // Existing callback-completion placement counters, exposed for attribution.
    std::uint64_t callbackReturnCommitNow = 0;
    std::uint64_t callbackReturnDeferred = 0;
    std::uint64_t callbackReturnAlreadyCommitted = 0;
    std::uint64_t callbackOutputReadyActiveCommit = 0;
    std::uint64_t callbackOutputReadyDeferredCommit = 0;
};

struct alignas(64) ControlBlock
{
    std::uint32_t magic = 0;
    std::uint32_t version = 0;
    volatile LONG requestSequence = 0;
    volatile LONG responseSequence = 0;
    volatile LONG result = static_cast<LONG>(Result::None);
    LONG reserved = 0;
    Snapshot snapshot{};
};

static_assert(
    sizeof(ControlBlock) % 64 == 0,
    "Runtime status control block must remain cache-line sized");
} // namespace InlineEqRuntimeStatus
