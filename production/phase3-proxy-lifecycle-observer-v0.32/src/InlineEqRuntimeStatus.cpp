#include <windows.h>

#include <cstdio>
#include <cwchar>

#include "RuntimeStatusControl.h"

namespace
{
struct HandleCloser
{
    HANDLE value = nullptr;

    ~HandleCloser()
    {
        if (value)
            CloseHandle(value);
    }
};

int requestStatus()
{
    using namespace InlineEqRuntimeStatus;

    HandleCloser clientMutex;
    clientMutex.value =
        CreateMutexW(nullptr, FALSE, kClientMutexName);
    if (!clientMutex.value)
    {
        std::fwprintf(stderr, L"Could not create/open runtime-status client mutex.\n");
        return 3;
    }

    const DWORD mutexWait =
        WaitForSingleObject(clientMutex.value, kClientTimeoutMs);
    if (mutexWait != WAIT_OBJECT_0 &&
        mutexWait != WAIT_ABANDONED)
    {
        std::fwprintf(stderr, L"Timed out acquiring runtime-status client mutex.\n");
        return 4;
    }

    HandleCloser mapping;
    mapping.value =
        OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, kMappingName);
    if (!mapping.value)
    {
        ReleaseMutex(clientMutex.value);
        std::fwprintf(
            stderr,
            L"Runtime status is unavailable. Is the InlineEQ ASIO stream allocated?\n");
        return 5;
    }

    auto* control = static_cast<ControlBlock*>(
        MapViewOfFile(
            mapping.value,
            FILE_MAP_ALL_ACCESS,
            0,
            0,
            sizeof(ControlBlock)));

    if (!control)
    {
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Could not map runtime-status control block.\n");
        return 6;
    }

    HandleCloser requestEvent;
    requestEvent.value = OpenEventW(
        EVENT_MODIFY_STATE | SYNCHRONIZE,
        FALSE,
        kRequestEventName);

    HandleCloser responseEvent;
    responseEvent.value = OpenEventW(
        EVENT_MODIFY_STATE | SYNCHRONIZE,
        FALSE,
        kResponseEventName);

    if (!requestEvent.value || !responseEvent.value)
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Runtime-status control events are unavailable.\n");
        return 7;
    }

    if (control->magic != kMagic ||
        control->version != kVersion)
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Unexpected runtime-status protocol version.\n");
        return 8;
    }

    ResetEvent(responseEvent.value);

    const LONG requestSequence =
        InterlockedIncrement(&control->requestSequence);

    if (!SetEvent(requestEvent.value))
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Could not signal runtime-status request.\n");
        return 9;
    }

    const DWORD responseWait =
        WaitForSingleObject(
            responseEvent.value,
            kClientTimeoutMs);

    if (responseWait != WAIT_OBJECT_0)
    {
        UnmapViewOfFile(control);
        ReleaseMutex(clientMutex.value);
        std::fwprintf(stderr, L"Timed out waiting for runtime-status response.\n");
        return 10;
    }

    const LONG responseSequence =
        InterlockedCompareExchange(
            &control->responseSequence,
            0,
            0);

    const LONG resultValue =
        InterlockedCompareExchange(
            &control->result,
            0,
            0);

    const Snapshot snapshot = control->snapshot;

    UnmapViewOfFile(control);
    ReleaseMutex(clientMutex.value);

    if (responseSequence != requestSequence)
    {
        std::fwprintf(stderr, L"Runtime-status response sequence mismatch.\n");
        return 11;
    }

    if (resultValue != static_cast<LONG>(Result::Success))
    {
        std::fwprintf(stderr, L"Runtime-status request failed.\n");
        return 12;
    }

    std::wprintf(
        L"protocolVersion=%u\n"
        L"streamActive=%ld\n"
        L"backendConfiguredName=%ls\n"
        L"backendRegistryKey=%ls\n"
        L"backendDescription=%ls\n"
        L"backendClsid=%ls\n"
        L"sampleRate=%.6f\n"
        L"bufferSize=%ld\n"
        L"inputLatency=%ld\n"
        L"outputLatency=%ld\n"
        L"outputChannels=%ld,%ld\n"
        L"outputEntries=%ld,%ld\n"
        L"sampleType=%ld\n"
        L"activeGeneration=%llu\n"
        L"activeSourceFnv1a64=%016llX\n"
        L"activePreampDb=%.6f\n"
        L"requestedEnabled=%ld\n"
        L"appliedEnabled=%ld\n"
        L"callbackCount=%llu\n"
        L"callbackAverageUs=%.3f\n"
        L"callbackMaximumUs=%.3f\n"
        L"callbackDeadlineUs=%.3f\n"
        L"callbackMaximumLoadPercent=%.2f\n"
        L"callbackDeadlineMisses=%llu\n"
        L"callbackBankSwitches=%llu\n"
        L"callbackBypassTransitions=%llu\n"
        L"callbackBypassedBlocks=%llu\n"
        L"callbackStateResets=%llu\n"
        L"observerCallbackEntries=%llu\n"
        L"observerDirectProcessTrue=%llu\n"
        L"observerDirectProcessFalse=%llu\n"
        L"observerActiveCallbacks=%llu\n"
        L"observerMaximumConcurrentCallbacks=%llu\n"
        L"observerOverlapEntries=%llu\n"
        L"observerSameThreadRecursiveEntries=%llu\n"
        L"observerLastCallbackThreadId=%u\n"
        L"observerCallbackThreadChanges=%llu\n"
        L"observerTimeInfoCallbacks=%llu\n"
        L"observerLegacyCallbacks=%llu\n"
        L"observerNonAlternatingBufferTransitions=%llu\n"
        L"observerSamplePositionDeltaMismatches=%llu\n"
        L"observerMaximumCallbackStartGapUs=%.3f\n"
        L"observerHostCallbackEntries=%llu\n"
        L"observerHostCallbackReturns=%llu\n"
        L"observerHostCallbackDepth=%llu\n"
        L"observerMaximumHostCallbackDepth=%llu\n"
        L"observerHostOutputReadyCalls=%llu\n"
        L"observerHostOutputReadySemanticInside=%llu\n"
        L"observerHostOutputReadySemanticOutside=%llu\n"
        L"observerHostOutputReadyWhileHostCallbackActive=%llu\n"
        L"observerHostOutputReadySameCallbackThread=%llu\n"
        L"observerHostOutputReadyOtherThread=%llu\n"
        L"observerHostOutputReadyPendingAlreadyTrue=%llu\n"
        L"observerBackendOutputReadyDeferredCalls=%llu\n"
        L"observerBackendOutputReadyDirectCalls=%llu\n"
        L"observerBackendOutputReadyAseOk=%llu\n"
        L"observerBackendOutputReadyNotPresent=%llu\n"
        L"observerBackendOutputReadyOther=%llu\n"
        L"observerAsioOverloadMessages=%llu\n"
        L"observerAsioResyncRequests=%llu\n"
        L"observerAsioResetRequests=%llu\n"
        L"observerAsioLatencyChanges=%llu\n"
        L"observerAsioBufferSizeChanges=%llu\n"
        L"observerSampleRateDidChangeCallbacks=%llu\n"
        L"observerPreEqNonZeroBlocks=%llu\n"
        L"observerPreEqAllZeroBlocks=%llu\n"
        L"observerLastNonZeroCallbackSequence=%llu\n",
        snapshot.protocolVersion,
        snapshot.streamActive,
        snapshot.backendConfiguredName,
        snapshot.backendRegistryKey,
        snapshot.backendDescription,
        snapshot.backendClsid,
        snapshot.sampleRate,
        snapshot.bufferSize,
        snapshot.inputLatency,
        snapshot.outputLatency,
        snapshot.outputChannelL,
        snapshot.outputChannelR,
        snapshot.outputEntryL,
        snapshot.outputEntryR,
        snapshot.sampleType,
        static_cast<unsigned long long>(snapshot.activeGeneration),
        static_cast<unsigned long long>(snapshot.activeSourceFnv1a64),
        snapshot.activePreampDb,
        snapshot.requestedEnabled,
        snapshot.appliedEnabled,
        static_cast<unsigned long long>(snapshot.callbackCount),
        snapshot.callbackAverageUs,
        snapshot.callbackMaximumUs,
        snapshot.callbackDeadlineUs,
        snapshot.callbackMaximumLoadPercent,
        static_cast<unsigned long long>(snapshot.callbackDeadlineMisses),
        static_cast<unsigned long long>(snapshot.callbackBankSwitches),
        static_cast<unsigned long long>(snapshot.callbackBypassTransitions),
        static_cast<unsigned long long>(snapshot.callbackBypassedBlocks),
        static_cast<unsigned long long>(snapshot.callbackStateResets),
        static_cast<unsigned long long>(snapshot.observerCallbackEntries),
        static_cast<unsigned long long>(snapshot.observerDirectProcessTrue),
        static_cast<unsigned long long>(snapshot.observerDirectProcessFalse),
        static_cast<unsigned long long>(snapshot.observerActiveCallbacks),
        static_cast<unsigned long long>(snapshot.observerMaximumConcurrentCallbacks),
        static_cast<unsigned long long>(snapshot.observerOverlapEntries),
        static_cast<unsigned long long>(snapshot.observerSameThreadRecursiveEntries),
        snapshot.observerLastCallbackThreadId,
        static_cast<unsigned long long>(snapshot.observerCallbackThreadChanges),
        static_cast<unsigned long long>(snapshot.observerTimeInfoCallbacks),
        static_cast<unsigned long long>(snapshot.observerLegacyCallbacks),
        static_cast<unsigned long long>(snapshot.observerNonAlternatingBufferTransitions),
        static_cast<unsigned long long>(snapshot.observerSamplePositionDeltaMismatches),
        snapshot.observerMaximumCallbackStartGapUs,
        static_cast<unsigned long long>(snapshot.observerHostCallbackEntries),
        static_cast<unsigned long long>(snapshot.observerHostCallbackReturns),
        static_cast<unsigned long long>(snapshot.observerHostCallbackDepth),
        static_cast<unsigned long long>(snapshot.observerMaximumHostCallbackDepth),
        static_cast<unsigned long long>(snapshot.observerHostOutputReadyCalls),
        static_cast<unsigned long long>(snapshot.observerHostOutputReadySemanticInside),
        static_cast<unsigned long long>(snapshot.observerHostOutputReadySemanticOutside),
        static_cast<unsigned long long>(snapshot.observerHostOutputReadyWhileHostCallbackActive),
        static_cast<unsigned long long>(snapshot.observerHostOutputReadySameCallbackThread),
        static_cast<unsigned long long>(snapshot.observerHostOutputReadyOtherThread),
        static_cast<unsigned long long>(snapshot.observerHostOutputReadyPendingAlreadyTrue),
        static_cast<unsigned long long>(snapshot.observerBackendOutputReadyDeferredCalls),
        static_cast<unsigned long long>(snapshot.observerBackendOutputReadyDirectCalls),
        static_cast<unsigned long long>(snapshot.observerBackendOutputReadyAseOk),
        static_cast<unsigned long long>(snapshot.observerBackendOutputReadyNotPresent),
        static_cast<unsigned long long>(snapshot.observerBackendOutputReadyOther),
        static_cast<unsigned long long>(snapshot.observerAsioOverloadMessages),
        static_cast<unsigned long long>(snapshot.observerAsioResyncRequests),
        static_cast<unsigned long long>(snapshot.observerAsioResetRequests),
        static_cast<unsigned long long>(snapshot.observerAsioLatencyChanges),
        static_cast<unsigned long long>(snapshot.observerAsioBufferSizeChanges),
        static_cast<unsigned long long>(snapshot.observerSampleRateDidChangeCallbacks),
        static_cast<unsigned long long>(snapshot.observerPreEqNonZeroBlocks),
        static_cast<unsigned long long>(snapshot.observerPreEqAllZeroBlocks),
        static_cast<unsigned long long>(snapshot.observerLastNonZeroCallbackSequence));

    return 0;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2 || _wcsicmp(argv[1], L"status") != 0)
    {
        std::fwprintf(
            stderr,
            L"Usage: InlineEqRuntimeStatus.exe status\n");
        return 2;
    }

    return requestStatus();
}
