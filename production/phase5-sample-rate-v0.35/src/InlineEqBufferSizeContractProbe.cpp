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

    constexpr std::array<long, 6> kQualificationSampleRates = {{
        44100,
        48000,
        88200,
        96000,
        176400,
        192000
    }};

    require(
        kQualificationBufferSizes.size() == 13,
        "buffer qualification reference count changed");

    std::cout
        << "BUFFER_SIZE_QUALIFICATION_REFERENCES=";

    for (std::size_t i = 0;
         i < kQualificationBufferSizes.size();
         ++i)
    {
        if (i != 0)
            std::cout << ",";

        const long size =
            kQualificationBufferSizes[i];

        require(
            isUsableBufferSize(size) &&
            isQualificationBufferSize(size),
            "declared qualification buffer size rejected");

        std::cout
            << size;
    }

    std::cout << "\n";

    for (const long extension :
         {1L, 32L, 48L, 65L, 160L, 8192L})
    {
        require(
            isUsableBufferSize(extension),
            "positive backend-driven buffer size rejected");
    }

    for (const long nonReference :
         {32L, 48L, 65L, 160L, 8192L})
    {
        require(
            !isQualificationBufferSize(nonReference),
            "backend extension mislabeled as qualification reference");
    }

    require(
        !isUsableBufferSize(0L) &&
        !isUsableBufferSize(-1L),
        "non-positive buffer size accepted");

    std::cout
        << "BUFFER_SIZE_BACKEND_DRIVEN_POLICY=PASS\n";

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

    std::size_t referenceMatrixCount = 0;

    for (const long rate :
         kQualificationSampleRates)
    {
        for (const long size :
             kQualificationBufferSizes)
        {
            const double deadlineUs =
                (static_cast<double>(size) /
                 static_cast<double>(rate)) *
                1000000.0;

            require(
                deadlineUs > 0.0,
                "non-positive reference callback deadline");

            ++referenceMatrixCount;
        }
    }

    require(
        referenceMatrixCount == 78,
        "qualification reference matrix size mismatch");

    std::cout
        << "STREAM_CONFIGURATION_QUALIFICATION_REFERENCE_MATRIX=PASS\n"
        << "BUFFER_SIZE_CONTRACT_TESTS=PASS\n";

    return 0;
}
