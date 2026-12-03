#include "BypassState.h"

#include <cstdio>

int main()
{
    bool lastEnabled = true;

    {
        const auto d =
            InlineEqBypass::observeRequestedState(
                true,
                lastEnabled);
        if (!d.processEq ||
            d.transitionObserved ||
            d.resetState ||
            !lastEnabled)
        {
            std::fprintf(stderr, "steady ON case failed\n");
            return 10;
        }
    }

    {
        const auto d =
            InlineEqBypass::observeRequestedState(
                false,
                lastEnabled);
        if (d.processEq ||
            !d.transitionObserved ||
            d.resetState ||
            lastEnabled)
        {
            std::fprintf(stderr, "ON->OFF case failed\n");
            return 11;
        }
    }

    {
        const auto d =
            InlineEqBypass::observeRequestedState(
                false,
                lastEnabled);
        if (d.processEq ||
            d.transitionObserved ||
            d.resetState ||
            lastEnabled)
        {
            std::fprintf(stderr, "steady OFF case failed\n");
            return 12;
        }
    }

    {
        const auto d =
            InlineEqBypass::observeRequestedState(
                true,
                lastEnabled);
        if (!d.processEq ||
            !d.transitionObserved ||
            !d.resetState ||
            !lastEnabled)
        {
            std::fprintf(stderr, "OFF->ON case failed\n");
            return 13;
        }
    }

    {
        const auto d =
            InlineEqBypass::observeRequestedState(
                true,
                lastEnabled);
        if (!d.processEq ||
            d.transitionObserved ||
            d.resetState ||
            !lastEnabled)
        {
            std::fprintf(stderr, "second steady ON case failed\n");
            return 14;
        }
    }

    std::printf("BYPASS_STATE_TESTS=PASS\n");
    return 0;
}
