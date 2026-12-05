#include "OutputPairRouting.h"

namespace InlineEqRouting
{
OutputPairResolveResult resolveOutputPairEntries(
    const ASIOBufferInfo* bufferInfos,
    long numChannels,
    long leftChannel,
    long rightChannel,
    OutputPairResolution& resolution)
{
    resolution = {};

    if (!bufferInfos || numChannels <= 0 ||
        leftChannel < 0 || rightChannel < 0 ||
        leftChannel == rightChannel)
    {
        return OutputPairResolveResult::InvalidRequest;
    }

    long leftMatches = 0;
    long rightMatches = 0;

    for (long i = 0; i < numChannels; ++i)
    {
        const ASIOBufferInfo& info = bufferInfos[i];
        if (info.isInput != ASIOFalse)
            continue;

        if (info.channelNum == leftChannel)
        {
            ++leftMatches;
            resolution.leftEntry = i;
        }
        else if (info.channelNum == rightChannel)
        {
            ++rightMatches;
            resolution.rightEntry = i;
        }
    }

    if (leftMatches == 0)
        return OutputPairResolveResult::MissingLeft;
    if (rightMatches == 0)
        return OutputPairResolveResult::MissingRight;
    if (leftMatches > 1)
        return OutputPairResolveResult::DuplicateLeft;
    if (rightMatches > 1)
        return OutputPairResolveResult::DuplicateRight;

    return OutputPairResolveResult::Ok;
}

const char* outputPairResolveResultName(OutputPairResolveResult result)
{
    switch (result)
    {
    case OutputPairResolveResult::Ok: return "ok";
    case OutputPairResolveResult::InvalidRequest: return "invalid-request";
    case OutputPairResolveResult::MissingLeft: return "missing-left";
    case OutputPairResolveResult::MissingRight: return "missing-right";
    case OutputPairResolveResult::DuplicateLeft: return "duplicate-left";
    case OutputPairResolveResult::DuplicateRight: return "duplicate-right";
    }

    return "unknown";
}
} // namespace InlineEqRouting
