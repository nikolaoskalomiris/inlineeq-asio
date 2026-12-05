#include "FilterDesign.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace
{
using InlineEqFilterDesign::Coefficients;
using InlineEqFilterDesign::Mode;

struct CoefficientVector
{
    InlineEqPreset::FilterDefinition filter;
    double sampleRate = 0.0;
    Coefficients expected{};
};

bool nearlyEqual(
    double actual,
    double expected,
    double tolerance = 1.0e-12)
{
    return
        std::fabs(
            actual -
            expected) <=
        tolerance;
}

bool sameCoefficients(
    const Coefficients& actual,
    const Coefficients& expected)
{
    return
        nearlyEqual(actual.b0, expected.b0) &&
        nearlyEqual(actual.b1, expected.b1) &&
        nearlyEqual(actual.b2, expected.b2) &&
        nearlyEqual(actual.a1, expected.a1) &&
        nearlyEqual(actual.a2, expected.a2);
}

bool coefficientCompatibility()
{
    const std::array<CoefficientVector, 4> vectors{{
        {
            {InlineEqPreset::FilterType::Peaking, 1000.0, 6.0, 1.0},
            48000.0,
            {
                1.0439530869903351,
                -1.8953207239365961,
                0.86772228475985658,
                -1.8953207239365961,
                0.91167537175019153
            }
        },
        {
            {InlineEqPreset::FilterType::LowShelf, 105.0, 5.5, 0.71},
            96000.0,
            {
                1.0015398851015138,
                -1.9917225349180483,
                0.99024720114230536,
                -1.9917376759335808,
                0.9917719452282866
            }
        },
        {
            {InlineEqPreset::FilterType::HighShelf, 10000.0, -4.0, 0.71},
            44100.0,
            {
                0.77882124200675973,
                -0.028723408526251038,
                0.13535383398734302,
                -0.30447086091517883,
                0.18992252838303053
            }
        },
        {
            {InlineEqPreset::FilterType::Peaking, 20000.0, 6.0, 1.0},
            44100.0,
            {
                1.0920574521135327,
                1.7381399917074474,
                0.72295121298113385,
                1.7381399917074474,
                0.81500866509466652
            }
        }
    }};

    for (const auto& vector : vectors)
    {
        Coefficients actual{};

        if (!InlineEqFilterDesign::design(
                vector.filter,
                vector.sampleRate,
                InlineEqFilterDesign::kCompatibilityMode,
                actual) ||
            !sameCoefficients(
                actual,
                vector.expected))
        {
            return false;
        }
    }

    return true;
}

bool invalidInputFailsClosed()
{
    Coefficients coefficients{};

    InlineEqPreset::FilterDefinition valid{
        InlineEqPreset::FilterType::Peaking,
        1000.0,
        6.0,
        1.0
    };

    auto invalidFrequency = valid;
    invalidFrequency.frequencyHz =
        24000.0;

    auto invalidQ = valid;
    invalidQ.q =
        0.0;

    return
        !InlineEqFilterDesign::design(
            valid,
            0.0,
            InlineEqFilterDesign::kCompatibilityMode,
            coefficients) &&
        !InlineEqFilterDesign::design(
            invalidFrequency,
            48000.0,
            InlineEqFilterDesign::kCompatibilityMode,
            coefficients) &&
        !InlineEqFilterDesign::design(
            invalidQ,
            48000.0,
            InlineEqFilterDesign::kCompatibilityMode,
            coefficients) &&
        !InlineEqFilterDesign::design(
            valid,
            48000.0,
            static_cast<Mode>(999u),
            coefficients);
}

bool findHalfGainCrossing(
    const Coefficients& coefficients,
    double sampleRate,
    double leftHz,
    double rightHz,
    double targetDb,
    double& crossingHz)
{
    double leftDb = 0.0;
    double rightDb = 0.0;

    if (!InlineEqFilterDesign::responseDbAt(
            coefficients,
            sampleRate,
            leftHz,
            leftDb) ||
        !InlineEqFilterDesign::responseDbAt(
            coefficients,
            sampleRate,
            rightHz,
            rightDb))
    {
        return false;
    }

    double leftError =
        leftDb -
        targetDb;
    double rightError =
        rightDb -
        targetDb;

    if (leftError == 0.0)
    {
        crossingHz =
            leftHz;
        return true;
    }

    if (rightError == 0.0)
    {
        crossingHz =
            rightHz;
        return true;
    }

    if ((leftError < 0.0) ==
        (rightError < 0.0))
    {
        return false;
    }

    for (int iteration = 0;
         iteration < 80;
         ++iteration)
    {
        const double middleHz =
            0.5 *
            (leftHz + rightHz);

        double middleDb = 0.0;

        if (!InlineEqFilterDesign::responseDbAt(
                coefficients,
                sampleRate,
                middleHz,
                middleDb))
        {
            return false;
        }

        const double middleError =
            middleDb -
            targetDb;

        if ((leftError < 0.0) ==
            (middleError < 0.0))
        {
            leftHz =
                middleHz;
            leftError =
                middleError;
        }
        else
        {
            rightHz =
                middleHz;
            rightError =
                middleError;
        }
    }

    crossingHz =
        0.5 *
        (leftHz + rightHz);

    return true;
}

bool peakingHalfGainBandwidth(
    double sampleRate,
    double centerHz,
    double gainDb,
    double q,
    double& lowerHz,
    double& upperHz,
    double& bandwidthHz)
{
    InlineEqPreset::FilterDefinition filter{
        InlineEqPreset::FilterType::Peaking,
        centerHz,
        gainDb,
        q
    };

    Coefficients coefficients{};

    if (!InlineEqFilterDesign::design(
            filter,
            sampleRate,
            InlineEqFilterDesign::kCompatibilityMode,
            coefficients))
    {
        return false;
    }

    const double targetDb =
        gainDb * 0.5;

    if (!findHalfGainCrossing(
            coefficients,
            sampleRate,
            0.0,
            centerHz,
            targetDb,
            lowerHz) ||
        !findHalfGainCrossing(
            coefficients,
            sampleRate,
            centerHz,
            sampleRate * 0.5,
            targetDb,
            upperHz))
    {
        return false;
    }

    bandwidthHz =
        upperHz -
        lowerHz;

    return
        bandwidthHz > 0.0;
}

bool crampingAudit()
{
    double lowFrequencyWarp = 0.0;
    double tenKhzWarp = 0.0;
    double nearNyquistWarp = 0.0;
    double highRateWarp = 0.0;

    if (!InlineEqFilterDesign::rbjQAlphaWarpRatio(
            1000.0,
            48000.0,
            lowFrequencyWarp) ||
        !InlineEqFilterDesign::rbjQAlphaWarpRatio(
            10000.0,
            44100.0,
            tenKhzWarp) ||
        !InlineEqFilterDesign::rbjQAlphaWarpRatio(
            20000.0,
            44100.0,
            nearNyquistWarp) ||
        !InlineEqFilterDesign::rbjQAlphaWarpRatio(
            20000.0,
            192000.0,
            highRateWarp))
    {
        return false;
    }

    double lowRateLower = 0.0;
    double lowRateUpper = 0.0;
    double lowRateBandwidth = 0.0;

    double highRateLower = 0.0;
    double highRateUpper = 0.0;
    double highRateBandwidth = 0.0;

    if (!peakingHalfGainBandwidth(
            44100.0,
            20000.0,
            6.0,
            1.0,
            lowRateLower,
            lowRateUpper,
            lowRateBandwidth) ||
        !peakingHalfGainBandwidth(
            192000.0,
            20000.0,
            6.0,
            1.0,
            highRateLower,
            highRateUpper,
            highRateBandwidth))
    {
        return false;
    }

    std::printf(
        "RBJ_Q_ALPHA_WARP_1K_48K=%.9f\n",
        lowFrequencyWarp);
    std::printf(
        "RBJ_Q_ALPHA_WARP_10K_44K1=%.9f\n",
        tenKhzWarp);
    std::printf(
        "RBJ_Q_ALPHA_WARP_20K_44K1=%.9f\n",
        nearNyquistWarp);
    std::printf(
        "RBJ_Q_ALPHA_WARP_20K_192K=%.9f\n",
        highRateWarp);

    std::printf(
        "RBJ_PK_20K_44K1_HALF_GAIN_LOWER_HZ=%.3f\n",
        lowRateLower);
    std::printf(
        "RBJ_PK_20K_44K1_HALF_GAIN_UPPER_HZ=%.3f\n",
        lowRateUpper);
    std::printf(
        "RBJ_PK_20K_44K1_HALF_GAIN_BANDWIDTH_HZ=%.3f\n",
        lowRateBandwidth);

    std::printf(
        "RBJ_PK_20K_192K_HALF_GAIN_LOWER_HZ=%.3f\n",
        highRateLower);
    std::printf(
        "RBJ_PK_20K_192K_HALF_GAIN_UPPER_HZ=%.3f\n",
        highRateUpper);
    std::printf(
        "RBJ_PK_20K_192K_HALF_GAIN_BANDWIDTH_HZ=%.3f\n",
        highRateBandwidth);

    return
        lowFrequencyWarp > 0.99 &&
        tenKhzWarp < 0.75 &&
        nearNyquistWarp < 0.15 &&
        highRateWarp > 0.90 &&
        lowRateBandwidth < 2500.0 &&
        highRateBandwidth > 17000.0 &&
        highRateBandwidth >
            lowRateBandwidth * 8.0;
}
} // namespace

int main()
{
    if (InlineEqFilterDesign::kCompatibilityMode !=
            Mode::EqualizerApoRbjQ ||
        std::string(
            InlineEqFilterDesign::modeName(
                InlineEqFilterDesign::kCompatibilityMode)) !=
            "EQUALIZER_APO_RBJ_Q")
    {
        return 10;
    }

    std::puts(
        "FILTER_MODE_EQUALIZER_APO_RBJ_Q=PASS");

    if (!coefficientCompatibility())
        return 20;

    std::puts(
        "FILTER_EQUALIZER_APO_COEFFICIENT_VECTORS=PASS");

    if (!invalidInputFailsClosed())
        return 30;

    std::puts(
        "FILTER_DESIGN_FAIL_CLOSED=PASS");

    if (!crampingAudit())
        return 40;

    std::puts(
        "FILTER_RBJ_NYQUIST_CRAMPING_AUDIT=PASS");

    std::puts(
        "FILTER_FIDELITY_COMPATIBILITY_CONTRACT=PASS");

    return 0;
}
