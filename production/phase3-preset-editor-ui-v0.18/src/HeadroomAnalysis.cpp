#include "HeadroomAnalysis.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace
{
constexpr double kPi =
    3.141592653589793238462643383279502884;
constexpr std::size_t kGlobalIntervals = 32768;
constexpr std::size_t kLocalIntervals = 128;
constexpr int kRefinementIterations = 56;
constexpr double kGlobalLowerFraction = 1.0e-9;
constexpr double kLocalLogHalfWidth = 0.20;

struct BiquadCoefficients
{
    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a1 = 0.0;
    double a2 = 0.0;
};

bool designBiquad(
    const InlineEqPreset::FilterDefinition& filter,
    double sampleRate,
    BiquadCoefficients& result)
{
    const double A = std::pow(10.0, filter.gainDb / 40.0);
    const double omega =
        2.0 * kPi * filter.frequencyHz / sampleRate;
    const double sn = std::sin(omega);
    const double cs = std::cos(omega);
    const double alpha = sn / (2.0 * filter.q);
    const double beta = 2.0 * std::sqrt(A) * alpha;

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
        b0 = A * ((A + 1.0) - (A - 1.0) * cs + beta);
        b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cs);
        b2 = A * ((A + 1.0) - (A - 1.0) * cs - beta);
        a0 = (A + 1.0) + (A - 1.0) * cs + beta;
        a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cs);
        a2 = (A + 1.0) + (A - 1.0) * cs - beta;
        break;

    case InlineEqPreset::FilterType::HighShelf:
        b0 = A * ((A + 1.0) + (A - 1.0) * cs + beta);
        b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cs);
        b2 = A * ((A + 1.0) + (A - 1.0) * cs - beta);
        a0 = (A + 1.0) - (A - 1.0) * cs + beta;
        a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cs);
        a2 = (A + 1.0) - (A - 1.0) * cs - beta;
        break;

    default:
        return false;
    }

    if (!std::isfinite(a0) || a0 == 0.0)
        return false;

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
    const std::vector<BiquadCoefficients>& coefficients,
    double sampleRate,
    double frequencyHz,
    double& db)
{
    const double omega = 2.0 * kPi * frequencyHz / sampleRate;
    const std::complex<double> z1{
        std::cos(omega),
        -std::sin(omega)
    };
    const std::complex<double> z2 = z1 * z1;

    double totalDb = 0.0;

    for (const BiquadCoefficients& c : coefficients)
    {
        const std::complex<double> numerator =
            c.b0 + c.b1 * z1 + c.b2 * z2;
        const std::complex<double> denominator =
            1.0 + c.a1 * z1 + c.a2 * z2;

        const double numeratorMagnitude = std::abs(numerator);
        const double denominatorMagnitude = std::abs(denominator);

        if (!(numeratorMagnitude > 0.0) ||
            !(denominatorMagnitude > 0.0) ||
            !std::isfinite(numeratorMagnitude) ||
            !std::isfinite(denominatorMagnitude))
        {
            return false;
        }

        totalDb +=
            20.0 * std::log10(numeratorMagnitude) -
            20.0 * std::log10(denominatorMagnitude);
    }

    if (!std::isfinite(totalDb))
        return false;

    db = totalDb;
    return true;
}

bool updatePeak(
    const std::vector<BiquadCoefficients>& coefficients,
    double sampleRate,
    double frequencyHz,
    double& peakDb,
    double& peakFrequencyHz)
{
    double db = 0.0;
    if (!responseDbAt(
            coefficients,
            sampleRate,
            frequencyHz,
            db))
    {
        return false;
    }

    if (db > peakDb ||
        (db == peakDb && frequencyHz < peakFrequencyHz))
    {
        peakDb = db;
        peakFrequencyHz = frequencyHz;
    }

    return true;
}

bool refineLogMaximum(
    const std::vector<BiquadCoefficients>& coefficients,
    double sampleRate,
    double leftHz,
    double rightHz,
    double& peakDb,
    double& peakFrequencyHz)
{
    if (!(leftHz > 0.0) || !(rightHz > leftHz))
        return true;

    double a = std::log(leftHz);
    double b = std::log(rightHz);

    constexpr double phi =
        0.61803398874989484820458683436563811772;

    double x1 = b - phi * (b - a);
    double x2 = a + phi * (b - a);
    double f1 = 0.0;
    double f2 = 0.0;

    if (!responseDbAt(
            coefficients,
            sampleRate,
            std::exp(x1),
            f1) ||
        !responseDbAt(
            coefficients,
            sampleRate,
            std::exp(x2),
            f2))
    {
        return false;
    }

    for (int i = 0; i < kRefinementIterations; ++i)
    {
        if (f1 < f2)
        {
            a = x1;
            x1 = x2;
            f1 = f2;
            x2 = a + phi * (b - a);
            if (!responseDbAt(
                    coefficients,
                    sampleRate,
                    std::exp(x2),
                    f2))
            {
                return false;
            }
        }
        else
        {
            b = x2;
            x2 = x1;
            f2 = f1;
            x1 = b - phi * (b - a);
            if (!responseDbAt(
                    coefficients,
                    sampleRate,
                    std::exp(x1),
                    f1))
            {
                return false;
            }
        }
    }

    const double x = f1 >= f2 ? x1 : x2;
    return updatePeak(
        coefficients,
        sampleRate,
        std::exp(x),
        peakDb,
        peakFrequencyHz);
}

bool analyzeLogGrid(
    const std::vector<BiquadCoefficients>& coefficients,
    double sampleRate,
    double leftHz,
    double rightHz,
    std::size_t intervals,
    double& peakDb,
    double& peakFrequencyHz)
{
    if (!(leftHz > 0.0) || !(rightHz > leftHz) || intervals < 2)
        return true;

    const double logLeft = std::log(leftHz);
    const double logRight = std::log(rightHz);
    const double step =
        (logRight - logLeft) / static_cast<double>(intervals);

    std::vector<double> frequencies(intervals + 1);
    std::vector<double> values(intervals + 1);

    for (std::size_t i = 0; i <= intervals; ++i)
    {
        const double frequency =
            std::exp(logLeft + step * static_cast<double>(i));

        frequencies[i] = frequency;

        if (!responseDbAt(
                coefficients,
                sampleRate,
                frequency,
                values[i]))
        {
            return false;
        }

        if (values[i] > peakDb ||
            (values[i] == peakDb &&
             frequency < peakFrequencyHz))
        {
            peakDb = values[i];
            peakFrequencyHz = frequency;
        }
    }

    for (std::size_t i = 1; i < intervals; ++i)
    {
        if (values[i] >= values[i - 1] &&
            values[i] >= values[i + 1])
        {
            if (!refineLogMaximum(
                    coefficients,
                    sampleRate,
                    frequencies[i - 1],
                    frequencies[i + 1],
                    peakDb,
                    peakFrequencyHz))
            {
                return false;
            }
        }
    }

    return true;
}

double roundedRecommendedPreamp(double filterPeakDb)
{
    if (!(filterPeakDb > 0.0))
        return 0.0;

    const double requiredAttenuation =
        filterPeakDb +
        InlineEqHeadroom::kRecommendedSafetyMarginDb;

    const double steps =
        requiredAttenuation /
        InlineEqHeadroom::kRecommendedPreampStepDb;

    // Ignore sub-nanodB-scale evaluation noise at an exact 0.1 dB boundary.
    // The tolerance is many orders of magnitude below the public 0.1 dB
    // recommendation step and prevents 5.8000000001 from becoming 5.9.
    const double roundedSteps =
        std::ceil(steps - 1.0e-7);

    return
        -roundedSteps *
        InlineEqHeadroom::kRecommendedPreampStepDb;
}
} // namespace

namespace InlineEqHeadroom
{
bool analyzePreset(
    const InlineEqPreset::PresetDefinition& preset,
    double sampleRate,
    AnalysisResult& result,
    std::string& error)
{
    result = {};

    if (!std::isfinite(sampleRate) || !(sampleRate > 0.0))
    {
        error = "headroom analysis requires a positive finite sample rate";
        return false;
    }

    if (!InlineEqPreset::validatePresetDefinition(preset, error))
        return false;

    const double nyquist = sampleRate * 0.5;

    std::vector<BiquadCoefficients> coefficients;
    coefficients.reserve(preset.filters.size());

    for (std::size_t i = 0; i < preset.filters.size(); ++i)
    {
        const InlineEqPreset::FilterDefinition& filter =
            preset.filters[i];

        if (!(filter.frequencyHz < nyquist))
        {
            error =
                "headroom analysis requires every filter below runtime Nyquist";
            return false;
        }

        BiquadCoefficients c;
        if (!designBiquad(filter, sampleRate, c))
        {
            error =
                "headroom analysis could not design filter at index " +
                std::to_string(i);
            return false;
        }

        coefficients.push_back(c);
    }

    double peakDb = -std::numeric_limits<double>::infinity();
    double peakFrequencyHz = 0.0;

    if (!updatePeak(
            coefficients,
            sampleRate,
            0.0,
            peakDb,
            peakFrequencyHz) ||
        !updatePeak(
            coefficients,
            sampleRate,
            nyquist,
            peakDb,
            peakFrequencyHz))
    {
        error = "headroom response evaluation failed at an endpoint";
        return false;
    }

    const double globalLower =
        std::max(
            nyquist * kGlobalLowerFraction,
            std::numeric_limits<double>::min());

    if (globalLower < nyquist &&
        !analyzeLogGrid(
            coefficients,
            sampleRate,
            globalLower,
            nyquist,
            kGlobalIntervals,
            peakDb,
            peakFrequencyHz))
    {
        error = "headroom global response scan failed";
        return false;
    }

    for (const InlineEqPreset::FilterDefinition& filter : preset.filters)
    {
        if (!updatePeak(
                coefficients,
                sampleRate,
                filter.frequencyHz,
                peakDb,
                peakFrequencyHz))
        {
            error = "headroom response evaluation failed at filter frequency";
            return false;
        }

        const double localLeft =
            std::max(
                std::numeric_limits<double>::min(),
                filter.frequencyHz * std::exp(-kLocalLogHalfWidth));
        const double localRight =
            std::min(
                nyquist,
                filter.frequencyHz * std::exp(kLocalLogHalfWidth));

        if (localLeft < localRight &&
            !analyzeLogGrid(
                coefficients,
                sampleRate,
                localLeft,
                localRight,
                kLocalIntervals,
                peakDb,
                peakFrequencyHz))
        {
            error = "headroom local response scan failed";
            return false;
        }
    }

    if (!std::isfinite(peakDb) ||
        !std::isfinite(peakFrequencyHz))
    {
        error = "headroom analysis produced a non-finite result";
        return false;
    }

    // Treat sub-nanodB response residues as numerical zero. Exact unity
    // endpoints and cut-only cascades can otherwise evaluate a few 1e-13 dB
    // above zero and incorrectly trigger the positive-peak recommendation.
    if (std::fabs(peakDb) <= 1.0e-9)
        peakDb = 0.0;

    result.filterPeakDb = peakDb;
    result.peakFrequencyHz = peakFrequencyHz;
    result.presetPreampDb = preset.preampDb;
    result.modeledPeakDb = preset.preampDb + peakDb;
    result.modeledHeadroomDb = -result.modeledPeakDb;
    result.recommendedPreampDb =
        roundedRecommendedPreamp(peakDb);
    result.recommendedHeadroomDb =
        -(result.recommendedPreampDb + peakDb);

    error.clear();
    return true;
}

bool calculateResponseCurve(
    const InlineEqPreset::PresetDefinition& preset,
    double sampleRate,
    double minimumFrequencyHz,
    double maximumFrequencyHz,
    std::size_t pointCount,
    std::vector<ResponsePoint>& points,
    std::string& error)
{
    points.clear();

    if (!std::isfinite(sampleRate) || !(sampleRate > 0.0))
    {
        error = "response curve requires a positive finite sample rate";
        return false;
    }

    if (!InlineEqPreset::validatePresetDefinition(preset, error))
        return false;

    const double nyquist = sampleRate * 0.5;

    if (!std::isfinite(minimumFrequencyHz) ||
        !std::isfinite(maximumFrequencyHz) ||
        !(minimumFrequencyHz > 0.0) ||
        !(maximumFrequencyHz > minimumFrequencyHz) ||
        !(maximumFrequencyHz <= nyquist))
    {
        error = "response curve frequency range must be positive, ordered and at or below Nyquist";
        return false;
    }

    if (pointCount < 2 || pointCount > 16384)
    {
        error = "response curve point count must be between 2 and 16384";
        return false;
    }

    std::vector<BiquadCoefficients> coefficients;
    coefficients.reserve(preset.filters.size());

    for (std::size_t i = 0; i < preset.filters.size(); ++i)
    {
        const auto& filter = preset.filters[i];

        if (!(filter.frequencyHz < nyquist))
        {
            error =
                "response curve requires every filter below runtime Nyquist";
            return false;
        }

        BiquadCoefficients c;
        if (!designBiquad(filter, sampleRate, c))
        {
            error =
                "response curve could not design filter at index " +
                std::to_string(i);
            return false;
        }

        coefficients.push_back(c);
    }

    const double logMinimum = std::log(minimumFrequencyHz);
    const double logMaximum = std::log(maximumFrequencyHz);
    const double denominator =
        static_cast<double>(pointCount - 1);

    points.reserve(pointCount);

    for (std::size_t i = 0; i < pointCount; ++i)
    {
        const double unit =
            static_cast<double>(i) / denominator;

        const double frequency =
            std::exp(
                logMinimum +
                (logMaximum - logMinimum) * unit);

        double filterDb = 0.0;
        if (!responseDbAt(
                coefficients,
                sampleRate,
                frequency,
                filterDb))
        {
            points.clear();
            error = "response curve evaluation failed";
            return false;
        }

        ResponsePoint point;
        point.frequencyHz = frequency;
        point.filterDb = std::fabs(filterDb) <= 1.0e-12
            ? 0.0
            : filterDb;
        point.totalDb = point.filterDb + preset.preampDb;

        if (!std::isfinite(point.totalDb))
        {
            points.clear();
            error = "response curve produced a non-finite result";
            return false;
        }

        points.push_back(point);
    }

    error.clear();
    return true;
}

} // namespace InlineEqHeadroom
