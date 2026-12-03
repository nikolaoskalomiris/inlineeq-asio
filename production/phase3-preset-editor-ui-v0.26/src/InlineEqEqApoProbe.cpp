#include "EqApoText.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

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
    {InlineEqPreset::FilterType::Peaking,    47.0,   -9.9, 0.29},
    {InlineEqPreset::FilterType::LowShelf,  105.0,    5.5, 0.71},
    {InlineEqPreset::FilterType::Peaking,   207.0,    7.0, 1.50},
    {InlineEqPreset::FilterType::Peaking,   970.0,   -0.7, 2.00},
    {InlineEqPreset::FilterType::Peaking,  2600.0,   -2.6, 1.70},
    {InlineEqPreset::FilterType::HighShelf,3000.0,    1.0, 0.35},
    {InlineEqPreset::FilterType::Peaking,  3650.0,    5.0, 1.50},
    {InlineEqPreset::FilterType::Peaking,  6000.0,   -4.5, 1.40},
    {InlineEqPreset::FilterType::Peaking, 10000.0,   -6.0, 1.70},
    {InlineEqPreset::FilterType::HighShelf,10000.0,  -4.0, 0.71}
}};

bool same(double a, double b)
{
    return std::fabs(a - b) <= 1e-12;
}

bool sameTransfer(
    const InlineEqPreset::PresetDefinition& a,
    const InlineEqPreset::PresetDefinition& b)
{
    if (a.preampDb != b.preampDb ||
        a.filters.size() != b.filters.size())
    {
        return false;
    }

    for (std::size_t i = 0; i < a.filters.size(); ++i)
    {
        const auto& left = a.filters[i];
        const auto& right = b.filters[i];

        if (left.type != right.type ||
            left.frequencyHz != right.frequencyHz ||
            left.gainDb != right.gainDb ||
            left.q != right.q)
        {
            return false;
        }
    }

    return true;
}

bool matchesReference(const InlineEqPreset::PresetDefinition& preset)
{
    if (!same(preset.preampDb, -5.8) ||
        preset.filters.size() != kExpected.size())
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

InlineEqEqApo::ImportContext testContext()
{
    InlineEqEqApo::ImportContext context;
    context.name = "Equalizer APO import";
    context.description = "Offline Equalizer APO text test";
    context.channels = {0, 1};
    return context;
}

bool readFile(const wchar_t* path, std::string& text)
{
    std::ifstream input(
        std::filesystem::path(path),
        std::ios::binary);

    if (!input)
        return false;

    text.assign(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>());
    return input.good() || input.eof();
}

int runSelfTest()
{
    const InlineEqEqApo::ImportContext context = testContext();

    const std::string valid =
        "  # comment\r\n"
        "Preamp: -3 dB\r\n"
        "Filter: ON PK Fc 1000 Hz Gain +2.5 dB Q 1\r\n"
        "Filter  99: ON HSC Fc 8000 Hz Gain -1.5 dB Q 0.7\r\n";

    InlineEqPreset::PresetDefinition imported;
    std::string error;
    if (!InlineEqEqApo::importText(valid, context, imported, error))
    {
        std::fprintf(stderr, "valid import failed: %s\n", error.c_str());
        return 10;
    }

    if (!same(imported.preampDb, -3.0) ||
        imported.filters.size() != 2 ||
        imported.filters[0].type != InlineEqPreset::FilterType::Peaking ||
        imported.filters[1].type != InlineEqPreset::FilterType::HighShelf ||
        !same(imported.filters[0].frequencyHz, 1000.0) ||
        !same(imported.filters[0].gainDb, 2.5) ||
        !same(imported.filters[0].q, 1.0) ||
        !same(imported.filters[1].frequencyHz, 8000.0) ||
        !same(imported.filters[1].gainDb, -1.5) ||
        !same(imported.filters[1].q, 0.7))
    {
        std::fprintf(stderr, "valid import semantic mismatch\n");
        return 11;
    }

    std::string exported;
    if (!InlineEqEqApo::exportText(imported, exported, error))
    {
        std::fprintf(stderr, "export failed: %s\n", error.c_str());
        return 12;
    }

    const std::string expectedExport =
        "Preamp: -3 dB\n"
        "Filter 1: ON PK Fc 1000 Hz Gain 2.5 dB Q 1\n"
        "Filter 2: ON HSC Fc 8000 Hz Gain -1.5 dB Q 0.7\n";

    if (exported != expectedExport)
    {
        std::fprintf(stderr, "canonical export mismatch\n");
        std::fprintf(stderr, "actual:\n%s", exported.c_str());
        return 13;
    }

    InlineEqPreset::PresetDefinition roundTrip;
    if (!InlineEqEqApo::importText(exported, context, roundTrip, error) ||
        !sameTransfer(imported, roundTrip))
    {
        std::fprintf(stderr, "round-trip mismatch: %s\n", error.c_str());
        return 14;
    }

    const std::string noPreamp =
        "# no Preamp means 0 dB\n"
        "Filter: ON LSC Fc 120 Hz Gain 4 dB Q 0.71\n";

    InlineEqPreset::PresetDefinition defaultPreamp;
    if (!InlineEqEqApo::importText(
            noPreamp, context, defaultPreamp, error) ||
        defaultPreamp.preampDb != 0.0 ||
        defaultPreamp.filters.size() != 1)
    {
        std::fprintf(stderr, "default preamp test failed: %s\n", error.c_str());
        return 15;
    }

    const std::vector<std::string> invalid{
        "Channel: L R\n",
        "Filter: OFF PK Fc 1000 Hz Gain 1 dB Q 1\n",
        "Filter: ON PEQ Fc 1000 Hz Gain 1 dB Q 1\n",
        "Filter: ON PK Fc 1000 Hz Gain 1 dB BW Oct 1\n",
        "Preamp: -1 dB\nPreamp: -2 dB\n",
        "Filter: ON LSC 6 dB Fc 100 Hz Gain 3 dB\n"
    };

    for (std::size_t i = 0; i < invalid.size(); ++i)
    {
        InlineEqPreset::PresetDefinition rejected;
        error.clear();
        if (InlineEqEqApo::importText(
                invalid[i], context, rejected, error))
        {
            std::fprintf(
                stderr,
                "invalid case %zu was unexpectedly accepted\n",
                i);
            return 20 + static_cast<int>(i);
        }
    }

    std::printf("EQAPO_TEXT_TESTS=PASS\n");
    return 0;
}

int runReference(const wchar_t* path)
{
    std::string text;
    if (!readFile(path, text))
    {
        std::fwprintf(stderr, L"Could not read reference file: %ls\n", path);
        return 30;
    }

    InlineEqEqApo::ImportContext context;
    context.name = "DT770 Pro Limited Edition - Oratory1990";
    context.description = "Equalizer APO reference import";
    context.channels = {0, 1};

    InlineEqPreset::PresetDefinition imported;
    std::string error;
    if (!InlineEqEqApo::importText(text, context, imported, error))
    {
        std::fprintf(stderr, "Reference import failed: %s\n", error.c_str());
        return 31;
    }

    std::cout << std::fixed << std::setprecision(6)
              << "eqapo_preampDb=" << imported.preampDb << "\n"
              << "eqapo_filters=" << imported.filters.size() << "\n";

    if (!matchesReference(imported))
    {
        std::fprintf(stderr, "EQAPO_REFERENCE_MATCH=FAIL\n");
        return 32;
    }

    std::string exported;
    if (!InlineEqEqApo::exportText(imported, exported, error))
    {
        std::fprintf(stderr, "Reference export failed: %s\n", error.c_str());
        return 33;
    }

    InlineEqPreset::PresetDefinition roundTrip;
    if (!InlineEqEqApo::importText(
            exported, context, roundTrip, error) ||
        !sameTransfer(imported, roundTrip))
    {
        std::fprintf(stderr, "Reference round-trip failed: %s\n", error.c_str());
        return 34;
    }

    std::printf("EQAPO_REFERENCE_MATCH=PASS\n");
    std::printf("EQAPO_ROUNDTRIP=PASS\n");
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
        L"  InlineEqEqApoProbe.exe --self-test\n"
        L"  InlineEqEqApoProbe.exe <eqapo.txt> --reference\n");
    return 2;
}
