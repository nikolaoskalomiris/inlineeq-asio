#pragma once

#include <windows.h>
#include <cstddef>
#include <cstdint>

namespace InlineEqRuntimeStatus
{
constexpr wchar_t kMappingName[] =
    L"Local\\InlineEQDiagnosticRuntimeStatusControl_v2";
constexpr wchar_t kRequestEventName[] =
    L"Local\\InlineEQDiagnosticRuntimeStatusRequest_v2";
constexpr wchar_t kResponseEventName[] =
    L"Local\\InlineEQDiagnosticRuntimeStatusResponse_v2";
constexpr wchar_t kServerMutexName[] =
    L"Local\\InlineEQDiagnosticRuntimeStatusServer_v2";
constexpr wchar_t kClientMutexName[] =
    L"Local\\InlineEQDiagnosticRuntimeStatusClient_v2";

constexpr std::uint32_t kMagic = 0x53524549u; // "IERS"
constexpr std::uint32_t kVersion = 2u;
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

    std::uint64_t observerCallbackEntries = 0;
    std::uint64_t observerDirectProcessTrue = 0;
    std::uint64_t observerDirectProcessFalse = 0;
    std::uint64_t observerActiveCallbacks = 0;
    std::uint64_t observerMaximumConcurrentCallbacks = 0;
    std::uint64_t observerOverlapEntries = 0;
    std::uint64_t observerSameThreadRecursiveEntries = 0;
    std::uint32_t observerLastCallbackThreadId = 0;
    std::uint32_t observerReserved0 = 0;
    std::uint64_t observerCallbackThreadChanges = 0;
    std::uint64_t observerTimeInfoCallbacks = 0;
    std::uint64_t observerLegacyCallbacks = 0;
    std::uint64_t observerNonAlternatingBufferTransitions = 0;
    std::uint64_t observerSamplePositionDeltaMismatches = 0;
    double observerMaximumCallbackStartGapUs = 0.0;
    std::uint64_t observerHostCallbackEntries = 0;
    std::uint64_t observerHostCallbackReturns = 0;
    std::uint64_t observerHostCallbackDepth = 0;
    std::uint64_t observerMaximumHostCallbackDepth = 0;
    std::uint64_t observerHostOutputReadyCalls = 0;
    std::uint64_t observerHostOutputReadySemanticInside = 0;
    std::uint64_t observerHostOutputReadySemanticOutside = 0;
    std::uint64_t observerHostOutputReadyWhileHostCallbackActive = 0;
    std::uint64_t observerHostOutputReadySameCallbackThread = 0;
    std::uint64_t observerHostOutputReadyOtherThread = 0;
    std::uint64_t observerHostOutputReadyPendingAlreadyTrue = 0;
    std::uint64_t observerBackendOutputReadyDeferredCalls = 0;
    std::uint64_t observerBackendOutputReadyDirectCalls = 0;
    std::uint64_t observerBackendOutputReadyAseOk = 0;
    std::uint64_t observerBackendOutputReadyNotPresent = 0;
    std::uint64_t observerBackendOutputReadyOther = 0;
    std::uint64_t observerAsioOverloadMessages = 0;
    std::uint64_t observerAsioResyncRequests = 0;
    std::uint64_t observerAsioResetRequests = 0;
    std::uint64_t observerAsioLatencyChanges = 0;
    std::uint64_t observerAsioBufferSizeChanges = 0;
    std::uint64_t observerSampleRateDidChangeCallbacks = 0;
    std::uint64_t observerPreEqNonZeroBlocks = 0;
    std::uint64_t observerPreEqAllZeroBlocks = 0;
    std::uint64_t observerLastNonZeroCallbackSequence = 0;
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
