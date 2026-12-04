#include "BypassState.h"

namespace InlineEqBypass
{
Decision observeRequestedState(
    bool requestedEnabled,
    bool& lastObservedEnabled)
{
    Decision result;
    result.processEq = requestedEnabled;

    if (requestedEnabled != lastObservedEnabled)
    {
        result.transitionObserved = true;
        result.resetState = requestedEnabled;
        lastObservedEnabled = requestedEnabled;
    }

    return result;
}
} // namespace InlineEqBypass
