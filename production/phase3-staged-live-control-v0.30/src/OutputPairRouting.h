#pragma once

#include "asio.h"

namespace InlineEqRouting
{
enum class OutputPairResolveResult
{
    Ok,
    InvalidRequest,
    MissingLeft,
    MissingRight,
    DuplicateLeft,
    DuplicateRight
};

struct OutputPairResolution
{
    long leftEntry = -1;
    long rightEntry = -1;
};

OutputPairResolveResult resolveOutputPairEntries(
    const ASIOBufferInfo* bufferInfos,
    long numChannels,
    long leftChannel,
    long rightChannel,
    OutputPairResolution& resolution);

const char* outputPairResolveResultName(OutputPairResolveResult result);
} // namespace InlineEqRouting
