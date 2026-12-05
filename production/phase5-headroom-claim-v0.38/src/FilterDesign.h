#pragma once

#include <cstdint>

#include "PresetLoader.h"

namespace InlineEqFilterDesign
{
// v0.37 names the already-accepted Equalizer-APO-compatible Q-based RBJ/BLT
// design explicitly. Additional algorithms must use distinct enum values and
// must never replace this mode silently.
enum class Mode : std::uint32_t
{
    EqualizerApoRbjQ = 0
};

constexpr Mode kCompatibilityMode =
    Mode::EqualizerApoRbjQ;

struct Coefficients
{
    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a1 = 0.0;
    double a2 = 0.0;
};

const char* modeName(Mode mode) noexcept;

// Designs PK/LSC/HSC using the Q-form equations matched to the pinned
// Equalizer APO BiQuad.cpp implementation. This function performs no
// allocation and is called only from non-realtime coefficient preparation.
bool design(
    const InlineEqPreset::FilterDefinition& filter,
    double sampleRate,
    Mode mode,
    Coefficients& result) noexcept;

// Single-biquad digital response. Used by deterministic compatibility/cramping
// probes; runtime processing still uses the prepared coefficient structure.
bool responseDbAt(
    const Coefficients& coefficients,
    double sampleRate,
    double frequencyHz,
    double& db) noexcept;

// Audit metric for the Q-form RBJ alpha term relative to its low-frequency
// small-angle approximation: sin(omega0)/omega0. It approaches 1 far below
// Nyquist and 0 as the center approaches Nyquist.
bool rbjQAlphaWarpRatio(
    double frequencyHz,
    double sampleRate,
    double& ratio) noexcept;

} // namespace InlineEqFilterDesign
