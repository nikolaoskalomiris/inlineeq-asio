#include <windows.h>

#include <cstdio>
#include <cwchar>

#include "RuntimeStatusClient.h"

namespace
{
int requestStatus()
{
    using namespace InlineEqRuntimeStatusClient;

    Response response;
    const RequestResult result = request(response);

    if (result != RequestResult::Success)
    {
        std::fwprintf(
            stderr,
            L"%ls\n",
            response.error.empty()
                ? L"Runtime-status request failed."
                : response.error.c_str());

        switch (result)
        {
        case RequestResult::Unavailable: return 5;
        case RequestResult::Timeout: return 10;
        case RequestResult::ProtocolError: return 8;
        case RequestResult::ServerError: return 12;
        case RequestResult::SystemError: return 6;
        case RequestResult::Success: break;
        }
        return 6;
    }

    const auto& snapshot = response.snapshot;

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
        L"callbackStateResets=%llu\n",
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
        static_cast<unsigned long long>(snapshot.callbackStateResets));

    std::wprintf(
        L"timingQpcFrequency=%llu\n"
        L"callbackTotalTicks=%llu\n"
        L"callbackPreHostCount=%llu\n"
        L"callbackPreHostTotalTicks=%llu\n"
        L"callbackPreHostMaxTicks=%llu\n"
        L"callbackPreHostAverageUs=%.3f\n"
        L"callbackPreHostMaximumUs=%.3f\n"
        L"callbackHostCount=%llu\n"
        L"callbackHostTotalTicks=%llu\n"
        L"callbackHostMaxTicks=%llu\n"
        L"callbackHostAverageUs=%.3f\n"
        L"callbackHostMaximumUs=%.3f\n"
        L"callbackPostHostCount=%llu\n"
        L"callbackPostHostTotalTicks=%llu\n"
        L"callbackPostHostMaxTicks=%llu\n"
        L"callbackPostHostAverageUs=%.3f\n"
        L"callbackPostHostMaximumUs=%.3f\n"
        L"callbackCommitCount=%llu\n"
        L"callbackCommitTotalTicks=%llu\n"
        L"callbackCommitMaxTicks=%llu\n"
        L"callbackCommitAverageUs=%.3f\n"
        L"callbackCommitMaximumUs=%.3f\n",
        static_cast<unsigned long long>(snapshot.timingQpcFrequency),
        static_cast<unsigned long long>(snapshot.callbackTotalTicks),
        static_cast<unsigned long long>(snapshot.callbackPreHostCount),
        static_cast<unsigned long long>(snapshot.callbackPreHostTotalTicks),
        static_cast<unsigned long long>(snapshot.callbackPreHostMaxTicks),
        snapshot.callbackPreHostAverageUs,
        snapshot.callbackPreHostMaximumUs,
        static_cast<unsigned long long>(snapshot.callbackHostCount),
        static_cast<unsigned long long>(snapshot.callbackHostTotalTicks),
        static_cast<unsigned long long>(snapshot.callbackHostMaxTicks),
        snapshot.callbackHostAverageUs,
        snapshot.callbackHostMaximumUs,
        static_cast<unsigned long long>(snapshot.callbackPostHostCount),
        static_cast<unsigned long long>(snapshot.callbackPostHostTotalTicks),
        static_cast<unsigned long long>(snapshot.callbackPostHostMaxTicks),
        snapshot.callbackPostHostAverageUs,
        snapshot.callbackPostHostMaximumUs,
        static_cast<unsigned long long>(snapshot.callbackCommitCount),
        static_cast<unsigned long long>(snapshot.callbackCommitTotalTicks),
        static_cast<unsigned long long>(snapshot.callbackCommitMaxTicks),
        snapshot.callbackCommitAverageUs,
        snapshot.callbackCommitMaximumUs);

    std::wprintf(
        L"callbackReturnCommitNow=%llu\n"
        L"callbackReturnDeferred=%llu\n"
        L"callbackReturnAlreadyCommitted=%llu\n"
        L"callbackOutputReadyActiveCommit=%llu\n"
        L"callbackOutputReadyDeferredCommit=%llu\n",
        static_cast<unsigned long long>(snapshot.callbackReturnCommitNow),
        static_cast<unsigned long long>(snapshot.callbackReturnDeferred),
        static_cast<unsigned long long>(snapshot.callbackReturnAlreadyCommitted),
        static_cast<unsigned long long>(snapshot.callbackOutputReadyActiveCommit),
        static_cast<unsigned long long>(snapshot.callbackOutputReadyDeferredCommit));

    return 0;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2 ||
        _wcsicmp(argv[1], L"status") != 0)
    {
        std::fwprintf(
            stderr,
            L"Usage: InlineEqRuntimeStatus.exe status\n");
        return 2;
    }

    return requestStatus();
}
