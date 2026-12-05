#pragma once

#include <cstddef>
#include <cstdint>

#include "asio.h"

namespace InlineEqSampleFormat
{
enum class Encoding : std::uint8_t
{
    SignedInteger,
    Float32,
    Float64
};

enum class Endian : std::uint8_t
{
    Little,
    Big
};

struct Format
{
    ASIOSampleType asioType = -1;
    Encoding encoding = Encoding::SignedInteger;
    Endian endian = Endian::Little;
    std::uint8_t bytesPerSample = 0;
    std::uint8_t validBits = 0;
    bool rightAligned = false;
    bool supported = false;
};

// Describes every PCM sample representation defined by ASIO 2.3.
// DSD representations are deliberately rejected because they are not PCM and
// cannot be passed through this biquad path by byte-format conversion alone.
bool describe(ASIOSampleType type, Format& format) noexcept;
bool isSupportedPcm(ASIOSampleType type) noexcept;
const char* name(ASIOSampleType type) noexcept;

// Returns zero for an invalid descriptor, non-positive frame count, or size
// overflow. The caller allocates storage only outside realtime processing.
std::size_t bufferBytes(const Format& format, long frames) noexcept;

// Realtime-safe scalar conversion. No allocation, locks, I/O or global state.
// Non-finite floating-point source samples decode to digital silence; non-finite
// values presented to the encoder are written as silence.
double decode(const Format& format, const void* sample) noexcept;
void encode(const Format& format, double value, void* sample) noexcept;

bool bufferHasNonzeroBytes(const void* buffer, std::size_t bytes) noexcept;
} // namespace InlineEqSampleFormat
