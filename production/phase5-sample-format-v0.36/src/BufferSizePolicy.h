#pragma once

#include <array>

namespace InlineEqStreamConfig
{
// Regression/qualification references only. Runtime buffer support is driven by
// the selected backend's getBufferSize()/createBuffers() behavior.
inline constexpr std::array<long, 13> kQualificationBufferSizes = {{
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

bool isUsableBufferSize(
    long bufferSize) noexcept;

bool isQualificationBufferSize(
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
