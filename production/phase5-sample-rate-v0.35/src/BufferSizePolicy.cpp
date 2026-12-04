#include "BufferSizePolicy.h"

namespace InlineEqStreamConfig
{
bool isTargetBufferSize(
    long bufferSize) noexcept
{
    for (const long candidate :
         kTargetBufferSizes)
    {
        if (candidate == bufferSize)
            return true;
    }

    return false;
}

ConstraintSupport classifyBufferSizeFromAsioConstraints(
    long bufferSize,
    long minSize,
    long maxSize,
    long preferredSize,
    long granularity) noexcept
{
    (void)preferredSize;

    if (bufferSize <= 0 ||
        minSize <= 0 ||
        maxSize < minSize)
    {
        return ConstraintSupport::Unknown;
    }

    if (bufferSize < minSize ||
        bufferSize > maxSize)
    {
        return ConstraintSupport::Unsupported;
    }

    if (minSize == maxSize)
    {
        return bufferSize == minSize
            ? ConstraintSupport::Supported
            : ConstraintSupport::Unsupported;
    }

    if (granularity == -1)
    {
        long candidate =
            minSize;

        while (candidate <= maxSize)
        {
            if (candidate == bufferSize)
                return ConstraintSupport::Supported;

            if (candidate > maxSize / 2)
                break;

            candidate *= 2;
        }

        return ConstraintSupport::Unsupported;
    }

    if (granularity > 0)
    {
        return ((bufferSize - minSize) %
                granularity) == 0
            ? ConstraintSupport::Supported
            : ConstraintSupport::Unsupported;
    }

    // ASIO defines granularity=0 for fixed-size buffers when min=max.
    // A ranged min/max pair with granularity=0 is not classified here.
    return ConstraintSupport::Unknown;
}

const char* constraintSupportText(
    ConstraintSupport support) noexcept
{
    switch (support)
    {
    case ConstraintSupport::Supported:
        return "SUPPORTED";
    case ConstraintSupport::Unsupported:
        return "UNSUPPORTED";
    case ConstraintSupport::Unknown:
    default:
        return "UNKNOWN";
    }
}
} // namespace InlineEqStreamConfig
