#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "PresetLoader.h"

namespace InlineEqHeadroom
{
constexpr double kRecommendedSafetyMarginDb = 0.3;
constexpr double kRecommendedPreampStepDb = 0.1;

// The analysis is a steady-state digital magnitude-response model of the
// prepared EQ cascade. It does not reconstruct the continuous-time waveform,
// oversample the signal, or estimate intersample/true peaks.
enum class ClaimScope : std::uint32_t
{
    SteadyStateDigitalMagnitudeResponse = 0
};

constexpr ClaimScope kClaimScope =
    ClaimScope::SteadyStateDigitalMagnitudeResponse;
constexpr bool kProvidesTruePeakGuarantee = false;
constexpr bool kProvidesIntersamplePeakGuarantee = false;

struct ResponsePoint
{
    double frequencyHz = 0.0;
    double filterDb = 0.0;
    double totalDb = 0.0;
};

struct AnalysisResult
{
    // Maximum steady-state magnitude response of the EQ filter cascade, before
    // preset preamp. This is a digital sample-domain frequency-response value.
    double filterPeakDb = 0.0;
    double peakFrequencyHz = 0.0;

    // Preset preamp plus filterPeakDb. modeledHeadroomDb is its sign-inverted
    // digital sample-domain margin relative to 0 dBFS.
    double presetPreampDb = 0.0;
    double modeledPeakDb = 0.0;
    double modeledHeadroomDb = 0.0;

    // Recommended preamp is derived from filterPeakDb plus
    // kRecommendedSafetyMarginDb and rounded outward in
    // kRecommendedPreampStepDb increments. The resulting margin is not a
    // true-peak or intersample-peak guarantee.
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
