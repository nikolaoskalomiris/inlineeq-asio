#include "SampleFormatAdapter.h"
#include "RealtimeInt32Pcm.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

namespace
{
using InlineEqSampleFormat::Encoding;
using InlineEqSampleFormat::Endian;
using InlineEqSampleFormat::Format;

struct ExpectedFormat
{
    ASIOSampleType type;
    Encoding encoding;
    Endian endian;
    std::uint8_t bytes;
    std::uint8_t bits;
    bool rightAligned;
};

constexpr std::array<ExpectedFormat, 18> kFormats{{
    {ASIOSTInt16MSB, Encoding::SignedInteger, Endian::Big, 2, 16, false},
    {ASIOSTInt24MSB, Encoding::SignedInteger, Endian::Big, 3, 24, false},
    {ASIOSTInt32MSB, Encoding::SignedInteger, Endian::Big, 4, 32, false},
    {ASIOSTFloat32MSB, Encoding::Float32, Endian::Big, 4, 32, false},
    {ASIOSTFloat64MSB, Encoding::Float64, Endian::Big, 8, 64, false},
    {ASIOSTInt32MSB16, Encoding::SignedInteger, Endian::Big, 4, 16, true},
    {ASIOSTInt32MSB18, Encoding::SignedInteger, Endian::Big, 4, 18, true},
    {ASIOSTInt32MSB20, Encoding::SignedInteger, Endian::Big, 4, 20, true},
    {ASIOSTInt32MSB24, Encoding::SignedInteger, Endian::Big, 4, 24, true},
    {ASIOSTInt16LSB, Encoding::SignedInteger, Endian::Little, 2, 16, false},
    {ASIOSTInt24LSB, Encoding::SignedInteger, Endian::Little, 3, 24, false},
    {ASIOSTInt32LSB, Encoding::SignedInteger, Endian::Little, 4, 32, false},
    {ASIOSTFloat32LSB, Encoding::Float32, Endian::Little, 4, 32, false},
    {ASIOSTFloat64LSB, Encoding::Float64, Endian::Little, 8, 64, false},
    {ASIOSTInt32LSB16, Encoding::SignedInteger, Endian::Little, 4, 16, true},
    {ASIOSTInt32LSB18, Encoding::SignedInteger, Endian::Little, 4, 18, true},
    {ASIOSTInt32LSB20, Encoding::SignedInteger, Endian::Little, 4, 20, true},
    {ASIOSTInt32LSB24, Encoding::SignedInteger, Endian::Little, 4, 24, true},
}};

constexpr std::array<std::pair<ASIOSampleType, ASIOSampleType>, 9> kEndianPairs{{
    {ASIOSTInt16MSB, ASIOSTInt16LSB},
    {ASIOSTInt24MSB, ASIOSTInt24LSB},
    {ASIOSTInt32MSB, ASIOSTInt32LSB},
    {ASIOSTFloat32MSB, ASIOSTFloat32LSB},
    {ASIOSTFloat64MSB, ASIOSTFloat64LSB},
    {ASIOSTInt32MSB16, ASIOSTInt32LSB16},
    {ASIOSTInt32MSB18, ASIOSTInt32LSB18},
    {ASIOSTInt32MSB20, ASIOSTInt32LSB20},
    {ASIOSTInt32MSB24, ASIOSTInt32LSB24},
}};

std::uint64_t gIntegerReferenceCases = 0;
std::uint64_t gIntegerIdentityCases = 0;
std::uint64_t gFloatReferenceCases = 0;
std::uint64_t gFloatIdentityCases = 0;
std::uint64_t gEndianSymmetryCases = 0;

void require(
    bool condition,
    const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

std::uint64_t maskForBits(
    unsigned bits)
{
    if (bits >= 64u)
        return ~std::uint64_t{0};

    return
        (std::uint64_t{1} << bits) -
        std::uint64_t{1};
}

void writeReferenceUnsigned(
    std::uint8_t* destination,
    std::size_t bytes,
    Endian endian,
    std::uint64_t value)
{
    for (std::size_t i = 0;
         i < bytes;
         ++i)
    {
        const std::size_t shiftIndex =
            endian == Endian::Little
                ? i
                : bytes - 1u - i;

        destination[i] =
            static_cast<std::uint8_t>(
                (value >>
                 static_cast<unsigned>(
                     shiftIndex * 8u)) &
                0xFFu);
    }
}

std::uint64_t readReferenceUnsigned(
    const std::uint8_t* source,
    std::size_t bytes,
    Endian endian)
{
    std::uint64_t value = 0u;

    for (std::size_t i = 0;
         i < bytes;
         ++i)
    {
        const std::size_t shiftIndex =
            endian == Endian::Little
                ? i
                : bytes - 1u - i;

        value |=
            static_cast<std::uint64_t>(
                source[i]) <<
            static_cast<unsigned>(
                shiftIndex * 8u);
    }

    return value;
}

std::int64_t referenceSignExtend(
    std::uint64_t raw,
    unsigned bits)
{
    const std::uint64_t mask =
        maskForBits(bits);

    raw &= mask;

    const std::uint64_t signBit =
        std::uint64_t{1} <<
        (bits - 1u);

    if ((raw & signBit) == 0u)
    {
        return
            static_cast<std::int64_t>(
                raw);
    }

    const std::uint64_t magnitude =
        ((~raw) & mask) + 1u;

    return
        -static_cast<std::int64_t>(
            magnitude);
}

std::int64_t referenceQuantizeSigned(
    double value,
    unsigned bits)
{
    if (!std::isfinite(value))
        return 0;

    const std::int64_t minimum =
        -(std::int64_t{1} <<
          (bits - 1u));
    const std::int64_t maximum =
        (std::int64_t{1} <<
         (bits - 1u)) - 1;

    if (value <= -1.0)
        return minimum;

    if (value >= 1.0)
        return maximum;

    const double scale =
        std::ldexp(
            1.0,
            static_cast<int>(
                bits - 1u));

    std::int64_t result =
        static_cast<std::int64_t>(
            std::round(
                value * scale));

    if (result < minimum)
        result = minimum;
    else if (result > maximum)
        result = maximum;

    return result;
}

void referenceEncodeSigned(
    const Format& format,
    double value,
    std::uint8_t* destination)
{
    const unsigned bits =
        static_cast<unsigned>(
            format.validBits);

    const std::int64_t quantized =
        referenceQuantizeSigned(
            value,
            bits);

    std::uint64_t raw = 0u;

    if (format.rightAligned &&
        format.bytesPerSample == 4u &&
        bits < 32u)
    {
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

    writeReferenceUnsigned(
        destination,
        format.bytesPerSample,
        format.endian,
        raw);
}

void referenceEncodeIntegerCode(
    const Format& format,
    std::int64_t signedValue,
    std::uint8_t* destination)
{
    const unsigned bits =
        static_cast<unsigned>(
            format.validBits);

    std::uint64_t raw = 0u;

    if (format.rightAligned &&
        format.bytesPerSample == 4u &&
        bits < 32u)
    {
        raw =
            static_cast<std::uint32_t>(
                static_cast<std::int32_t>(
                    signedValue));
    }
    else
    {
        raw =
            static_cast<std::uint64_t>(
                signedValue) &
            maskForBits(
                static_cast<unsigned>(
                    format.bytesPerSample) *
                8u);
    }

    writeReferenceUnsigned(
        destination,
        format.bytesPerSample,
        format.endian,
        raw);
}

double referenceDecodeSigned(
    const Format& format,
    const std::uint8_t* source)
{
    const std::uint64_t raw =
        readReferenceUnsigned(
            source,
            format.bytesPerSample,
            format.endian);

    const std::int64_t signedValue =
        referenceSignExtend(
            raw,
            format.validBits);

    const double scale =
        std::ldexp(
            1.0,
            static_cast<int>(
                format.validBits - 1u));

    return
        static_cast<double>(
            signedValue) /
        scale;
}

std::uint64_t nextState(
    std::uint64_t& state)
{
    state =
        state *
            6364136223846793005ull +
        1442695040888963407ull;

    return state;
}

double deterministicInput(
    std::uint64_t& state)
{
    const std::uint64_t bits =
        nextState(state) >> 11u;

    const double unit =
        static_cast<double>(
            bits) /
        static_cast<double>(
            std::uint64_t{1} << 53u);

    return
        unit * 2.5 -
        1.25;
}

void compareBytes(
    const std::uint8_t* actual,
    const std::uint8_t* expected,
    std::size_t bytes,
    const char* message)
{
    require(
        std::memcmp(
            actual,
            expected,
            bytes) == 0,
        message);
}

void testDescriptorMatrix()
{
    for (const auto& expected : kFormats)
    {
        Format format{};

        require(
            InlineEqSampleFormat::describe(
                expected.type,
                format),
            "supported PCM descriptor was rejected");

        require(
            format.supported &&
            format.asioType == expected.type &&
            format.encoding == expected.encoding &&
            format.endian == expected.endian &&
            format.bytesPerSample == expected.bytes &&
            format.validBits == expected.bits &&
            format.rightAligned == expected.rightAligned,
            "PCM descriptor mismatch");
    }
}

void testIntegerReferenceEncoding()
{
    constexpr std::array<double, 17> fixedInputs{{
        -2.0,
        -1.5,
        -1.0,
        -0.999999999,
        -0.75,
        -0.5,
        -0.1,
        -0.0,
        0.0,
        0.1,
        0.5,
        0.75,
        0.999999999,
        1.0,
        1.5,
        2.0,
        std::numeric_limits<double>::quiet_NaN()
    }};

    for (const auto& expected : kFormats)
    {
        if (expected.encoding !=
            Encoding::SignedInteger)
        {
            continue;
        }

        Format format{};
        require(
            InlineEqSampleFormat::describe(
                expected.type,
                format),
            "integer format descriptor missing");

        const double scale =
            std::ldexp(
                1.0,
                static_cast<int>(
                    format.validBits - 1u));

        for (const double value : fixedInputs)
        {
            std::array<std::uint8_t, 8> actual{};
            std::array<std::uint8_t, 8> reference{};

            InlineEqSampleFormat::encode(
                format,
                value,
                actual.data());

            referenceEncodeSigned(
                format,
                value,
                reference.data());

            compareBytes(
                actual.data(),
                reference.data(),
                format.bytesPerSample,
                "integer fixed reference encoding mismatch");

            const double decoded =
                InlineEqSampleFormat::decode(
                    format,
                    actual.data());

            const double expectedDecoded =
                static_cast<double>(
                    referenceQuantizeSigned(
                        value,
                        format.validBits)) /
                scale;

            require(
                decoded == expectedDecoded,
                "integer fixed reference decode mismatch");

            ++gIntegerReferenceCases;
        }

        for (const int halfSteps :
             {-11, -7, -5, -3, -1,
               1, 3, 5, 7, 11})
        {
            const double value =
                static_cast<double>(
                    halfSteps) /
                (2.0 * scale);

            std::array<std::uint8_t, 8> actual{};
            std::array<std::uint8_t, 8> reference{};

            InlineEqSampleFormat::encode(
                format,
                value,
                actual.data());

            referenceEncodeSigned(
                format,
                value,
                reference.data());

            compareBytes(
                actual.data(),
                reference.data(),
                format.bytesPerSample,
                "integer half-step rounding mismatch");

            ++gIntegerReferenceCases;
        }

        std::uint64_t state =
            0xC0FFEE1234567890ull ^
            static_cast<std::uint64_t>(
                expected.type);

        for (int i = 0;
             i < 8192;
             ++i)
        {
            const double value =
                deterministicInput(
                    state);

            std::array<std::uint8_t, 8> actual{};
            std::array<std::uint8_t, 8> reference{};

            InlineEqSampleFormat::encode(
                format,
                value,
                actual.data());

            referenceEncodeSigned(
                format,
                value,
                reference.data());

            compareBytes(
                actual.data(),
                reference.data(),
                format.bytesPerSample,
                "integer dense reference encoding mismatch");

            const double decoded =
                InlineEqSampleFormat::decode(
                    format,
                    actual.data());

            const double expectedDecoded =
                static_cast<double>(
                    referenceQuantizeSigned(
                        value,
                        format.validBits)) /
                scale;

            require(
                decoded == expectedDecoded,
                "integer dense reference decode mismatch");

            ++gIntegerReferenceCases;
        }
    }
}

void testIntegerIdentity()
{
    for (const auto& expected : kFormats)
    {
        if (expected.encoding !=
            Encoding::SignedInteger)
        {
            continue;
        }

        Format format{};
        require(
            InlineEqSampleFormat::describe(
                expected.type,
                format),
            "integer format descriptor missing");

        const unsigned bits =
            format.validBits;

        const std::array<std::uint64_t, 7> fixedRaw{{
            0u,
            1u,
            (std::uint64_t{1} <<
             (bits - 1u)) - 1u,
            std::uint64_t{1} <<
                (bits - 1u),
            (std::uint64_t{1} <<
             (bits - 1u)) + 1u,
            maskForBits(bits) - 1u,
            maskForBits(bits)
        }};

        const double scale =
            std::ldexp(
                1.0,
                static_cast<int>(
                    bits - 1u));

        auto verifyRaw =
            [&](std::uint64_t validRaw)
        {
            const std::int64_t signedValue =
                referenceSignExtend(
                    validRaw,
                    bits);

            std::array<std::uint8_t, 8> original{};
            std::array<std::uint8_t, 8> encoded{};

            referenceEncodeIntegerCode(
                format,
                signedValue,
                original.data());

            const double decoded =
                InlineEqSampleFormat::decode(
                    format,
                    original.data());

            const double expectedDecoded =
                static_cast<double>(
                    signedValue) /
                scale;

            require(
                decoded == expectedDecoded,
                "integer identity decode mismatch");

            InlineEqSampleFormat::encode(
                format,
                decoded,
                encoded.data());

            compareBytes(
                encoded.data(),
                original.data(),
                format.bytesPerSample,
                "integer decode-encode identity changed bytes");

            require(
                referenceDecodeSigned(
                    format,
                    original.data()) ==
                    expectedDecoded,
                "integer independent reference decode mismatch");

            ++gIntegerIdentityCases;
        };

        for (const std::uint64_t raw :
             fixedRaw)
        {
            verifyRaw(
                raw &
                maskForBits(bits));
        }

        std::uint64_t state =
            0x9E3779B97F4A7C15ull ^
            (static_cast<std::uint64_t>(
                 expected.type) << 32u);

        for (int i = 0;
             i < 65536;
             ++i)
        {
            verifyRaw(
                nextState(state) &
                maskForBits(bits));
        }
    }
}

template <typename UInt, typename Float>
UInt nativeBits(
    Float value)
{
    static_assert(
        sizeof(UInt) ==
        sizeof(Float),
        "bit container width mismatch");

    UInt bits = 0;
    std::memcpy(
        &bits,
        &value,
        sizeof(bits));

    return bits;
}

void referenceEncodeFloat32(
    const Format& format,
    double value,
    std::uint8_t* destination)
{
    if (!std::isfinite(value))
        value = 0.0;

    const double limit =
        static_cast<double>(
            std::numeric_limits<float>::max());

    if (value < -limit)
        value = -limit;
    else if (value > limit)
        value = limit;

    const float converted =
        static_cast<float>(
            value);

    writeReferenceUnsigned(
        destination,
        4u,
        format.endian,
        nativeBits<std::uint32_t>(
            converted));
}

void referenceEncodeFloat64(
    const Format& format,
    double value,
    std::uint8_t* destination)
{
    if (!std::isfinite(value))
        value = 0.0;

    writeReferenceUnsigned(
        destination,
        8u,
        format.endian,
        nativeBits<std::uint64_t>(
            value));
}

void testFloatReferenceEncoding()
{
    const std::array<double, 18> values{{
        -std::numeric_limits<double>::max(),
        -static_cast<double>(
            std::numeric_limits<float>::max()) * 2.0,
        -1.5,
        -1.0,
        -0.5,
        -0.0,
        0.0,
        0.5,
        1.0,
        1.5,
        static_cast<double>(
            std::numeric_limits<float>::max()),
        static_cast<double>(
            std::numeric_limits<float>::max()) * 2.0,
        std::numeric_limits<double>::max(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::denorm_min(),
        -std::numeric_limits<double>::denorm_min()
    }};

    for (const auto& expected : kFormats)
    {
        if (expected.encoding ==
            Encoding::SignedInteger)
        {
            continue;
        }

        Format format{};
        require(
            InlineEqSampleFormat::describe(
                expected.type,
                format),
            "float format descriptor missing");

        for (const double value : values)
        {
            std::array<std::uint8_t, 8> actual{};
            std::array<std::uint8_t, 8> reference{};

            InlineEqSampleFormat::encode(
                format,
                value,
                actual.data());

            if (format.encoding ==
                Encoding::Float32)
            {
                referenceEncodeFloat32(
                    format,
                    value,
                    reference.data());
            }
            else
            {
                referenceEncodeFloat64(
                    format,
                    value,
                    reference.data());
            }

            compareBytes(
                actual.data(),
                reference.data(),
                format.bytesPerSample,
                "float reference encoding mismatch");

            ++gFloatReferenceCases;
        }

        std::uint64_t state =
            0xD1B54A32D192ED03ull ^
            static_cast<std::uint64_t>(
                expected.type);

        for (int i = 0;
             i < 8192;
             ++i)
        {
            const double value =
                deterministicInput(
                    state) *
                8.0;

            std::array<std::uint8_t, 8> actual{};
            std::array<std::uint8_t, 8> reference{};

            InlineEqSampleFormat::encode(
                format,
                value,
                actual.data());

            if (format.encoding ==
                Encoding::Float32)
            {
                referenceEncodeFloat32(
                    format,
                    value,
                    reference.data());
            }
            else
            {
                referenceEncodeFloat64(
                    format,
                    value,
                    reference.data());
            }

            compareBytes(
                actual.data(),
                reference.data(),
                format.bytesPerSample,
                "float dense reference encoding mismatch");

            ++gFloatReferenceCases;
        }
    }
}

bool isFiniteFloat32Bits(
    std::uint32_t bits)
{
    return
        (bits & 0x7F800000u) !=
        0x7F800000u;
}

bool isFiniteFloat64Bits(
    std::uint64_t bits)
{
    return
        (bits &
         0x7FF0000000000000ull) !=
        0x7FF0000000000000ull;
}

void testFloatIdentity()
{
    constexpr std::array<std::uint32_t, 13> f32Fixed{{
        0x00000000u,
        0x80000000u,
        0x00000001u,
        0x007FFFFFu,
        0x00800000u,
        0x3F000000u,
        0x3F800000u,
        0xBF800000u,
        0x7F7FFFFFu,
        0xFF7FFFFFu,
        0x7F800000u,
        0xFF800000u,
        0x7FC00001u
    }};

    constexpr std::array<std::uint64_t, 13> f64Fixed{{
        0x0000000000000000ull,
        0x8000000000000000ull,
        0x0000000000000001ull,
        0x000FFFFFFFFFFFFFull,
        0x0010000000000000ull,
        0x3FE0000000000000ull,
        0x3FF0000000000000ull,
        0xBFF0000000000000ull,
        0x7FEFFFFFFFFFFFFFull,
        0xFFEFFFFFFFFFFFFFull,
        0x7FF0000000000000ull,
        0xFFF0000000000000ull,
        0x7FF8000000000001ull
    }};

    for (const auto& expected : kFormats)
    {
        if (expected.encoding ==
            Encoding::SignedInteger)
        {
            continue;
        }

        Format format{};
        require(
            InlineEqSampleFormat::describe(
                expected.type,
                format),
            "float format descriptor missing");

        if (format.encoding ==
            Encoding::Float32)
        {
            auto verifyBits =
                [&](std::uint32_t bits)
            {
                std::array<std::uint8_t, 8> original{};
                std::array<std::uint8_t, 8> encoded{};

                writeReferenceUnsigned(
                    original.data(),
                    4u,
                    format.endian,
                    bits);

                const double decoded =
                    InlineEqSampleFormat::decode(
                        format,
                        original.data());

                InlineEqSampleFormat::encode(
                    format,
                    decoded,
                    encoded.data());

                if (isFiniteFloat32Bits(
                        bits))
                {
                    compareBytes(
                        encoded.data(),
                        original.data(),
                        4u,
                        "finite float32 identity changed bytes");
                }
                else
                {
                    const std::array<std::uint8_t, 4>
                        zero{{0u, 0u, 0u, 0u}};

                    require(
                        decoded == 0.0,
                        "nonfinite float32 decode was not sanitized");

                    compareBytes(
                        encoded.data(),
                        zero.data(),
                        4u,
                        "nonfinite float32 did not sanitize to +0");
                }

                ++gFloatIdentityCases;
            };

            for (const auto bits :
                 f32Fixed)
            {
                verifyBits(bits);
            }

            std::uint64_t state =
                0xA0761D6478BD642Full ^
                static_cast<std::uint64_t>(
                    expected.type);

            for (int i = 0;
                 i < 65536;
                 ++i)
            {
                verifyBits(
                    static_cast<std::uint32_t>(
                        nextState(state) >>
                        32u));
            }
        }
        else
        {
            auto verifyBits =
                [&](std::uint64_t bits)
            {
                std::array<std::uint8_t, 8> original{};
                std::array<std::uint8_t, 8> encoded{};

                writeReferenceUnsigned(
                    original.data(),
                    8u,
                    format.endian,
                    bits);

                const double decoded =
                    InlineEqSampleFormat::decode(
                        format,
                        original.data());

                InlineEqSampleFormat::encode(
                    format,
                    decoded,
                    encoded.data());

                if (isFiniteFloat64Bits(
                        bits))
                {
                    compareBytes(
                        encoded.data(),
                        original.data(),
                        8u,
                        "finite float64 identity changed bytes");
                }
                else
                {
                    const std::array<std::uint8_t, 8>
                        zero{{0u,0u,0u,0u,0u,0u,0u,0u}};

                    require(
                        decoded == 0.0,
                        "nonfinite float64 decode was not sanitized");

                    compareBytes(
                        encoded.data(),
                        zero.data(),
                        8u,
                        "nonfinite float64 did not sanitize to +0");
                }

                ++gFloatIdentityCases;
            };

            for (const auto bits :
                 f64Fixed)
            {
                verifyBits(bits);
            }

            std::uint64_t state =
                0xE7037ED1A0B428DBull ^
                static_cast<std::uint64_t>(
                    expected.type);

            for (int i = 0;
                 i < 65536;
                 ++i)
            {
                verifyBits(
                    nextState(state));
            }
        }
    }
}

void testRuntimeInt32FastPathEquivalence()
{
    Format format{};

    require(
        InlineEqSampleFormat::describe(
            ASIOSTInt32LSB,
            format),
        "Int32LSB descriptor missing");

    std::uint64_t cases = 0u;

    const std::array<std::uint32_t, 9> fixedBits{{
        0x00000000u,
        0x00000001u,
        0x3FFFFFFFu,
        0x40000000u,
        0x7FFFFFFEu,
        0x7FFFFFFFu,
        0x80000000u,
        0x80000001u,
        0xFFFFFFFFu
    }};

    auto verifyDecodeBits =
        [&](std::uint32_t bits)
    {
        std::int32_t sample = 0;
        std::memcpy(
            &sample,
            &bits,
            sizeof(sample));

        std::array<std::uint8_t, 4> bytes{};
        writeReferenceUnsigned(
            bytes.data(),
            bytes.size(),
            Endian::Little,
            bits);

        const double adapter =
            InlineEqSampleFormat::decode(
                format,
                bytes.data());

        const double fast =
            InlineEqRealtimePcm::decodeInt32(
                sample);

        require(
            fast == adapter,
            "realtime Int32 decode diverges from adapter");

        ++cases;
    };

    for (const auto bits : fixedBits)
        verifyDecodeBits(bits);

    std::uint64_t decodeState =
        0x243F6A8885A308D3ull;

    for (int i = 0;
         i < 262144;
         ++i)
    {
        verifyDecodeBits(
            static_cast<std::uint32_t>(
                nextState(
                    decodeState) >>
                32u));
    }

    const std::array<double, 12> fixedValues{{
        -2.0,
        -1.5,
        -1.0,
        -0.5,
        -0.0,
        0.0,
        0.5,
        0.999999999,
        1.0,
        1.5,
        std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN()
    }};

    auto verifyEncodeValue =
        [&](double value)
    {
        std::array<std::uint8_t, 4> bytes{};

        InlineEqSampleFormat::encode(
            format,
            value,
            bytes.data());

        const std::uint32_t adapterBits =
            static_cast<std::uint32_t>(
                readReferenceUnsigned(
                    bytes.data(),
                    bytes.size(),
                    Endian::Little));

        const std::uint32_t fastBits =
            static_cast<std::uint32_t>(
                InlineEqRealtimePcm::encodeInt32(
                    value));

        require(
            fastBits == adapterBits,
            "realtime Int32 encode diverges from adapter");

        ++cases;
    };

    for (const double value : fixedValues)
        verifyEncodeValue(value);

    std::uint64_t encodeState =
        0x13198A2E03707344ull;

    for (int i = 0;
         i < 65536;
         ++i)
    {
        verifyEncodeValue(
            deterministicInput(
                encodeState));
    }

    std::printf(
        "PCM_FIDELITY_INT32_FAST_PATH_CASES=%llu\n",
        static_cast<unsigned long long>(
            cases));

    std::puts(
        "PCM_FIDELITY_INT32_FAST_PATH_EQUIVALENCE=PASS");
}

void testEndianSymmetry()
{
    std::uint64_t state =
        0x8EBC6AF09C88C6E3ull;

    for (const auto& pair :
         kEndianPairs)
    {
        Format big{};
        Format little{};

        require(
            InlineEqSampleFormat::describe(
                pair.first,
                big) &&
            InlineEqSampleFormat::describe(
                pair.second,
                little),
            "endian pair descriptor missing");

        require(
            big.bytesPerSample ==
                little.bytesPerSample &&
            big.encoding ==
                little.encoding &&
            big.validBits ==
                little.validBits &&
            big.rightAligned ==
                little.rightAligned,
            "endian pair structural mismatch");

        for (int i = 0;
             i < 4096;
             ++i)
        {
            const double value =
                deterministicInput(
                    state);

            std::array<std::uint8_t, 8> bigBytes{};
            std::array<std::uint8_t, 8> littleBytes{};

            InlineEqSampleFormat::encode(
                big,
                value,
                bigBytes.data());

            InlineEqSampleFormat::encode(
                little,
                value,
                littleBytes.data());

            for (std::size_t byte = 0;
                 byte <
                 big.bytesPerSample;
                 ++byte)
            {
                require(
                    bigBytes[byte] ==
                    littleBytes[
                        big.bytesPerSample -
                        1u -
                        byte],
                    "MSB/LSB encode symmetry mismatch");
            }

            const double bigDecoded =
                InlineEqSampleFormat::decode(
                    big,
                    bigBytes.data());

            const double littleDecoded =
                InlineEqSampleFormat::decode(
                    little,
                    littleBytes.data());

            require(
                bigDecoded ==
                littleDecoded,
                "MSB/LSB decode symmetry mismatch");

            ++gEndianSymmetryCases;
        }
    }
}

void testNonfinitePolicyAllFormats()
{
    const std::array<double, 3> nonfinite{{
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN()
    }};

    for (const auto& expected : kFormats)
    {
        Format format{};
        require(
            InlineEqSampleFormat::describe(
                expected.type,
                format),
            "format descriptor missing");

        for (const double value :
             nonfinite)
        {
            std::array<std::uint8_t, 8> bytes;
            bytes.fill(0xA5u);

            InlineEqSampleFormat::encode(
                format,
                value,
                bytes.data());

            for (std::size_t i = 0;
                 i <
                 format.bytesPerSample;
                 ++i)
            {
                require(
                    bytes[i] == 0u,
                    "nonfinite encoder did not write digital silence");
            }

            require(
                InlineEqSampleFormat::decode(
                    format,
                    bytes.data()) ==
                    0.0,
                "digital silence did not decode to zero");
        }
    }
}

void testDsdFailClosed()
{
    for (const ASIOSampleType type :
         {ASIOSTDSDInt8LSB1,
          ASIOSTDSDInt8MSB1,
          ASIOSTDSDInt8NER8})
    {
        Format format{};

        require(
            !InlineEqSampleFormat::describe(
                type,
                format),
            "DSD descriptor unexpectedly accepted");

        require(
            !InlineEqSampleFormat::isSupportedPcm(
                type),
            "DSD unexpectedly advertised as PCM");
    }

    Format unknown{};
    require(
        !InlineEqSampleFormat::describe(
            static_cast<ASIOSampleType>(
                999),
            unknown),
        "unknown sample type unexpectedly accepted");
}

void testAdapterNoopGuards()
{
    Format unsupported{};

    std::array<std::uint8_t, 8> bytes;
    bytes.fill(0x5Au);

    InlineEqSampleFormat::encode(
        unsupported,
        0.5,
        bytes.data());

    for (const auto value : bytes)
    {
        require(
            value == 0x5Au,
            "unsupported encode modified destination");
    }

    require(
        InlineEqSampleFormat::decode(
            unsupported,
            bytes.data()) ==
            0.0,
        "unsupported decode did not fail closed");

    require(
        InlineEqSampleFormat::decode(
            unsupported,
            nullptr) ==
            0.0,
        "null decode did not fail closed");

    InlineEqSampleFormat::encode(
        unsupported,
        0.5,
        nullptr);

    Format supported{};
    require(
        InlineEqSampleFormat::describe(
            ASIOSTInt32LSB,
            supported),
        "Int32LSB descriptor missing");

    require(
        InlineEqSampleFormat::bufferBytes(
            supported,
            64) ==
            256u,
        "buffer byte count mismatch");

    require(
        InlineEqSampleFormat::bufferBytes(
            supported,
            0) ==
            0u &&
        InlineEqSampleFormat::bufferBytes(
            supported,
            -1) ==
            0u &&
        InlineEqSampleFormat::bufferBytes(
            unsupported,
            64) ==
            0u,
        "invalid buffer byte request did not fail closed");
}
} // namespace

int main()
{
    try
    {
        testDescriptorMatrix();
        std::puts(
            "PCM_FIDELITY_DESCRIPTOR_MATRIX=PASS");

        testIntegerReferenceEncoding();
        std::printf(
            "PCM_FIDELITY_INTEGER_REFERENCE_CASES=%llu\n",
            static_cast<unsigned long long>(
                gIntegerReferenceCases));
        std::puts(
            "PCM_FIDELITY_INTEGER_REFERENCE=PASS");

        testIntegerIdentity();
        std::printf(
            "PCM_FIDELITY_INTEGER_IDENTITY_CASES=%llu\n",
            static_cast<unsigned long long>(
                gIntegerIdentityCases));
        std::puts(
            "PCM_FIDELITY_INTEGER_IDENTITY=PASS");

        testFloatReferenceEncoding();
        std::printf(
            "PCM_FIDELITY_FLOAT_REFERENCE_CASES=%llu\n",
            static_cast<unsigned long long>(
                gFloatReferenceCases));
        std::puts(
            "PCM_FIDELITY_FLOAT_REFERENCE=PASS");

        testFloatIdentity();
        std::printf(
            "PCM_FIDELITY_FLOAT_IDENTITY_CASES=%llu\n",
            static_cast<unsigned long long>(
                gFloatIdentityCases));
        std::puts(
            "PCM_FIDELITY_FLOAT_IDENTITY=PASS");

        testRuntimeInt32FastPathEquivalence();

        testEndianSymmetry();
        std::printf(
            "PCM_FIDELITY_ENDIAN_SYMMETRY_CASES=%llu\n",
            static_cast<unsigned long long>(
                gEndianSymmetryCases));
        std::puts(
            "PCM_FIDELITY_ENDIAN_SYMMETRY=PASS");

        testNonfinitePolicyAllFormats();
        std::puts(
            "PCM_FIDELITY_NONFINITE_POLICY=PASS");

        testDsdFailClosed();
        std::puts(
            "PCM_FIDELITY_DSD_FAIL_CLOSED=PASS");

        testAdapterNoopGuards();
        std::puts(
            "PCM_FIDELITY_ADAPTER_NOOP_GUARDS=PASS");

        std::puts(
            "PCM_FIDELITY_FULL_MATRIX=PASS");

        return 0;
    }
    catch (const std::exception& error)
    {
        std::fprintf(
            stderr,
            "PCM_FIDELITY_FULL_MATRIX=FAIL: %s\n",
            error.what());

        return 2;
    }
}
