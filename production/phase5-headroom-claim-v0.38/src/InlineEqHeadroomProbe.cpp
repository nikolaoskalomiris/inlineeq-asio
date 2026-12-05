#include "HeadroomAnalysis.h"
#include "SampleRatePolicy.h"

#include <cmath>
#include <cstdio>
#include <cwchar>
#include <iomanip>
#include <iostream>
#include <string>

namespace
{
constexpr double kSampleRate = 96000.0;
constexpr double kToleranceDb = 1.0e-6;
constexpr double kToleranceHz = 1.0e-6;

InlineEqPreset::PresetDefinition basePreset()
{
    InlineEqPreset::PresetDefinition preset;
    preset.schema = InlineEqPreset::kSchemaVersion;
    preset.name = "Headroom test";
    preset.description = "Offline headroom analysis test";
    preset.channels = {0, 1};
    preset.preampDb = 0.0;
    return preset;
}

InlineEqPreset::FilterDefinition filter(
    InlineEqPreset::FilterType type,
    double frequencyHz,
    double gainDb,
    double q)
{
    InlineEqPreset::FilterDefinition f;
    f.type = type;
    f.frequencyHz = frequencyHz;
    f.gainDb = gainDb;
    f.q = q;
    return f;
}

bool approximatelyEqual(double actual, double expected, double tolerance)
{
    return std::fabs(actual - expected) <= tolerance;
}

bool analyze(
    const InlineEqPreset::PresetDefinition& preset,
    InlineEqHeadroom::AnalysisResult& result)
{
    std::string error;
    if (!InlineEqHeadroom::analyzePreset(
            preset,
            kSampleRate,
            result,
            error))
    {
        std::fprintf(stderr, "headroom analysis failed: %s\n", error.c_str());
        return false;
    }

    return true;
}

int runSelfTest()
{
    if (InlineEqHeadroom::kClaimScope !=
            InlineEqHeadroom::ClaimScope::SteadyStateDigitalMagnitudeResponse ||
        InlineEqHeadroom::kProvidesTruePeakGuarantee ||
        InlineEqHeadroom::kProvidesIntersamplePeakGuarantee ||
        !approximatelyEqual(
            InlineEqHeadroom::kRecommendedSafetyMarginDb,
            0.3,
            1.0e-12) ||
        !approximatelyEqual(
            InlineEqHeadroom::kRecommendedPreampStepDb,
            0.1,
            1.0e-12))
    {
        std::fprintf(
            stderr,
            "headroom claim contract mismatch\n");
        return 9;
    }

    std::printf(
        "HEADROOM_CLAIM_SCOPE_STEADY_STATE_DIGITAL=PASS\n");
    std::printf(
        "HEADROOM_CLAIM_NOT_TRUE_PEAK=PASS\n");
    std::printf(
        "HEADROOM_CLAIM_NOT_INTERSAMPLE_PEAK=PASS\n");
    std::printf(
        "HEADROOM_CLAIM_SAFETY_MARGIN_DB=0.300000\n");
    std::printf(
        "HEADROOM_CLAIM_PREAMP_STEP_DB=0.100000\n");
    {
        auto preset = basePreset();
        InlineEqHeadroom::AnalysisResult result;
        if (!analyze(preset, result) ||
            !approximatelyEqual(result.filterPeakDb, 0.0, kToleranceDb) ||
            !approximatelyEqual(result.peakFrequencyHz, 0.0, kToleranceHz) ||
            !approximatelyEqual(result.recommendedPreampDb, 0.0, kToleranceDb))
        {
            std::fprintf(stderr, "flat response test failed\n");
            return 10;
        }
    }

    {
        auto preset = basePreset();
        preset.preampDb = -5.8;
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::LowShelf,
            105.0,
            5.5,
            0.71));

        InlineEqHeadroom::AnalysisResult result;
        if (!analyze(preset, result) ||
            !approximatelyEqual(result.filterPeakDb, 5.50008804, 1.0e-5) ||
            !approximatelyEqual(result.peakFrequencyHz, 6.53256, 0.05) ||
            !approximatelyEqual(result.modeledHeadroomDb, 0.29991196, 1.0e-5) ||
            !approximatelyEqual(result.recommendedPreampDb, -5.9, kToleranceDb) ||
            !approximatelyEqual(result.recommendedHeadroomDb, 0.39991196, 1.0e-5))
        {
            std::fprintf(
                stderr,
                "low-shelf response-peak test failed: "
                "peakDb=%.9f peakHz=%.9f modeledHeadroomDb=%.9f "
                "recommendedPreampDb=%.9f recommendedHeadroomDb=%.9f\n",
                result.filterPeakDb,
                result.peakFrequencyHz,
                result.modeledHeadroomDb,
                result.recommendedPreampDb,
                result.recommendedHeadroomDb);
            return 11;
        }
    }

    {
        auto preset = basePreset();
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::HighShelf,
            10000.0,
            4.0,
            0.71));

        InlineEqHeadroom::AnalysisResult result;
        if (!analyze(preset, result) ||
            !approximatelyEqual(result.filterPeakDb, 4.00006501, 1.0e-5) ||
            !approximatelyEqual(result.peakFrequencyHz, 42397.8783, 1.0) ||
            !approximatelyEqual(result.recommendedPreampDb, -4.4, kToleranceDb))
        {
            std::fprintf(
                stderr,
                "high-shelf response-peak test failed: "
                "peakDb=%.9f peakHz=%.9f recommendedPreampDb=%.9f\n",
                result.filterPeakDb,
                result.peakFrequencyHz,
                result.recommendedPreampDb);
            return 12;
        }
    }

    {
        auto preset = basePreset();
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            1000.0,
            6.0,
            1.0));

        InlineEqHeadroom::AnalysisResult result;
        if (!analyze(preset, result) ||
            !approximatelyEqual(result.filterPeakDb, 6.0, 1.0e-5) ||
            !approximatelyEqual(result.peakFrequencyHz, 1000.0, 1.0e-3) ||
            !approximatelyEqual(result.recommendedPreampDb, -6.3, kToleranceDb))
        {
            std::fprintf(stderr, "peaking-center test failed\n");
            return 13;
        }
    }

    {
        auto preset = basePreset();
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            1000.0,
            12.0,
            100.0));

        InlineEqHeadroom::AnalysisResult result;
        if (!analyze(preset, result) ||
            !approximatelyEqual(result.filterPeakDb, 12.0, 1.0e-4) ||
            !approximatelyEqual(result.peakFrequencyHz, 1000.0, 1.0e-2) ||
            !approximatelyEqual(result.recommendedPreampDb, -12.3, kToleranceDb))
        {
            std::fprintf(stderr, "high-Q peaking test failed\n");
            return 14;
        }
    }

    {
        auto preset = basePreset();
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            1000.0,
            -12.0,
            10.0));

        InlineEqHeadroom::AnalysisResult result;
        if (!analyze(preset, result) ||
            !approximatelyEqual(result.filterPeakDb, 0.0, kToleranceDb) ||
            !approximatelyEqual(result.recommendedPreampDb, 0.0, kToleranceDb))
        {
            std::fprintf(stderr, "cut-only recommendation test failed\n");
            return 15;
        }
    }

    {
        auto preset = basePreset();

        std::vector<InlineEqHeadroom::ResponsePoint> points;
        std::string error;
        if (!InlineEqHeadroom::calculateResponseCurve(
                preset,
                kSampleRate,
                5.0,
                kSampleRate * 0.5,
                16,
                points,
                error) ||
            points.size() != 16 ||
            !approximatelyEqual(
                points.back().frequencyHz,
                kSampleRate * 0.5,
                1.0e-6))
        {
            std::fprintf(stderr, "response-curve Nyquist endpoint failed: %s\n", error.c_str());
            return 20;
        }
    }

    {
        auto preset = basePreset();
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            48000.0,
            3.0,
            1.0));

        InlineEqHeadroom::AnalysisResult result;
        std::string error;
        if (InlineEqHeadroom::analyzePreset(
                preset,
                kSampleRate,
                result,
                error))
        {
            std::fprintf(stderr, "Nyquist rejection test unexpectedly passed\n");
            return 16;
        }
    }

    {
        auto preset = basePreset();
        preset.preampDb = -3.0;

        std::vector<InlineEqHeadroom::ResponsePoint> points;
        std::string error;
        if (!InlineEqHeadroom::calculateResponseCurve(
                preset,
                kSampleRate,
                20.0,
                20000.0,
                8,
                points,
                error) ||
            points.size() != 8)
        {
            std::fprintf(stderr, "flat response-curve test failed: %s\n", error.c_str());
            return 17;
        }

        for (const auto& point : points)
        {
            if (!approximatelyEqual(point.filterDb, 0.0, kToleranceDb) ||
                !approximatelyEqual(point.totalDb, -3.0, kToleranceDb))
            {
                std::fprintf(stderr, "flat response-curve values failed\n");
                return 18;
            }
        }
    }

    {
        auto preset = basePreset();
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            1000.0,
            6.0,
            1.0));

        std::vector<InlineEqHeadroom::ResponsePoint> points;
        std::string error;
        if (!InlineEqHeadroom::calculateResponseCurve(
                preset,
                kSampleRate,
                1000.0,
                2000.0,
                2,
                points,
                error) ||
            points.size() != 2 ||
            !approximatelyEqual(points.front().frequencyHz, 1000.0, 1.0e-6) ||
            !approximatelyEqual(points.front().filterDb, 6.0, 1.0e-5) ||
            !approximatelyEqual(points.front().totalDb, 6.0, 1.0e-5))
        {
            std::fprintf(stderr, "peaking response-curve test failed: %s\n", error.c_str());
            return 19;
        }
    }

    {
        auto preset = basePreset();
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            48000.0,
            3.0,
            1.0));

        std::vector<InlineEqHeadroom::ResponsePoint> points;
        std::string error;
        if (InlineEqHeadroom::calculateResponseCurve(
                preset,
                kSampleRate,
                20.0,
                20000.0,
                16,
                points,
                error))
        {
            std::fprintf(stderr, "response-curve Nyquist rejection unexpectedly passed\n");
            return 21;
        }
    }

    {
        auto preset = basePreset();
        preset.preampDb = -5.8;
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            47.0,
            -9.9,
            0.29));
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::LowShelf,
            105.0,
            5.5,
            0.71));
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::Peaking,
            1000.0,
            6.0,
            1.0));
        preset.filters.push_back(filter(
            InlineEqPreset::FilterType::HighShelf,
            10000.0,
            -4.0,
            0.71));

        for (const long rate :
             InlineEqStreamConfig::kQualificationSampleRatesHz)
        {
            InlineEqHeadroom::AnalysisResult result;
            std::string error;
            if (!InlineEqHeadroom::analyzePreset(
                    preset,
                    static_cast<double>(rate),
                    result,
                    error) ||
                !std::isfinite(result.filterPeakDb) ||
                !std::isfinite(result.modeledHeadroomDb) ||
                !std::isfinite(result.recommendedPreampDb))
            {
                std::fprintf(
                    stderr,
                    "multi-rate headroom analysis failed rate=%ld error=%s\n",
                    rate,
                    error.c_str());
                return 22;
            }

            std::vector<InlineEqHeadroom::ResponsePoint> points;
            if (!InlineEqHeadroom::calculateResponseCurve(
                    preset,
                    static_cast<double>(rate),
                    20.0,
                    20000.0,
                    64,
                    points,
                    error) ||
                points.size() != 64)
            {
                std::fprintf(
                    stderr,
                    "multi-rate response curve failed rate=%ld error=%s\n",
                    rate,
                    error.c_str());
                return 23;
            }

            for (const auto& point :
                 points)
            {
                if (!std::isfinite(point.filterDb) ||
                    !std::isfinite(point.totalDb))
                {
                    std::fprintf(
                        stderr,
                        "multi-rate response curve produced non-finite value rate=%ld\n",
                        rate);
                    return 24;
                }
            }
        }

        std::printf("MULTIRATE_HEADROOM_TESTS=PASS\n");
    }

    std::printf("RESPONSE_CURVE_TESTS=PASS\n");
    std::printf("HEADROOM_TESTS=PASS\n");
    return 0;
}

int runReference(const wchar_t* path)
{
    InlineEqPreset::PresetDefinition preset;
    std::string error;
    if (!InlineEqPreset::loadPresetFile(path, preset, error))
    {
        std::fprintf(stderr, "Preset load failed: %s\n", error.c_str());
        return 30;
    }

    InlineEqHeadroom::AnalysisResult result;
    if (!InlineEqHeadroom::analyzePreset(
            preset,
            kSampleRate,
            result,
            error))
    {
        std::fprintf(stderr, "Headroom analysis failed: %s\n", error.c_str());
        return 31;
    }

    std::cout << std::fixed << std::setprecision(6)
              << "headroom_filterPeakDb=" << result.filterPeakDb << "\n"
              << "headroom_peakHz=" << result.peakFrequencyHz << "\n"
              << "headroom_presetPreampDb=" << result.presetPreampDb << "\n"
              << "headroom_modeledPeakDb=" << result.modeledPeakDb << "\n"
              << "headroom_modeledHeadroomDb=" << result.modeledHeadroomDb << "\n"
              << "headroom_recommendedPreampDb="
              << result.recommendedPreampDb << "\n"
              << "headroom_recommendedHeadroomDb="
              << result.recommendedHeadroomDb << "\n";

    if (!approximatelyEqual(result.filterPeakDb, 5.5, kToleranceDb) ||
        !approximatelyEqual(result.peakFrequencyHz, 0.0, kToleranceHz) ||
        !approximatelyEqual(result.presetPreampDb, -5.8, kToleranceDb) ||
        !approximatelyEqual(result.modeledPeakDb, -0.3, kToleranceDb) ||
        !approximatelyEqual(result.modeledHeadroomDb, 0.3, kToleranceDb) ||
        !approximatelyEqual(result.recommendedPreampDb, -5.8, kToleranceDb) ||
        !approximatelyEqual(result.recommendedHeadroomDb, 0.3, kToleranceDb))
    {
        std::fprintf(stderr, "HEADROOM_REFERENCE_MATCH=FAIL\n");
        return 32;
    }

    std::printf("HEADROOM_REFERENCE_MATCH=PASS\n");
    return 0;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc == 2 && std::wcscmp(argv[1], L"--self-test") == 0)
        return runSelfTest();

    if (argc == 3 && std::wcscmp(argv[2], L"--reference") == 0)
        return runReference(argv[1]);

    std::fwprintf(
        stderr,
        L"Usage:\n"
        L"  InlineEqHeadroomProbe.exe --self-test\n"
        L"  InlineEqHeadroomProbe.exe <preset.json> --reference\n");
    return 2;
}
