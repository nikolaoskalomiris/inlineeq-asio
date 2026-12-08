#pragma once

#include <cstddef>
#include <string>

#include "PresetLoader.h"
#include "FilterCapacity.h"

namespace InlineEqPresetEditor
{
struct PlotRange
{
    double minimumFrequencyHz = 20.0;
    double maximumFrequencyHz = 20000.0;
    double maximumEditableFrequencyHz = 20000.0;
    double minimumGainDb = -18.0;
    double maximumGainDb = 18.0;
};

enum class EditorNumericField
{
    FrequencyHz,
    GainDb,
    Q,
    PreampDb
};

int editorNumericPrecision(
    EditorNumericField field);

bool normalizeEditorNumericValue(
    EditorNumericField field,
    double input,
    double& normalized,
    std::string& error);

class Model
{
public:
    bool load(
        const InlineEqPreset::PresetDefinition& preset,
        std::string& error);

    bool loaded() const;
    bool dirty() const;

    const InlineEqPreset::PresetDefinition& baseline() const;
    const InlineEqPreset::PresetDefinition& working() const;

    std::size_t selectedFilter() const;
    bool selectFilter(std::size_t index);

    bool updateSelectedFilter(
        const InlineEqPreset::FilterDefinition& filter,
        std::string& error);

    bool addFilter(
        std::string& error);

    bool removeSelectedFilter(
        std::string& error);

    bool setPreampDb(
        double preampDb,
        std::string& error);

    bool dragSelectedFilter(
        double normalizedX,
        double normalizedY,
        const PlotRange& range,
        std::string& error);

    bool adjustSelectedFilterQ(
        int wheelSteps,
        std::string& error);

    bool resetSelectedFilterGain(
        std::string& error);

    bool resetToBaseline();

private:
    void refreshDirtyState();

    InlineEqPreset::PresetDefinition baseline_;
    InlineEqPreset::PresetDefinition working_;
    bool loaded_ = false;
    bool dirty_ = false;
    std::size_t selectedFilter_ = 0;
};

double frequencyFromNormalizedX(
    double normalizedX,
    const PlotRange& range);

double gainFromNormalizedY(
    double normalizedY,
    const PlotRange& range);

double normalizedXFromFrequency(
    double frequencyHz,
    const PlotRange& range);

double normalizedYFromGain(
    double gainDb,
    const PlotRange& range);
} // namespace InlineEqPresetEditor
