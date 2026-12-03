#pragma once

#include <array>
#include <string>
#include <string_view>

#include "PresetLoader.h"

namespace InlineEqEqApo
{
struct ImportContext
{
    std::string name;
    std::string description;
    std::array<long, 2> channels{0, 1};
};

bool importText(
    std::string_view text,
    const ImportContext& context,
    InlineEqPreset::PresetDefinition& preset,
    std::string& error);

bool exportText(
    const InlineEqPreset::PresetDefinition& preset,
    std::string& text,
    std::string& error);
} // namespace InlineEqEqApo
