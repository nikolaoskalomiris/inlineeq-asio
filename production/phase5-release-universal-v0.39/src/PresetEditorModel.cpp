#include "PresetEditorModel.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
bool sameFilter(
    const InlineEqPreset::FilterDefinition& left,
    const InlineEqPreset::FilterDefinition& right)
{
    return left.type == right.type &&
           left.frequencyHz == right.frequencyHz &&
           left.gainDb == right.gainDb &&
           left.q == right.q;
}

bool samePresetSemantics(
    const InlineEqPreset::PresetDefinition& left,
    const InlineEqPreset::PresetDefinition& right)
{
    if (left.schema != right.schema ||
        left.name != right.name ||
        left.description != right.description ||
        left.channels != right.channels ||
        left.preampDb != right.preampDb ||
        left.filters.size() != right.filters.size())
    {
        return false;
    }

    for (std::size_t i = 0; i < left.filters.size(); ++i)
    {
        if (!sameFilter(left.filters[i], right.filters[i]))
            return false;
    }

    return true;
}

double clampUnit(double value)
{
    return std::clamp(value, 0.0, 1.0);
}

bool validRange(
    const InlineEqPresetEditor::PlotRange& range)
{
    return
        std::isfinite(range.minimumFrequencyHz) &&
        std::isfinite(range.maximumFrequencyHz) &&
        std::isfinite(range.maximumEditableFrequencyHz) &&
        std::isfinite(range.minimumGainDb) &&
        std::isfinite(range.maximumGainDb) &&
        range.minimumFrequencyHz > 0.0 &&
        range.maximumFrequencyHz > range.minimumFrequencyHz &&
        range.maximumEditableFrequencyHz >= range.minimumFrequencyHz &&
        range.maximumEditableFrequencyHz <= range.maximumFrequencyHz &&
        range.maximumGainDb > range.minimumGainDb;
}

struct NumericFieldPolicy
{
    double minimum = 0.0;
    double maximum = 0.0;
    bool minimumExclusive = false;
    int precision = 0;
    const char* rangeError = nullptr;
};

NumericFieldPolicy numericFieldPolicy(
    InlineEqPresetEditor::EditorNumericField field)
{
    using Field =
        InlineEqPresetEditor::EditorNumericField;

    switch (field)
    {
    case Field::FrequencyHz:
        return {
            0.0,
            100000.0,
            true,
            1,
            "filter frequencyHz is outside the accepted schema-1 range"
        };

    case Field::GainDb:
        return {
            -60.0,
            60.0,
            false,
            1,
            "filter gainDb is outside the accepted schema-1 range"
        };

    case Field::Q:
        return {
            0.0,
            100.0,
            true,
            3,
            "filter q is outside the accepted schema-1 range"
        };

    case Field::PreampDb:
        return {
            -120.0,
            24.0,
            false,
            1,
            "preampDb is outside the accepted schema-1 range"
        };
    }

    return {};
}

bool withinNumericPolicy(
    double value,
    const NumericFieldPolicy& policy)
{
    if (!std::isfinite(value))
        return false;

    const bool aboveMinimum =
        policy.minimumExclusive
            ? value > policy.minimum
            : value >= policy.minimum;

    return
        aboveMinimum &&
        value <= policy.maximum;
}
} // namespace

namespace InlineEqPresetEditor
{
int editorNumericPrecision(
    EditorNumericField field)
{
    return
        numericFieldPolicy(
            field).precision;
}

bool normalizeEditorNumericValue(
    EditorNumericField field,
    double input,
    double& normalized,
    std::string& error)
{
    const NumericFieldPolicy policy =
        numericFieldPolicy(
            field);

    if (!withinNumericPolicy(
            input,
            policy))
    {
        error =
            policy.rangeError
                ? policy.rangeError
                : "editor numeric value is invalid";
        return false;
    }

    const double scale =
        std::pow(
            10.0,
            static_cast<double>(
                policy.precision));

    const double rounded =
        std::round(
            input * scale) /
        scale;

    if (!withinNumericPolicy(
            rounded,
            policy))
    {
        error =
            policy.rangeError
                ? policy.rangeError
                : "editor numeric value is invalid after normalization";
        return false;
    }

    normalized =
        rounded == 0.0
            ? 0.0
            : rounded;

    error.clear();
    return true;
}

double frequencyFromNormalizedX(
    double normalizedX,
    const PlotRange& range)
{
    if (!validRange(range))
        return 0.0;

    const double unit = clampUnit(normalizedX);
    const double logMinimum =
        std::log(range.minimumFrequencyHz);
    const double logMaximum =
        std::log(range.maximumFrequencyHz);

    return std::exp(
        logMinimum +
        (logMaximum - logMinimum) * unit);
}

double gainFromNormalizedY(
    double normalizedY,
    const PlotRange& range)
{
    if (!validRange(range))
        return 0.0;

    const double unit = clampUnit(normalizedY);
    return
        range.maximumGainDb -
        unit *
            (range.maximumGainDb -
             range.minimumGainDb);
}

double normalizedXFromFrequency(
    double frequencyHz,
    const PlotRange& range)
{
    if (!validRange(range) ||
        !std::isfinite(frequencyHz) ||
        !(frequencyHz > 0.0))
    {
        return 0.0;
    }

    const double denominator =
        std::log(range.maximumFrequencyHz) -
        std::log(range.minimumFrequencyHz);

    if (!(denominator > 0.0))
        return 0.0;

    return clampUnit(
        (std::log(frequencyHz) -
         std::log(range.minimumFrequencyHz)) /
        denominator);
}

double normalizedYFromGain(
    double gainDb,
    const PlotRange& range)
{
    if (!validRange(range) ||
        !std::isfinite(gainDb))
    {
        return 0.0;
    }

    return clampUnit(
        (range.maximumGainDb - gainDb) /
        (range.maximumGainDb -
         range.minimumGainDb));
}

bool Model::load(
    const InlineEqPreset::PresetDefinition& preset,
    std::string& error)
{
    if (!InlineEqPreset::validatePresetDefinition(
            preset,
            error))
    {
        return false;
    }

    if (preset.filters.size() >
        InlineEqFilterCapacity::kMaxFilterCount)
    {
        error = "preset exceeds the InlineEQ filter capacity";
        return false;
    }

    baseline_ = preset;
    working_ = preset;
    loaded_ = true;
    dirty_ = false;
    selectedFilter_ = 0;
    error.clear();
    return true;
}

bool Model::loaded() const
{
    return loaded_;
}

bool Model::dirty() const
{
    return dirty_;
}

const InlineEqPreset::PresetDefinition&
Model::baseline() const
{
    return baseline_;
}

const InlineEqPreset::PresetDefinition&
Model::working() const
{
    return working_;
}

std::size_t Model::selectedFilter() const
{
    return selectedFilter_;
}

bool Model::selectFilter(std::size_t index)
{
    if (!loaded_ ||
        index >= working_.filters.size())
    {
        return false;
    }

    selectedFilter_ = index;
    return true;
}

bool Model::updateSelectedFilter(
    const InlineEqPreset::FilterDefinition& filter,
    std::string& error)
{
    if (!loaded_ ||
        selectedFilter_ >= working_.filters.size())
    {
        error = "no filter is selected";
        return false;
    }

    auto candidate = working_;
    candidate.filters[selectedFilter_] = filter;

    if (!InlineEqPreset::validatePresetDefinition(
            candidate,
            error))
    {
        return false;
    }

    working_ = std::move(candidate);
    refreshDirtyState();
    error.clear();
    return true;
}

bool Model::addFilter(
    std::string& error)
{
    if (!loaded_)
    {
        error = "no preset is loaded";
        return false;
    }

    if (working_.filters.size() >=
        InlineEqFilterCapacity::kMaxFilterCount)
    {
        error = "preset has reached the InlineEQ filter capacity";
        return false;
    }

    auto candidate = working_;

    InlineEqPreset::FilterDefinition filter;
    filter.type =
        InlineEqPreset::FilterType::Peaking;
    filter.frequencyHz = 1000.0;
    filter.gainDb = 0.0;
    filter.q = 1.0;

    candidate.filters.push_back(
        filter);

    if (!InlineEqPreset::validatePresetDefinition(
            candidate,
            error))
    {
        return false;
    }

    working_ =
        std::move(candidate);
    selectedFilter_ =
        working_.filters.size() - 1u;
    refreshDirtyState();
    error.clear();
    return true;
}

bool Model::removeSelectedFilter(
    std::string& error)
{
    if (!loaded_ ||
        selectedFilter_ >=
            working_.filters.size())
    {
        error = "no filter is selected";
        return false;
    }

    auto candidate = working_;

    candidate.filters.erase(
        candidate.filters.begin() +
        static_cast<std::ptrdiff_t>(
            selectedFilter_));

    if (!InlineEqPreset::validatePresetDefinition(
            candidate,
            error))
    {
        return false;
    }

    working_ =
        std::move(candidate);

    if (working_.filters.empty())
    {
        selectedFilter_ = 0;
    }
    else if (selectedFilter_ >=
             working_.filters.size())
    {
        selectedFilter_ =
            working_.filters.size() - 1u;
    }

    refreshDirtyState();
    error.clear();
    return true;
}

bool Model::setPreampDb(
    double preampDb,
    std::string& error)
{
    if (!loaded_)
    {
        error = "no preset is loaded";
        return false;
    }

    auto candidate = working_;
    candidate.preampDb = preampDb;

    if (!InlineEqPreset::validatePresetDefinition(
            candidate,
            error))
    {
        return false;
    }

    working_ = std::move(candidate);
    refreshDirtyState();
    error.clear();
    return true;
}

bool Model::dragSelectedFilter(
    double normalizedX,
    double normalizedY,
    const PlotRange& range,
    std::string& error)
{
    if (!loaded_ ||
        selectedFilter_ >= working_.filters.size())
    {
        error = "no filter is selected";
        return false;
    }

    if (!validRange(range))
    {
        error = "plot range is invalid";
        return false;
    }

    auto filter =
        working_.filters[selectedFilter_];

    filter.frequencyHz =
        std::clamp(
            std::round(
                frequencyFromNormalizedX(
                    normalizedX,
                    range)),
            range.minimumFrequencyHz,
            range.maximumEditableFrequencyHz);

    filter.gainDb =
        std::round(
            std::clamp(
                gainFromNormalizedY(
                    normalizedY,
                    range),
                range.minimumGainDb,
                range.maximumGainDb) *
            10.0) /
        10.0;

    return updateSelectedFilter(
        filter,
        error);
}

bool Model::adjustSelectedFilterQ(
    int wheelSteps,
    std::string& error)
{
    if (!loaded_ ||
        selectedFilter_ >= working_.filters.size())
    {
        error = "no filter is selected";
        return false;
    }

    if (wheelSteps == 0)
    {
        error.clear();
        return true;
    }

    auto filter =
        working_.filters[selectedFilter_];

    constexpr double kWheelRatio = 1.05;
    constexpr double kMinimumCanonicalQ = 0.001;
    constexpr double kMaximumQ = 100.0;

    while (wheelSteps != 0)
    {
        const double candidate =
            wheelSteps > 0
                ? filter.q * kWheelRatio
                : filter.q / kWheelRatio;

        const double clamped =
            std::clamp(
                candidate,
                kMinimumCanonicalQ,
                kMaximumQ);

        double normalized = 0.0;

        if (!normalizeEditorNumericValue(
                EditorNumericField::Q,
                clamped,
                normalized,
                error))
        {
            return false;
        }

        if (wheelSteps > 0 &&
            normalized <= filter.q &&
            filter.q < kMaximumQ)
        {
            const double incremented =
                filter.q +
                0.001;

            const double nudged =
                incremented < kMaximumQ
                    ? incremented
                    : kMaximumQ;

            if (!normalizeEditorNumericValue(
                    EditorNumericField::Q,
                    nudged,
                    normalized,
                    error))
            {
                return false;
            }
        }

        filter.q =
            normalized;

        wheelSteps +=
            wheelSteps > 0
                ? -1
                : 1;
    }

    return updateSelectedFilter(
        filter,
        error);
}

bool Model::resetSelectedFilterGain(
    std::string& error)
{
    if (!loaded_ ||
        selectedFilter_ >= working_.filters.size())
    {
        error = "no filter is selected";
        return false;
    }

    const auto& current =
        working_.filters[selectedFilter_];

    if (current.gainDb == 0.0)
    {
        error.clear();
        return true;
    }

    auto filter =
        current;

    filter.gainDb = 0.0;

    return updateSelectedFilter(
        filter,
        error);
}

bool Model::resetToBaseline()
{
    if (!loaded_)
        return false;

    working_ = baseline_;
    dirty_ = false;

    if (working_.filters.empty())
        selectedFilter_ = 0;
    else if (selectedFilter_ >= working_.filters.size())
        selectedFilter_ = working_.filters.size() - 1;

    return true;
}

void Model::refreshDirtyState()
{
    dirty_ =
        !samePresetSemantics(
            baseline_,
            working_);

    if (dirty_)
    {
        working_.sourcePath.clear();
        working_.sourceFnv1a64 = 0;
    }
    else
    {
        working_.sourcePath =
            baseline_.sourcePath;
        working_.sourceFnv1a64 =
            baseline_.sourceFnv1a64;
    }
}
} // namespace InlineEqPresetEditor
