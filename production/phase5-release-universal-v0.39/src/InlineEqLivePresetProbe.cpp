#include "LivePresetValidation.h"
#include "FilterCapacity.h"

#include <array>
#include <cstdio>
#include <initializer_list>

namespace
{
InlineEqPreset::FilterDefinition makeFilter(double frequencyHz)
{
    InlineEqPreset::FilterDefinition filter;
    filter.type = InlineEqPreset::FilterType::Peaking;
    filter.frequencyHz = frequencyHz;
    filter.gainDb = 0.0;
    filter.q = 1.0;
    return filter;
}

InlineEqPreset::PresetDefinition makePreset(
    std::size_t filterCount,
    const std::array<long, 2>& channels)
{
    InlineEqPreset::PresetDefinition preset;
    preset.schema = InlineEqPreset::kSchemaVersion;
    preset.name = "Live preset validation";
    preset.description = "Synthetic live preset validation fixture";
    preset.channels = channels;
    preset.preampDb = -1.0;

    for (std::size_t i = 0; i < filterCount; ++i)
        preset.filters.push_back(makeFilter(100.0 + 100.0 * i));

    return preset;
}

bool expect(
    const InlineEqPreset::PresetDefinition& preset,
    double sampleRate,
    const std::array<long, 2>& channels,
    std::size_t maximumFilterCount,
    bool expected)
{
    std::string error;
    const bool actual =
        InlineEqLivePreset::validateLivePresetForCurrentStream(
            preset,
            sampleRate,
            channels,
            maximumFilterCount,
            error);

    if (actual != expected)
    {
        std::fprintf(
            stderr,
            "live preset validation mismatch expected=%d actual=%d error=%s\n",
            expected ? 1 : 0,
            actual ? 1 : 0,
            error.c_str());
        return false;
    }

    return true;
}
} // namespace

int main()
{
    const std::array<long, 2> activeChannels{0, 1};
    constexpr std::size_t capacity =
        InlineEqFilterCapacity::kMaxFilterCount;

    if (capacity != 64u)
        return 9;

    for (const std::size_t count : {
             std::size_t{0},
             std::size_t{1},
             std::size_t{10},
             capacity})
    {
        if (!expect(
                makePreset(count, activeChannels),
                96000.0,
                activeChannels,
                capacity,
                true))
        {
            return 10;
        }
    }

    if (!expect(
            makePreset(capacity + 1u, activeChannels),
            96000.0,
            activeChannels,
            capacity,
            false))
    {
        return 11;
    }

    if (!expect(
            makePreset(10, {1, 0}),
            96000.0,
            activeChannels,
            capacity,
            false))
    {
        return 12;
    }

    auto nyquistPreset = makePreset(10, activeChannels);
    nyquistPreset.filters[0].frequencyHz = 48000.0;

    if (!expect(
            nyquistPreset,
            96000.0,
            activeChannels,
            capacity,
            false))
    {
        return 13;
    }

    if (!expect(
            makePreset(10, activeChannels),
            0.0,
            activeChannels,
            capacity,
            false))
    {
        return 14;
    }

    std::printf("UNIVERSAL_FILTER_CAPACITY=%zu\n", capacity);
    std::printf("UNIVERSAL_ZERO_FILTER_PRESET=PASS\n");
    std::printf("UNIVERSAL_VARIABLE_FILTER_COUNT=PASS\n");
    std::printf("LIVE_PRESET_VALIDATION_TESTS=PASS\n");
    return 0;
}
