#include "PresetLoader.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <iomanip>
#include <iostream>

namespace
{
struct ExpectedFilter
{
    InlineEqPreset::FilterType type;
    double frequencyHz;
    double gainDb;
    double q;
};

constexpr std::array<ExpectedFilter, 10> kExpected{{
    {InlineEqPreset::FilterType::Peaking,   47.0,    -9.9, 0.29},
    {InlineEqPreset::FilterType::LowShelf, 105.0,     5.5, 0.71},
    {InlineEqPreset::FilterType::Peaking,  207.0,     7.0, 1.50},
    {InlineEqPreset::FilterType::Peaking,  970.0,    -0.7, 2.00},
    {InlineEqPreset::FilterType::Peaking, 2600.0,    -2.6, 1.70},
    {InlineEqPreset::FilterType::HighShelf,3000.0,    1.0, 0.35},
    {InlineEqPreset::FilterType::Peaking, 3650.0,     5.0, 1.50},
    {InlineEqPreset::FilterType::Peaking, 6000.0,    -4.5, 1.40},
    {InlineEqPreset::FilterType::Peaking,10000.0,    -6.0, 1.70},
    {InlineEqPreset::FilterType::HighShelf,10000.0,  -4.0, 0.71}
}};

bool same(double a, double b)
{
    return std::fabs(a - b) <= 1e-12;
}

bool matchesReference(const InlineEqPreset::PresetDefinition& preset)
{
    if (preset.schema != InlineEqPreset::kSchemaVersion ||
        preset.channels[0] != 0 || preset.channels[1] != 1 ||
        preset.filters.size() != kExpected.size() ||
        !same(preset.preampDb, -5.8))
    {
        return false;
    }

    for (std::size_t i = 0; i < kExpected.size(); ++i)
    {
        const auto& actual = preset.filters[i];
        const auto& expected = kExpected[i];

        if (actual.type != expected.type ||
            !same(actual.frequencyHz, expected.frequencyHz) ||
            !same(actual.gainDb, expected.gainDb) ||
            !same(actual.q, expected.q))
        {
            return false;
        }
    }

    return true;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2 || argc > 3)
    {
        std::fwprintf(
            stderr,
            L"Usage: InlineEqPresetProbe.exe <preset.json> [--reference]\n");
        return 2;
    }

    InlineEqPreset::PresetDefinition preset;
    std::string error;
    if (!InlineEqPreset::loadPresetFile(argv[1], preset, error))
    {
        std::fprintf(stderr, "Preset validation failed: %s\n", error.c_str());
        return 3;
    }

    std::cout << "schema=" << preset.schema << "\n";
    std::cout << "name=" << preset.name << "\n";
    std::cout << std::fixed << std::setprecision(6)
              << "preampDb=" << preset.preampDb << "\n";
    std::cout << "channels=" << preset.channels[0]
              << "," << preset.channels[1] << "\n";
    std::cout << "filters=" << preset.filters.size() << "\n";
    std::cout << "sourceFnv1a64="
              << std::uppercase << std::hex
              << std::setw(16) << std::setfill('0')
              << preset.sourceFnv1a64
              << std::dec << "\n";

    for (std::size_t i = 0; i < preset.filters.size(); ++i)
    {
        const auto& filter = preset.filters[i];
        std::cout << "filter[" << i << "]="
                  << InlineEqPreset::filterTypeName(filter.type)
                  << "," << std::fixed << std::setprecision(6)
                  << filter.frequencyHz
                  << "," << filter.gainDb
                  << "," << filter.q
                  << "\n";
    }

    if (argc == 3)
    {
        if (std::wcscmp(argv[2], L"--reference") != 0)
        {
            std::fwprintf(stderr, L"Unknown option: %ls\n", argv[2]);
            return 2;
        }

        if (!matchesReference(preset))
        {
            std::fprintf(stderr, "REFERENCE_MATCH=FAIL\n");
            return 4;
        }

        std::printf("REFERENCE_MATCH=PASS\n");
    }

    return 0;
}
