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
            "PREVIEW_LATENCY_PRODUCT_INTERVAL",
            kProductIntervalMs == 16u) &&
        ok;

    ok =
        report(
            "PREVIEW_LATENCY_CADENCE_DUE",
            submissionDue(100u, 0u) &&
            !submissionDue(115u, 100u) &&
            submissionDue(116u, 100u) &&
            submissionDue(5u, 100u)) &&
        ok;

    ok =
        report(
            "PREVIEW_LATENCY_EXPLICIT_INTERVAL",
            !submissionDue(109u, 100u, 10u) &&
            submissionDue(110u, 100u, 10u) &&
            !submissionDue(133u, 100u, 34u) &&
            submissionDue(134u, 100u, 34u) &&
            submissionDue(116u, 100u, 0u)) &&
        ok;

    return ok
        ? EXIT_SUCCESS
        : EXIT_FAILURE;
}
