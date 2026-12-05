#pragma once

#include <array>
#include <cstddef>
#include <string>

#include "PresetLoader.h"

namespace InlineEqLivePreset
{
bool validateLivePresetForCurrentStream(
    const InlineEqPreset::PresetDefinition& candidate,
    double sampleRate,
    const std::array<long, 2>& activeChannels,
    std::size_t expectedFilterCount,
    std::string& error);
} // namespace InlineEqLivePreset
