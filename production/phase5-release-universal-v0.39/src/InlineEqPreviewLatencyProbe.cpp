#include <cstdlib>
#include <iostream>

#include "PreviewLatencyPolicy.h"

namespace
{
bool report(
    const char* name,
    bool pass)
{
    std::cout
        << name
        << '='
        << (pass ? "PASS" : "FAIL")
        << '\n';

    return pass;
}
}

int main()
{
    using namespace InlineEqPreviewLatency;

    bool ok = true;

    ok =
        report(
            "PREVIEW_LATENCY_DEFAULT",
            kDefaultIntervalMs == 34u &&
            normalize(0u) == 34u &&
            normalize(34u) == 34u) &&
        ok;

    ok =
        report(
            "PREVIEW_LATENCY_OPTIONS",
            kSupportedIntervalsMs.size() == 3u &&
            kSupportedIntervalsMs[0] == 10u &&
            kSupportedIntervalsMs[1] == 16u &&
            kSupportedIntervalsMs[2] == 34u &&
            isSupported(10u) &&
            isSupported(16u) &&
            isSupported(34u) &&
            !isSupported(8u) &&
            !isSupported(20u)) &&
        ok;

    ok =
        report(
            "PREVIEW_LATENCY_INDEX_MAPPING",
            optionIndexForInterval(10u) == 0u &&
            optionIndexForInterval(16u) == 1u &&
            optionIndexForInterval(34u) == 2u &&
            optionIndexForInterval(999u) == 2u &&
            intervalForOptionIndex(0u) == 10u &&
            intervalForOptionIndex(1u) == 16u &&
            intervalForOptionIndex(2u) == 34u &&
            intervalForOptionIndex(99u) == 34u) &&
        ok;

    ok =
        report(
            "PREVIEW_LATENCY_CADENCE_DUE",
            submissionDue(100u, 0u, 16u) &&
            !submissionDue(115u, 100u, 16u) &&
            submissionDue(116u, 100u, 16u) &&
            submissionDue(150u, 100u, 34u) &&
            !submissionDue(109u, 100u, 10u) &&
            submissionDue(110u, 100u, 10u) &&
            submissionDue(5u, 100u, 16u)) &&
        ok;

    const SelectionChange inactiveFast =
        evaluateSelectionChange(
            34u,
            10u,
            false);

    const SelectionChange activeFast =
        evaluateSelectionChange(
            34u,
            10u,
            true);

    const SelectionChange activeSame =
        evaluateSelectionChange(
            16u,
            16u,
            true);

    const SelectionChange activeInvalid =
        evaluateSelectionChange(
            16u,
            999u,
            true);

    ok =
        report(
            "PREVIEW_LATENCY_SELECTION_POLICY",
            inactiveFast.intervalMs == 10u &&
            !inactiveFast.rearmTimer &&
            activeFast.intervalMs == 10u &&
            activeFast.rearmTimer &&
            activeSame.intervalMs == 16u &&
            !activeSame.rearmTimer &&
            activeInvalid.intervalMs == 34u &&
            activeInvalid.rearmTimer) &&
        ok;

    return ok
        ? EXIT_SUCCESS
        : EXIT_FAILURE;
}
