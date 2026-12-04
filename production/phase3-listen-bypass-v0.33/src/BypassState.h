#pragma once

namespace InlineEqBypass
{
struct Decision
{
    bool processEq = true;
    bool transitionObserved = false;
    bool resetState = false;
};

Decision observeRequestedState(
    bool requestedEnabled,
    bool& lastObservedEnabled);
} // namespace InlineEqBypass
