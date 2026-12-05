#include "SampleFormatAdapter.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace InlineEqSampleFormat
{
namespace
{
Format makeFormat(
    ASIOSampleType type,
    Encoding encoding,
    Endian endian,
    std::uint8_t bytesPerSample,
    std::uint8_t validBits,
    bool rightAligned) noexcept
{
    Format format{};
    format.asioType = type;
    format.encoding = encoding;
    format.endian = endian;
    format.bytesPerSample = bytesPerSample;
    format.validBits = validBits;
    format.rightAligned = rightAligned;
    format.supported = true;
    return format;
}

std::uint64_t readUnsigned(
    const std::uint8_t* source,
    std::size_t bytes,
    Endian endian) noexcept
{
    std::uint64_t value = 0;

    if (endian == Endian::Little)
    {
        for (std::size_t i = 0; i < bytes; ++i)
        {
            value |=
                static_cast<std::uint64_t>(source[i]) <<
                static_cast<unsigned>(i * 8u);
        }
    }
    else
    {
        for (std::size_t i = 0; i < bytes; ++i)
        {
            value =
                (value << 8u) |
                static_cast<std::uint64_t>(source[i]);
        }
    }

    return value;
}

void writeUnsigned(
    std::uint8_t* destination,
    std::size_t bytes,
    Endian endian,
    std::uint64_t value) noexcept
{
    if (endian == Endian::Little)
    {
        for (std::size_t i = 0; i < bytes; ++i)
        {
            destination[i] =
                static_cast<std::uint8_t>(
                    (value >> static_cast<unsigned>(i * 8u)) &
                    0xFFu);
        }
    }
    else
    {
        for (std::size_t i = 0; i < bytes; ++i)
        {
            const std::size_t reverseIndex =
                bytes - 1u - i;

            destination[i] =
                static_cast<std::uint8_t>(
                    (value >>
                     static_cast<unsigned>(reverseIndex * 8u)) &
                    0xFFu);
        }
    }
}

std::uint64_t maskForBits(unsigned bits) noexcept
{
    if (bits >= 64u)
        return ~std::uint64_t{0};

    return
        (std::uint64_t{1} << bits) -
        std::uint64_t{1};
}

std::int64_t signExtend(
    std::uint64_t value,
    unsigned bits) noexcept
{
    if (bits == 0u || bits > 63u)
        return 0;

    const std::uint64_t mask =
        maskForBits(bits);
    const std::uint64_t signBit =
        std::uint64_t{1} <<
        (bits - 1u);

    value &= mask;

    if ((value & signBit) != 0u)
        value |= ~mask;

    return
        static_cast<std::int64_t>(
            value);
}

std::int64_t quantizeSigned(
    double value,
    unsigned validBits) noexcept
{
    if (!std::isfinite(value) ||
        validBits == 0u ||
        validBits > 32u)
    {
        return 0;
    }

    const std::int64_t negativeFullScale =
        -(std::int64_t{1} << (validBits - 1u));
    const std::int64_t positiveFullScale =
        (std::int64_t{1} << (validBits - 1u)) - 1;

    if (value >= 1.0)
        return positiveFullScale;

    if (value <= -1.0)
        return negativeFullScale;

    const double scale =
        std::ldexp(
            1.0,
            static_cast<int>(
                validBits - 1u));

    const double scaled =
        value * scale;

    const double rounded =
        scaled >= 0.0
            ? scaled + 0.5
            : scaled - 0.5;

    std::int64_t result =
        static_cast<std::int64_t>(
            rounded);

    if (result > positiveFullScale)
        result = positiveFullScale;

    if (result < negativeFullScale)
        result = negativeFullScale;

    return result;
}

double decodeSignedInteger(
    const Format& format,
    const std::uint8_t* source) noexcept
{
    const std::uint64_t raw =
        readUnsigned(
            source,
            format.bytesPerSample,
            format.endian);

    const unsigned bits =
        static_cast<unsigned>(
            format.validBits);

    const std::int64_t signedValue =
        signExtend(
            raw,
            bits);

    const double scale =
        std::ldexp(
            1.0,
            static_cast<int>(
                bits - 1u));

    return
        static_cast<double>(
            signedValue) /
        scale;
}

void encodeSignedInteger(
    const Format& format,
    double value,
    std::uint8_t* destination) noexcept
{
    const unsigned bits =
        static_cast<unsigned>(
            format.validBits);

    const std::int64_t quantized =
        quantizeSigned(
            value,
            bits);

    std::uint64_t raw = 0;

    if (format.rightAligned &&
        format.bytesPerSample == 4u &&
        bits < 32u)
    {
        // ASIO 2.3 requires the right-aligned Int32 variants to sign-extend
        // their unused most-significant bits.
        raw =
            static_cast<std::uint32_t>(
                static_cast<std::int32_t>(
                    quantized));
    }
    else
    {
        raw =
            static_cast<std::uint64_t>(
                quantized) &
            maskForBits(
                static_cast<unsigned>(
                    format.bytesPerSample) *
                8u);
    }

    writeUnsigned(
        destination,
        format.bytesPerSample,
        format.endian,
        raw);
}

double decodeFloat32(
    const Format& format,
    const std::uint8_t* source) noexcept
{
    const std::uint32_t bits =
        static_cast<std::uint32_t>(
            readUnsigned(
                source,
                sizeof(std::uint32_t),
                format.endian));

    float value = 0.0f;
    static_assert(
        sizeof(value) ==
        sizeof(bits));

    std::memcpy(
        &value,
        &bits,
        sizeof(value));

    return
        std::isfinite(value)
            ? static_cast<double>(value)
            : 0.0;
}

void encodeFloat32(
    const Format& format,
    double value,
    std::uint8_t* destination) noexcept
{
    if (!std::isfinite(value))
        value = 0.0;

    const double limit =
        static_cast<double>(
            std::numeric_limits<float>::max());

    if (value > limit)
        value = limit;
    else if (value < -limit)
        value = -limit;

    const float converted =
        static_cast<float>(
            value);

    std::uint32_t bits = 0;
    static_assert(
        sizeof(converted) ==
        sizeof(bits));

    std::memcpy(
        &bits,
        &converted,
        sizeof(bits));

    writeUnsigned(
        destination,
        sizeof(bits),
        format.endian,
        bits);
}

double decodeFloat64(
    const Format& format,
    const std::uint8_t* source) noexcept
{
    const std::uint64_t bits =
        readUnsigned(
            source,
            sizeof(std::uint64_t),
            format.endian);

    double value = 0.0;
    static_assert(
        sizeof(value) ==
        sizeof(bits));

    std::memcpy(
        &value,
        &bits,
        sizeof(value));

    return
        std::isfinite(value)
            ? value
            : 0.0;
}

void encodeFloat64(
    const Format& format,
    double value,
    std::uint8_t* destination) noexcept
{
    if (!std::isfinite(value))
        value = 0.0;

    std::uint64_t bits = 0;
    static_assert(
        sizeof(value) ==
        sizeof(bits));

    std::memcpy(
        &bits,
        &value,
        sizeof(bits));

    writeUnsigned(
        destination,
        sizeof(bits),
        format.endian,
        bits);
}
} // namespace

bool describe(
    ASIOSampleType type,
    Format& format) noexcept
{
    format = Format{};

    switch (type)
    {
    case ASIOSTInt16MSB:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Big, 2, 16, false);
        return true;
    case ASIOSTInt24MSB:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Big, 3, 24, false);
        return true;
    case ASIOSTInt32MSB:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Big, 4, 32, false);
        return true;
    case ASIOSTFloat32MSB:
        format = makeFormat(type, Encoding::Float32, Endian::Big, 4, 32, false);
        return true;
    case ASIOSTFloat64MSB:
        format = makeFormat(type, Encoding::Float64, Endian::Big, 8, 64, false);
        return true;
    case ASIOSTInt32MSB16:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Big, 4, 16, true);
        return true;
    case ASIOSTInt32MSB18:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Big, 4, 18, true);
        return true;
    case ASIOSTInt32MSB20:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Big, 4, 20, true);
        return true;
    case ASIOSTInt32MSB24:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Big, 4, 24, true);
        return true;

    case ASIOSTInt16LSB:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Little, 2, 16, false);
        return true;
    case ASIOSTInt24LSB:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Little, 3, 24, false);
        return true;
    case ASIOSTInt32LSB:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Little, 4, 32, false);
        return true;
    case ASIOSTFloat32LSB:
        format = makeFormat(type, Encoding::Float32, Endian::Little, 4, 32, false);
        return true;
    case ASIOSTFloat64LSB:
        format = makeFormat(type, Encoding::Float64, Endian::Little, 8, 64, false);
        return true;
    case ASIOSTInt32LSB16:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Little, 4, 16, true);
        return true;
    case ASIOSTInt32LSB18:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Little, 4, 18, true);
        return true;
    case ASIOSTInt32LSB20:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Little, 4, 20, true);
        return true;
    case ASIOSTInt32LSB24:
        format = makeFormat(type, Encoding::SignedInteger, Endian::Little, 4, 24, true);
        return true;

    case ASIOSTDSDInt8LSB1:
    case ASIOSTDSDInt8MSB1:
    case ASIOSTDSDInt8NER8:
    default:
        return false;
    }
}

bool isSupportedPcm(
    ASIOSampleType type) noexcept
{
    Format format{};
    return
        describe(
            type,
            format);
}

const char* name(
    ASIOSampleType type) noexcept
{
    switch (type)
    {
    case ASIOSTInt16MSB: return "ASIOSTInt16MSB";
    case ASIOSTInt24MSB: return "ASIOSTInt24MSB";
    case ASIOSTInt32MSB: return "ASIOSTInt32MSB";
    case ASIOSTFloat32MSB: return "ASIOSTFloat32MSB";
    case ASIOSTFloat64MSB: return "ASIOSTFloat64MSB";
    case ASIOSTInt32MSB16: return "ASIOSTInt32MSB16";
    case ASIOSTInt32MSB18: return "ASIOSTInt32MSB18";
    case ASIOSTInt32MSB20: return "ASIOSTInt32MSB20";
    case ASIOSTInt32MSB24: return "ASIOSTInt32MSB24";
    case ASIOSTInt16LSB: return "ASIOSTInt16LSB";
    case ASIOSTInt24LSB: return "ASIOSTInt24LSB";
    case ASIOSTInt32LSB: return "ASIOSTInt32LSB";
    case ASIOSTFloat32LSB: return "ASIOSTFloat32LSB";
    case ASIOSTFloat64LSB: return "ASIOSTFloat64LSB";
    case ASIOSTInt32LSB16: return "ASIOSTInt32LSB16";
    case ASIOSTInt32LSB18: return "ASIOSTInt32LSB18";
    case ASIOSTInt32LSB20: return "ASIOSTInt32LSB20";
    case ASIOSTInt32LSB24: return "ASIOSTInt32LSB24";
    case ASIOSTDSDInt8LSB1: return "ASIOSTDSDInt8LSB1";
    case ASIOSTDSDInt8MSB1: return "ASIOSTDSDInt8MSB1";
    case ASIOSTDSDInt8NER8: return "ASIOSTDSDInt8NER8";
    default: return "ASIOSTUnknown";
    }
}

std::size_t bufferBytes(
    const Format& format,
    long frames) noexcept
{
    if (!format.supported ||
        format.bytesPerSample == 0u ||
        frames <= 0)
    {
        return 0;
    }

    const std::size_t frameCount =
        static_cast<std::size_t>(
            frames);
    const std::size_t bytesPerSample =
        static_cast<std::size_t>(
            format.bytesPerSample);

    if (frameCount >
        std::numeric_limits<std::size_t>::max() /
            bytesPerSample)
    {
        return 0;
    }

    return
        frameCount *
        bytesPerSample;
}

double decode(
    const Format& format,
    const void* sample) noexcept
{
    if (!format.supported ||
        !sample)
    {
        return 0.0;
    }

    const auto* source =
        static_cast<const std::uint8_t*>(
            sample);

    switch (format.encoding)
    {
    case Encoding::SignedInteger:
        return
            decodeSignedInteger(
                format,
                source);

    case Encoding::Float32:
        return
            decodeFloat32(
                format,
                source);

    case Encoding::Float64:
        return
            decodeFloat64(
                format,
                source);
    }

    return 0.0;
}

void encode(
    const Format& format,
    double value,
    void* sample) noexcept
{
    if (!format.supported ||
        !sample)
    {
        return;
    }

    auto* destination =
        static_cast<std::uint8_t*>(
            sample);

    switch (format.encoding)
    {
    case Encoding::SignedInteger:
        encodeSignedInteger(
            format,
            value,
            destination);
        return;

    case Encoding::Float32:
        encodeFloat32(
            format,
            value,
            destination);
        return;

    case Encoding::Float64:
        encodeFloat64(
            format,
            value,
            destination);
        return;
    }
}

bool bufferHasNonzeroBytes(
    const void* buffer,
    std::size_t bytes) noexcept
{
    if (!buffer ||
        bytes == 0u)
    {
        return false;
    }

    const auto* data =
        static_cast<const std::uint8_t*>(
            buffer);

    for (std::size_t i = 0;
         i < bytes;
         ++i)
    {
        if (data[i] != 0u)
            return true;
    }

    return false;
}
} // namespace InlineEqSampleFormat
