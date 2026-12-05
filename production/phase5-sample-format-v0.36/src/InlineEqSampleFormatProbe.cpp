#include "SampleFormatAdapter.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace
{
using InlineEqSampleFormat::Encoding;
using InlineEqSampleFormat::Endian;
using InlineEqSampleFormat::Format;

static_assert(ASIOSTInt16MSB == 0);
static_assert(ASIOSTInt24MSB == 1);
static_assert(ASIOSTInt32MSB == 2);
static_assert(ASIOSTFloat32MSB == 3);
static_assert(ASIOSTFloat64MSB == 4);
static_assert(ASIOSTInt32MSB16 == 8);
static_assert(ASIOSTInt32MSB18 == 9);
static_assert(ASIOSTInt32MSB20 == 10);
static_assert(ASIOSTInt32MSB24 == 11);
static_assert(ASIOSTInt16LSB == 16);
static_assert(ASIOSTInt24LSB == 17);
static_assert(ASIOSTInt32LSB == 18);
static_assert(ASIOSTFloat32LSB == 19);
static_assert(ASIOSTFloat64LSB == 20);
static_assert(ASIOSTInt32LSB16 == 24);
static_assert(ASIOSTInt32LSB18 == 25);
static_assert(ASIOSTInt32LSB20 == 26);
static_assert(ASIOSTInt32LSB24 == 27);
static_assert(ASIOSTDSDInt8LSB1 == 32);
static_assert(ASIOSTDSDInt8MSB1 == 33);
static_assert(ASIOSTDSDInt8NER8 == 40);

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

bool sameBytes(
    const std::uint8_t* actual,
    std::initializer_list<std::uint8_t> expected)
{
    std::size_t i = 0;
    for (const auto value : expected)
    {
        if (actual[i++] != value)
            return false;
    }
    return true;
}

bool testDescriptorContract()
{
    for (const auto& expected : kFormats)
    {
        Format format{};
        if (!InlineEqSampleFormat::describe(expected.type, format) ||
            !format.supported ||
            format.asioType != expected.type ||
            format.encoding != expected.encoding ||
            format.endian != expected.endian ||
            format.bytesPerSample != expected.bytes ||
            format.validBits != expected.bits ||
            format.rightAligned != expected.rightAligned ||
            InlineEqSampleFormat::bufferBytes(format, 64) !=
                static_cast<std::size_t>(64u * expected.bytes))
        {
            return false;
        }
    }

    return true;
}

bool testRoundTrips()
{
    constexpr std::array<double, 7> values{{
        -0.75,
        -0.5,
        -0.1,
        0.0,
        0.1,
        0.5,
        0.75
    }};

    for (const auto& expected : kFormats)
    {
        Format format{};
        if (!InlineEqSampleFormat::describe(expected.type, format))
            return false;

        for (const double value : values)
        {
            std::array<std::uint8_t, 8> bytes{};
            InlineEqSampleFormat::encode(format, value, bytes.data());
            const double decoded =
                InlineEqSampleFormat::decode(format, bytes.data());

            double tolerance = 0.0;

            if (format.encoding == Encoding::SignedInteger)
            {
                const double scale =
                    std::ldexp(
                        1.0,
                        static_cast<int>(
                            format.validBits - 1u));
                tolerance =
                    0.51 / scale;
            }
            else if (format.encoding == Encoding::Float32)
            {
                tolerance = 1.0e-6;
            }
            else
            {
                tolerance = 1.0e-12;
            }

            if (std::fabs(decoded - value) > tolerance)
                return false;
        }
    }

    return true;
}

bool testEndianAndAlignmentLayouts()
{
    struct Vector
    {
        ASIOSampleType type;
        double value;
        std::array<std::uint8_t, 8> bytes;
        std::size_t size;
    };

    const std::array<Vector, 18> vectors{{
        {ASIOSTInt16MSB, -0.5, {{0xC0,0x00,0,0,0,0,0,0}}, 2},
        {ASIOSTInt24MSB, -0.5, {{0xC0,0x00,0x00,0,0,0,0,0}}, 3},
        {ASIOSTInt32MSB, -0.5, {{0xC0,0x00,0x00,0x00,0,0,0,0}}, 4},
        {ASIOSTFloat32MSB, 0.5, {{0x3F,0x00,0x00,0x00,0,0,0,0}}, 4},
        {ASIOSTFloat64MSB, 0.5, {{0x3F,0xE0,0x00,0x00,0x00,0x00,0x00,0x00}}, 8},
        {ASIOSTInt32MSB16, -0.5, {{0xFF,0xFF,0xC0,0x00,0,0,0,0}}, 4},
        {ASIOSTInt32MSB18, -0.5, {{0xFF,0xFF,0x00,0x00,0,0,0,0}}, 4},
        {ASIOSTInt32MSB20, -0.5, {{0xFF,0xFC,0x00,0x00,0,0,0,0}}, 4},
        {ASIOSTInt32MSB24, -0.5, {{0xFF,0xC0,0x00,0x00,0,0,0,0}}, 4},
        {ASIOSTInt16LSB, -0.5, {{0x00,0xC0,0,0,0,0,0,0}}, 2},
        {ASIOSTInt24LSB, -0.5, {{0x00,0x00,0xC0,0,0,0,0,0}}, 3},
        {ASIOSTInt32LSB, -0.5, {{0x00,0x00,0x00,0xC0,0,0,0,0}}, 4},
        {ASIOSTFloat32LSB, 0.5, {{0x00,0x00,0x00,0x3F,0,0,0,0}}, 4},
        {ASIOSTFloat64LSB, 0.5, {{0x00,0x00,0x00,0x00,0x00,0x00,0xE0,0x3F}}, 8},
        {ASIOSTInt32LSB16, -0.5, {{0x00,0xC0,0xFF,0xFF,0,0,0,0}}, 4},
        {ASIOSTInt32LSB18, -0.5, {{0x00,0x00,0xFF,0xFF,0,0,0,0}}, 4},
        {ASIOSTInt32LSB20, -0.5, {{0x00,0x00,0xFC,0xFF,0,0,0,0}}, 4},
        {ASIOSTInt32LSB24, -0.5, {{0x00,0x00,0xC0,0xFF,0,0,0,0}}, 4},
    }};

    for (const auto& vector : vectors)
    {
        Format format{};
        if (!InlineEqSampleFormat::describe(vector.type, format))
            return false;

        std::array<std::uint8_t, 8> actual{};
        InlineEqSampleFormat::encode(
            format,
            vector.value,
            actual.data());

        if (std::memcmp(
                actual.data(),
                vector.bytes.data(),
                vector.size) != 0)
        {
            return false;
        }

        const double decoded =
            InlineEqSampleFormat::decode(
                format,
                vector.bytes.data());

        if (std::fabs(decoded - vector.value) > 1.0e-12)
            return false;
    }

    return true;
}

bool testSaturationAndFloatRange()
{
    for (const auto type : {
             ASIOSTInt16LSB,
             ASIOSTInt24LSB,
             ASIOSTInt32LSB,
             ASIOSTInt32LSB16,
             ASIOSTInt32LSB18,
             ASIOSTInt32LSB20,
             ASIOSTInt32LSB24})
    {
        Format format{};
        if (!InlineEqSampleFormat::describe(type, format))
            return false;

        std::array<std::uint8_t, 8> bytes{};

        InlineEqSampleFormat::encode(
            format,
            1.5,
            bytes.data());

        const double positive =
            InlineEqSampleFormat::decode(
                format,
                bytes.data());

        InlineEqSampleFormat::encode(
            format,
            -1.5,
            bytes.data());

        const double negative =
            InlineEqSampleFormat::decode(
                format,
                bytes.data());

        if (!(positive < 1.0 && positive > 0.99) ||
            negative != -1.0)
        {
            return false;
        }
    }

    for (const auto type : {
             ASIOSTFloat32LSB,
             ASIOSTFloat64LSB,
             ASIOSTFloat32MSB,
             ASIOSTFloat64MSB})
    {
        Format format{};
        if (!InlineEqSampleFormat::describe(type, format))
            return false;

        std::array<std::uint8_t, 8> bytes{};
        InlineEqSampleFormat::encode(
            format,
            1.5,
            bytes.data());

        const double decoded =
            InlineEqSampleFormat::decode(
                format,
                bytes.data());

        if (std::fabs(decoded - 1.5) > 1.0e-6)
            return false;
    }

    return true;
}

bool testDsdFailClosed()
{
    for (const auto type : {
             ASIOSTDSDInt8LSB1,
             ASIOSTDSDInt8MSB1,
             ASIOSTDSDInt8NER8})
    {
        Format format{};
        if (InlineEqSampleFormat::describe(type, format) ||
            InlineEqSampleFormat::isSupportedPcm(type))
        {
            return false;
        }
    }

    Format unknown{};
    return
        !InlineEqSampleFormat::describe(
            static_cast<ASIOSampleType>(999),
            unknown);
}

bool testNonFiniteSanitization()
{
    Format f32{};
    Format f64{};

    if (!InlineEqSampleFormat::describe(ASIOSTFloat32LSB, f32) ||
        !InlineEqSampleFormat::describe(ASIOSTFloat64MSB, f64))
    {
        return false;
    }

    std::array<std::uint8_t, 8> bytes{};

    InlineEqSampleFormat::encode(
        f32,
        std::numeric_limits<double>::infinity(),
        bytes.data());

    if (InlineEqSampleFormat::decode(f32, bytes.data()) != 0.0)
        return false;

    const float nanValue =
        std::numeric_limits<float>::quiet_NaN();

    std::uint32_t nanBits = 0;
    std::memcpy(
        &nanBits,
        &nanValue,
        sizeof(nanBits));

    bytes[0] = static_cast<std::uint8_t>(nanBits & 0xFFu);
    bytes[1] = static_cast<std::uint8_t>((nanBits >> 8u) & 0xFFu);
    bytes[2] = static_cast<std::uint8_t>((nanBits >> 16u) & 0xFFu);
    bytes[3] = static_cast<std::uint8_t>((nanBits >> 24u) & 0xFFu);

    if (InlineEqSampleFormat::decode(f32, bytes.data()) != 0.0)
        return false;

    InlineEqSampleFormat::encode(
        f64,
        std::numeric_limits<double>::quiet_NaN(),
        bytes.data());

    return
        InlineEqSampleFormat::decode(
            f64,
            bytes.data()) ==
        0.0;
}
} // namespace

int main()
{
    std::puts("SAMPLE_FORMAT_ENUM_CONTRACT=PASS");

    if (!testDescriptorContract())
        return 10;
    std::puts("SAMPLE_FORMAT_PCM_DESCRIPTOR_TESTS=PASS");

    if (!testRoundTrips())
        return 20;
    std::puts("SAMPLE_FORMAT_PCM_ROUNDTRIP_TESTS=PASS");

    if (!testEndianAndAlignmentLayouts())
        return 30;
    std::puts("SAMPLE_FORMAT_ENDIAN_LAYOUT_TESTS=PASS");

    if (!testSaturationAndFloatRange())
        return 40;
    std::puts("SAMPLE_FORMAT_RANGE_POLICY_TESTS=PASS");

    if (!testDsdFailClosed())
        return 50;
    std::puts("SAMPLE_FORMAT_DSD_FAIL_CLOSED=PASS");

    if (!testNonFiniteSanitization())
        return 60;
    std::puts("SAMPLE_FORMAT_NONFINITE_SANITIZE=PASS");

    std::puts("SAMPLE_FORMAT_PCM_ADAPTERS=PASS");
    return 0;
}
