#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <windows.h>

namespace InlineEqPreset
{
constexpr int kSchemaVersion = 1;

enum class FilterType
{
    Peaking,
    LowShelf,
    HighShelf
};

struct FilterDefinition
{
    FilterType type = FilterType::Peaking;
    double frequencyHz = 0.0;
    double gainDb = 0.0;
    double q = 1.0;
};

struct PresetDefinition
{
    int schema = 0;
    std::string name;
    std::string description;
    std::array<long, 2> channels{0, 1};
    double preampDb = 0.0;
    std::vector<FilterDefinition> filters;
    std::wstring sourcePath;
    std::uint64_t sourceFnv1a64 = 0;
};

const char* filterTypeName(FilterType type);

bool validatePresetDefinition(
    const PresetDefinition& preset,
    std::string& error);

bool serializePresetJson(
    const PresetDefinition& preset,
    std::string& json,
    std::string& error);

bool savePresetFile(
    const std::wstring& path,
    const PresetDefinition& preset,
    std::string& error);

bool loadPresetFile(
    const std::wstring& path,
    PresetDefinition& preset,
    std::string& error);

bool loadPresetNextToModule(
    HMODULE module,
    const wchar_t* relativePath,
    PresetDefinition& preset,
    std::string& error);
} // namespace InlineEqPreset
