#pragma once

#include <string>

#include "PresetLoader.h"

namespace InlineEqHeadroom
{
constexpr double kRecommendedSafetyMarginDb = 0.3;
constexpr double kRecommendedPreampStepDb = 0.1;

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

bool analyzePreset(
    const InlineEqPreset::PresetDefinition& preset,
    double sampleRate,
    AnalysisResult& result,
    std::string& error);
} // namespace InlineEqHeadroom
