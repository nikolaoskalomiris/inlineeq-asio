#pragma once

#include <string>

#include "PresetLoader.h"

namespace InlineEqPresetPersistence
{
enum class LoadResult
{
    Loaded,
    NotFound,
    Invalid
};

bool currentPresetPath(
    std::wstring& path,
    std::string& error);

LoadResult loadCurrentPreset(
    InlineEqPreset::PresetDefinition& preset,
    std::wstring& path,
    std::string& error);

bool saveCurrentPreset(
    const InlineEqPreset::PresetDefinition& preset,
    std::wstring& path,
    std::string& error);
} // namespace InlineEqPresetPersistence
