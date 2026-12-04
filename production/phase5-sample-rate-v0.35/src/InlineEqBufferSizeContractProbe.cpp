#include "BufferSizePolicy.h"

#include <array>
#include <cstdlib>
#include <iostream>

namespace
{
void require(
    bool condition,
    const char* message)
{
    if (!condition)
    {
        std::cerr
            << "FAIL="
            << message
            << "\n";
        std::exit(2);
    }
}
} // namespace

int main()
{
    using namespace InlineEqStreamConfig;

    constexpr std::array<long, 6> kTargetSampleRates = {{
        44100,
        48000,
        88200,
        96000,
        176400,
        192000
    }};

    require(
        kTargetBufferSizes.size() == 13,
        "buffer target count changed");

    std::cout
        << "BUFFER_SIZE_TARGETS=";

    for (std::size_t i = 0;
         i < kTargetBufferSizes.size();
         ++i)
    {
        if (i != 0)
            std::cout << ",";

        const long size =
            kTargetBufferSizes[i];

        require(
            isTargetBufferSize(size),
            "declared target buffer size rejected");

        std::cout
            << size;
    }

    std::cout << "\n";

    for (const long invalid :
         {32L, 65L, 160L, 8192L})
    {
        require(
            !isTargetBufferSize(invalid),
            "non-target buffer size accepted by product policy");
    }

    std::cout
        << "BUFFER_SIZE_TARGET_POLICY=PASS\n";

    require(
        classifyBufferSizeFromAsioConstraints(
            64, 64, 64, 64, 0) ==
            ConstraintSupport::Supported,
        "fixed 64 classification failed");
    require(
        classifyBufferSizeFromAsioConstraints(
            96, 64, 64, 64, 0) ==
            ConstraintSupport::Unsupported,
        "fixed 64 rejected-size classification failed");

    require(
        classifyBufferSizeFromAsioConstraints(
            64, 64, 4096, 256, -1) ==
            ConstraintSupport::Supported &&
        classifyBufferSizeFromAsioConstraints(
            4096, 64, 4096, 256, -1) ==
            ConstraintSupport::Supported &&
        classifyBufferSizeFromAsioConstraints(
            96, 64, 4096, 256, -1) ==
            ConstraintSupport::Unsupported &&
        classifyBufferSizeFromAsioConstraints(
            3072, 64, 4096, 256, -1) ==
            ConstraintSupport::Unsupported,
        "power-of-two constraint classification failed");

    require(
        classifyBufferSizeFromAsioConstraints(
            96, 64, 4096, 256, 32) ==
            ConstraintSupport::Supported &&
        classifyBufferSizeFromAsioConstraints(
            3072, 64, 4096, 256, 32) ==
            ConstraintSupport::Supported,
        "positive-step constraint classification failed");

    require(
        classifyBufferSizeFromAsioConstraints(
            256, 64, 4096, 256, 0) ==
            ConstraintSupport::Unknown,
        "ambiguous ranged granularity=0 must remain unknown");

    std::cout
        << "BUFFER_SIZE_CONSTRAINT_CLASSIFIER=PASS\n";

    std::size_t matrixCount = 0;

    for (const long rate :
         kTargetSampleRates)
    {
        for (const long size :
             kTargetBufferSizes)
        {
            require(
                rate > 0 &&
                size > 0,
                "invalid target matrix entry");

            const double deadlineUs =
                (static_cast<double>(size) /
                 static_cast<double>(rate)) *
                1000000.0;

            require(
                deadlineUs > 0.0,
                "non-positive callback deadline");

            ++matrixCount;
        }
    }

    require(
        matrixCount == 78,
        "target stream configuration matrix size mismatch");

    std::cout
        << "STREAM_CONFIGURATION_TARGET_MATRIX=PASS\n"
        << "BUFFER_SIZE_CONTRACT_TESTS=PASS\n";

    return 0;
}
