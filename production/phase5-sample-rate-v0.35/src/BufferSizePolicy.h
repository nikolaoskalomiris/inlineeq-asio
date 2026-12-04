#pragma once

#include <array>

namespace InlineEqStreamConfig
{
inline constexpr std::array<long, 13> kTargetBufferSizes = {{
    4096,
    3072,
    2048,
    1536,
    1024,
    768,
    512,
    384,
    256,
    192,
    128,
    96,
    64
}};

enum class ConstraintSupport
{
    Unknown,
    Supported,
    Unsupported
};

bool isTargetBufferSize(
    long bufferSize) noexcept;

ConstraintSupport classifyBufferSizeFromAsioConstraints(
    long bufferSize,
    long minSize,
    long maxSize,
    long preferredSize,
    long granularity) noexcept;

const char* constraintSupportText(
    ConstraintSupport support) noexcept;
} // namespace InlineEqStreamConfig
