#include "LivePresetValidation.h"

#include <cmath>

namespace InlineEqLivePreset
{
bool validateLivePresetForCurrentStream(
    const InlineEqPreset::PresetDefinition& candidate,
    double sampleRate,
    const std::array<long, 2>& activeChannels,
    std::size_t expectedFilterCount,
    std::string& error)
{
    if (!std::isfinite(sampleRate) || !(sampleRate > 0.0))
    {
        error = "live preset requires a positive finite active sample rate";
        return false;
    }

    if (!InlineEqPreset::validatePresetDefinition(candidate, error))
        return false;

    if (candidate.channels != activeChannels)
    {
        error =
            "live preset cannot change the active ordered output-channel pair";
        return false;
    }

    if (candidate.filters.size() != expectedFilterCount)
    {
        error =
            "live preset filter count is unsupported by the active runtime";
        return false;
    }

    const double nyquist = sampleRate * 0.5;
    for (std::size_t i = 0; i < candidate.filters.size(); ++i)
    {
        const double frequencyHz = candidate.filters[i].frequencyHz;
        if (!(frequencyHz > 0.0) || !(frequencyHz < nyquist))
        {
            error =
                "live preset filter frequency is outside active runtime Nyquist";
            return false;
        }
    }

    error.clear();
    return true;
}
} // namespace InlineEqLivePreset
