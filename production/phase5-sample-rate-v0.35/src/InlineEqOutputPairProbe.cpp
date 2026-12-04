#include "OutputPairRouting.h"

#include <array>
#include <cstdio>

namespace
{
ASIOBufferInfo makeInfo(ASIOBool isInput, long channel)
{
    ASIOBufferInfo info{};
    info.isInput = isInput;
    info.channelNum = channel;
    return info;
}

bool expect(
    const ASIOBufferInfo* infos,
    long count,
    long leftChannel,
    long rightChannel,
    InlineEqRouting::OutputPairResolveResult expectedResult,
    long expectedLeftEntry,
    long expectedRightEntry)
{
    InlineEqRouting::OutputPairResolution resolution;
    const auto result = InlineEqRouting::resolveOutputPairEntries(
        infos, count, leftChannel, rightChannel, resolution);

    if (result != expectedResult)
    {
        std::fprintf(
            stderr,
            "result mismatch requested=%ld,%ld expected=%s actual=%s\n",
            leftChannel,
            rightChannel,
            InlineEqRouting::outputPairResolveResultName(expectedResult),
            InlineEqRouting::outputPairResolveResultName(result));
        return false;
    }

    if (result == InlineEqRouting::OutputPairResolveResult::Ok &&
        (resolution.leftEntry != expectedLeftEntry ||
         resolution.rightEntry != expectedRightEntry))
    {
        std::fprintf(
            stderr,
            "entry mismatch requested=%ld,%ld expected=%ld,%ld actual=%ld,%ld\n",
            leftChannel,
            rightChannel,
            expectedLeftEntry,
            expectedRightEntry,
            resolution.leftEntry,
            resolution.rightEntry);
        return false;
    }

    return true;
}
} // namespace

int main()
{
    using InlineEqRouting::OutputPairResolveResult;

    const std::array<ASIOBufferInfo, 6> mixed{{
        makeInfo(ASIOTrue, 0),
        makeInfo(ASIOTrue, 1),
        makeInfo(ASIOFalse, 3),
        makeInfo(ASIOFalse, 0),
        makeInfo(ASIOFalse, 2),
        makeInfo(ASIOFalse, 1)
    }};

    if (!expect(
            mixed.data(), static_cast<long>(mixed.size()),
            0, 1, OutputPairResolveResult::Ok, 3, 5))
    {
        return 10;
    }

    if (!expect(
            mixed.data(), static_cast<long>(mixed.size()),
            2, 3, OutputPairResolveResult::Ok, 4, 2))
    {
        return 11;
    }

    if (!expect(
            mixed.data(), static_cast<long>(mixed.size()),
            3, 2, OutputPairResolveResult::Ok, 2, 4))
    {
        return 12;
    }

    if (!expect(
            mixed.data(), static_cast<long>(mixed.size()),
            2, 4, OutputPairResolveResult::MissingRight, -1, -1))
    {
        return 13;
    }

    const std::array<ASIOBufferInfo, 3> duplicate{{
        makeInfo(ASIOFalse, 2),
        makeInfo(ASIOFalse, 2),
        makeInfo(ASIOFalse, 3)
    }};

    if (!expect(
            duplicate.data(), static_cast<long>(duplicate.size()),
            2, 3, OutputPairResolveResult::DuplicateLeft, -1, -1))
    {
        return 14;
    }

    if (!expect(
            mixed.data(), static_cast<long>(mixed.size()),
            2, 2, OutputPairResolveResult::InvalidRequest, -1, -1))
    {
        return 15;
    }

    const std::array<ASIOBufferInfo, 2> inputDoesNotCount{{
        makeInfo(ASIOTrue, 2),
        makeInfo(ASIOFalse, 3)
    }};

    if (!expect(
            inputDoesNotCount.data(),
            static_cast<long>(inputDoesNotCount.size()),
            2, 3, OutputPairResolveResult::MissingLeft, -1, -1))
    {
        return 16;
    }

    std::printf("OUTPUT_PAIR_ROUTING_TESTS=PASS\n");
    return 0;
}
