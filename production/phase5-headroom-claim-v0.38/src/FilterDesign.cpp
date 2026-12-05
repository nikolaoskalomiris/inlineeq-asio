#include "FilterDesign.h"

#include <cmath>
#include <complex>

namespace InlineEqFilterDesign
{
namespace
{
constexpr double kPi =
    3.141592653589793238462643383279502884;
}

const char* modeName(
    Mode mode) noexcept
{
    switch (mode)
    {
    case Mode::EqualizerApoRbjQ:
        return "EQUALIZER_APO_RBJ_Q";
    }

    return "UNKNOWN";
}

bool design(
    const InlineEqPreset::FilterDefinition& filter,
    double sampleRate,
    Mode mode,
    Coefficients& result) noexcept
{
    result = {};

    if (mode != Mode::EqualizerApoRbjQ ||
        !std::isfinite(sampleRate) ||
        !(sampleRate > 0.0) ||
        !std::isfinite(filter.frequencyHz) ||
        !(filter.frequencyHz > 0.0) ||
        !(filter.frequencyHz < sampleRate * 0.5) ||
        !std::isfinite(filter.gainDb) ||
        !std::isfinite(filter.q) ||
        !(filter.q > 0.0))
    {
        return false;
    }

    // Pinned Equalizer APO compatibility contract:
    // PureLin/EqualizerAPO
    // d8acbd795cc7792161653c4be437439c9a6c7562
    // filters/BiQuad.cpp
    //
    // InlineEQ's schema stores Q for PK/LSC/HSC. Equalizer APO selects this
    // branch when isBandwidthOrS == false:
    //   alpha = sin(omega) / (2 * Q)
    const double A =
        std::pow(
            10.0,
            filter.gainDb / 40.0);
    const double omega =
        2.0 *
        kPi *
        filter.frequencyHz /
        sampleRate;
    const double sn =
        std::sin(
            omega);
    const double cs =
        std::cos(
            omega);
    const double alpha =
        sn /
        (2.0 * filter.q);
    const double beta =
        2.0 *
        std::sqrt(A) *
        alpha;

    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a0 = 1.0;
    double a1 = 0.0;
    double a2 = 0.0;

    switch (filter.type)
    {
    case InlineEqPreset::FilterType::Peaking:
        b0 = 1.0 + alpha * A;
        b1 = -2.0 * cs;
        b2 = 1.0 - alpha * A;
        a0 = 1.0 + alpha / A;
        a1 = -2.0 * cs;
        a2 = 1.0 - alpha / A;
        break;

    case InlineEqPreset::FilterType::LowShelf:
        b0 =
            A *
            ((A + 1.0) -
             (A - 1.0) * cs +
             beta);
        b1 =
            2.0 *
            A *
            ((A - 1.0) -
             (A + 1.0) * cs);
        b2 =
            A *
            ((A + 1.0) -
             (A - 1.0) * cs -
             beta);
        a0 =
            (A + 1.0) +
            (A - 1.0) * cs +
            beta;
        a1 =
            -2.0 *
            ((A - 1.0) +
             (A + 1.0) * cs);
        a2 =
            (A + 1.0) +
            (A - 1.0) * cs -
            beta;
        break;

    case InlineEqPreset::FilterType::HighShelf:
        b0 =
            A *
            ((A + 1.0) +
             (A - 1.0) * cs +
             beta);
        b1 =
            -2.0 *
            A *
            ((A - 1.0) +
             (A + 1.0) * cs);
        b2 =
            A *
            ((A + 1.0) +
             (A - 1.0) * cs -
             beta);
        a0 =
            (A + 1.0) -
            (A - 1.0) * cs +
            beta;
        a1 =
            2.0 *
            ((A - 1.0) -
             (A + 1.0) * cs);
        a2 =
            (A + 1.0) -
            (A - 1.0) * cs -
            beta;
        break;

    default:
        return false;
    }

    if (!std::isfinite(a0) ||
        a0 == 0.0)
    {
        return false;
    }

    result.b0 = b0 / a0;
    result.b1 = b1 / a0;
    result.b2 = b2 / a0;
    result.a1 = a1 / a0;
    result.a2 = a2 / a0;

    return
        std::isfinite(result.b0) &&
        std::isfinite(result.b1) &&
        std::isfinite(result.b2) &&
        std::isfinite(result.a1) &&
        std::isfinite(result.a2);
}

bool responseDbAt(
    const Coefficients& coefficients,
    double sampleRate,
    double frequencyHz,
    double& db) noexcept
{
    db = 0.0;

    if (!std::isfinite(sampleRate) ||
        !(sampleRate > 0.0) ||
        !std::isfinite(frequencyHz) ||
        frequencyHz < 0.0 ||
        frequencyHz > sampleRate * 0.5)
    {
        return false;
    }

    const double omega =
        2.0 *
        kPi *
        frequencyHz /
        sampleRate;

    const std::complex<double> z1{
        std::cos(omega),
        -std::sin(omega)
    };

    const std::complex<double> z2 =
        z1 * z1;

    const std::complex<double> numerator =
        coefficients.b0 +
        coefficients.b1 * z1 +
        coefficients.b2 * z2;

    const std::complex<double> denominator =
        1.0 +
        coefficients.a1 * z1 +
        coefficients.a2 * z2;

    const double numeratorMagnitude =
        std::abs(numerator);
    const double denominatorMagnitude =
        std::abs(denominator);

    if (!(numeratorMagnitude > 0.0) ||
        !(denominatorMagnitude > 0.0) ||
        !std::isfinite(numeratorMagnitude) ||
        !std::isfinite(denominatorMagnitude))
    {
        return false;
    }

    db =
        20.0 *
        std::log10(
            numeratorMagnitude /
            denominatorMagnitude);

    return
        std::isfinite(db);
}

bool rbjQAlphaWarpRatio(
    double frequencyHz,
    double sampleRate,
    double& ratio) noexcept
{
    ratio = 0.0;

    if (!std::isfinite(sampleRate) ||
        !(sampleRate > 0.0) ||
        !std::isfinite(frequencyHz) ||
        !(frequencyHz > 0.0) ||
        !(frequencyHz < sampleRate * 0.5))
    {
        return false;
    }

    const double omega =
        2.0 *
        kPi *
        frequencyHz /
        sampleRate;

    ratio =
        std::sin(omega) /
        omega;

    return
        std::isfinite(ratio) &&
        ratio > 0.0 &&
        ratio < 1.0;
}

} // namespace InlineEqFilterDesign
