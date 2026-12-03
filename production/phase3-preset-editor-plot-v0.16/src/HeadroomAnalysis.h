#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "PresetLoader.h"

namespace InlineEqHeadroom
{
constexpr double kRecommendedSafetyMarginDb = 0.3;
constexpr double kRecommendedPreampStepDb = 0.1;

struct ResponsePoint
{
    double frequencyHz = 0.0;
    double filterDb = 0.0;
    double totalDb = 0.0;
};

struct AnalysisResult
{
    double filterPeakDb = 0.0;
    double peakFrequencyHz = 0.0;
    double presetPreampDb = 0.0;
    double modeledPeakDb = 0.0;
    double modeledHeadroomDb = 0.0;
    double recommendedPreampDb = 0.0;
    double recommendedHeadroomDb = 0.0;
};

bool calculateResponseCurve(
    const InlineEqPreset::PresetDefinition& preset,
    double sampleRate,
    double minimumFrequencyHz,
    double maximumFrequencyHz,
    std::size_t pointCount,
    std::vector<ResponsePoint>& points,
    std::string& error);

bool analyzePreset(
    const InlineEqPreset::PresetDefinition& preset,
    double sampleRate,
    AnalysisResult& result,
    std::string& error);
} // namespace InlineEqHeadroom
