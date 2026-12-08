#include "PresetEditorModel.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace
{
bool approximatelyEqual(
    double actual,
    double expected,
    double tolerance = 1.0e-9)
{
    return std::fabs(actual - expected) <= tolerance;
}

InlineEqPreset::PresetDefinition makePreset()
{
    InlineEqPreset::PresetDefinition preset;
    preset.schema = InlineEqPreset::kSchemaVersion;
    preset.name = "Editor test";
    preset.description = "Preset editor model test";
    preset.channels = {0, 1};
    preset.preampDb = -3.0;
    preset.sourcePath = L"C:\\test\\preset.json";
    preset.sourceFnv1a64 = 0x1234ull;

    InlineEqPreset::FilterDefinition filter;
    filter.type = InlineEqPreset::FilterType::Peaking;
    filter.frequencyHz = 1000.0;
    filter.gainDb = 3.0;
    filter.q = 1.25;
    preset.filters.push_back(filter);

    return preset;
}
} // namespace

int main()
{
    using namespace InlineEqPresetEditor;

    Model model;
    std::string error;
    const auto preset = makePreset();

    if (!model.load(preset, error) ||
        !model.loaded() ||
        model.dirty())
    {
        std::fprintf(stderr, "load/clean baseline failed: %s\n", error.c_str());
        return 1;
    }

    if (!model.selectFilter(0) ||
        model.dirty())
    {
        std::fprintf(stderr, "selection dirtied model\n");
        return 2;
    }

    auto edited = model.working().filters[0];
    edited.gainDb = 4.0;

    if (!model.updateSelectedFilter(edited, error) ||
        !model.dirty() ||
        !model.working().sourcePath.empty() ||
        model.working().sourceFnv1a64 != 0)
    {
        std::fprintf(stderr, "filter edit/identity invalidation failed: %s\n", error.c_str());
        return 3;
    }

    edited.gainDb = 3.0;
    if (!model.updateSelectedFilter(edited, error) ||
        model.dirty() ||
        model.working().sourcePath != preset.sourcePath ||
        model.working().sourceFnv1a64 != preset.sourceFnv1a64)
    {
        std::fprintf(stderr, "semantic restoration failed: %s\n", error.c_str());
        return 4;
    }

    PlotRange range;
    range.minimumFrequencyHz = 20.0;
    range.maximumFrequencyHz = 20000.0;
    range.maximumEditableFrequencyHz = 20000.0;
    range.minimumGainDb = -18.0;
    range.maximumGainDb = 18.0;

    if (!model.dragSelectedFilter(
            0.5,
            0.5,
            range,
            error))
    {
        std::fprintf(stderr, "drag failed: %s\n", error.c_str());
        return 5;
    }

    const auto& dragged = model.working().filters[0];

    if (dragged.type != InlineEqPreset::FilterType::Peaking ||
        !approximatelyEqual(dragged.frequencyHz, 632.0) ||
        !approximatelyEqual(dragged.gainDb, 0.0) ||
        !approximatelyEqual(dragged.q, 1.25) ||
        !model.dirty())
    {
        std::fprintf(
            stderr,
            "drag mapping/preservation failed: f=%.6f gain=%.6f q=%.6f\n",
            dragged.frequencyHz,
            dragged.gainDb,
            dragged.q);
        return 6;
    }

    if (!approximatelyEqual(
            frequencyFromNormalizedX(0.0, range),
            20.0) ||
        !approximatelyEqual(
            frequencyFromNormalizedX(1.0, range),
            20000.0) ||
        !approximatelyEqual(
            gainFromNormalizedY(0.0, range),
            18.0) ||
        !approximatelyEqual(
            gainFromNormalizedY(1.0, range),
            -18.0))
    {
        std::fprintf(stderr, "plot endpoint mapping failed\n");
        return 7;
    }

    if (!model.resetToBaseline() ||
        model.dirty() ||
        !approximatelyEqual(
            model.working().filters[0].frequencyHz,
            1000.0))
    {
        std::fprintf(stderr, "reset-to-baseline failed\n");
        return 8;
    }

    PlotRange nyquistRange;
    nyquistRange.minimumFrequencyHz = 5.0;
    nyquistRange.maximumFrequencyHz = 48000.0;
    nyquistRange.maximumEditableFrequencyHz = 47999.0;
    nyquistRange.minimumGainDb = -18.0;
    nyquistRange.maximumGainDb = 18.0;

    if (!approximatelyEqual(
            frequencyFromNormalizedX(
                1.0,
                nyquistRange),
            48000.0) ||
        !approximatelyEqual(
            normalizedXFromFrequency(
                48000.0,
                nyquistRange),
            1.0))
    {
        std::fprintf(stderr, "Nyquist display endpoint mapping failed\n");
        return 9;
    }

    if (!model.dragSelectedFilter(
            1.0,
            0.5,
            nyquistRange,
            error))
    {
        std::fprintf(stderr, "Nyquist-edge drag failed: %s\n", error.c_str());
        return 10;
    }

    const auto& edgeDragged =
        model.working().filters[0];

    if (!approximatelyEqual(
            edgeDragged.frequencyHz,
            47999.0) ||
        !approximatelyEqual(
            edgeDragged.gainDb,
            0.0) ||
        !approximatelyEqual(
            edgeDragged.q,
            1.25))
    {
        std::fprintf(
            stderr,
            "Nyquist-edge drag cap failed: f=%.6f gain=%.6f q=%.6f\n",
            edgeDragged.frequencyHz,
            edgeDragged.gainDb,
            edgeDragged.q);
        return 11;
    }

    if (editorNumericPrecision(
            EditorNumericField::FrequencyHz) != 1 ||
        editorNumericPrecision(
            EditorNumericField::GainDb) != 1 ||
        editorNumericPrecision(
            EditorNumericField::Q) != 3 ||
        editorNumericPrecision(
            EditorNumericField::PreampDb) != 1)
    {
        std::fprintf(stderr, "editor numeric precision policy failed\n");
        return 12;
    }

    auto expectNormalized =
        [](
            EditorNumericField field,
            double input,
            double expected) -> bool
        {
            double normalized = 0.0;
            std::string normalizeError;

            return
                normalizeEditorNumericValue(
                    field,
                    input,
                    normalized,
                    normalizeError) &&
                approximatelyEqual(
                    normalized,
                    expected);
        };

    if (!expectNormalized(
            EditorNumericField::FrequencyHz,
            970.04,
            970.0) ||
        !expectNormalized(
            EditorNumericField::FrequencyHz,
            970.06,
            970.1) ||
        !expectNormalized(
            EditorNumericField::GainDb,
            -0.74,
            -0.7) ||
        !expectNormalized(
            EditorNumericField::GainDb,
            -1.0,
            -1.0) ||
        !expectNormalized(
            EditorNumericField::Q,
            1.23456,
            1.235) ||
        !expectNormalized(
            EditorNumericField::PreampDb,
            -5.84,
            -5.8))
    {
        std::fprintf(stderr, "editor numeric normalization failed\n");
        return 13;
    }

    double rejected = 0.0;
    std::string rejectError;

    if (normalizeEditorNumericValue(
            EditorNumericField::GainDb,
            60.01,
            rejected,
            rejectError) ||
        normalizeEditorNumericValue(
            EditorNumericField::PreampDb,
            24.01,
            rejected,
            rejectError) ||
        normalizeEditorNumericValue(
            EditorNumericField::Q,
            0.0004,
            rejected,
            rejectError))
    {
        std::fprintf(stderr, "editor numeric boundary rejection failed\n");
        return 14;
    }

    auto precisionFilter =
        model.working().filters[0];

    precisionFilter.q = 1.23456;

    if (!model.updateSelectedFilter(
            precisionFilter,
            error) ||
        !approximatelyEqual(
            model.working().filters[0].q,
            1.23456))
    {
        std::fprintf(
            stderr,
            "generic model precision preservation failed: %s\n",
            error.c_str());
        return 15;
    }

    if (!model.resetToBaseline() ||
        !model.selectFilter(0))
    {
        std::fprintf(stderr, "wheel-Q baseline reset failed\n");
        return 16;
    }

    const auto wheelBaseline =
        model.working().filters[0];

    if (!model.adjustSelectedFilterQ(
            1,
            error))
    {
        std::fprintf(
            stderr,
            "wheel-Q increment failed: %s\n",
            error.c_str());
        return 17;
    }

    const auto wheelUp =
        model.working().filters[0];

    if (!approximatelyEqual(
            wheelUp.q,
            1.313) ||
        !approximatelyEqual(
            wheelUp.frequencyHz,
            wheelBaseline.frequencyHz) ||
        !approximatelyEqual(
            wheelUp.gainDb,
            wheelBaseline.gainDb) ||
        wheelUp.type !=
            wheelBaseline.type ||
        !model.dirty())
    {
        std::fprintf(
            stderr,
            "wheel-Q increment/preservation failed: q=%.6f\n",
            wheelUp.q);
        return 18;
    }

    if (!model.adjustSelectedFilterQ(
            -1,
            error))
    {
        std::fprintf(
            stderr,
            "wheel-Q decrement failed: %s\n",
            error.c_str());
        return 19;
    }

    const auto wheelRestored =
        model.working().filters[0];

    if (!approximatelyEqual(
            wheelRestored.q,
            wheelBaseline.q) ||
        model.dirty())
    {
        std::fprintf(
            stderr,
            "wheel-Q restoration failed: q=%.6f\n",
            wheelRestored.q);
        return 20;
    }

    auto minimumQ =
        model.working().filters[0];
    minimumQ.q = 0.001;

    if (!model.updateSelectedFilter(
            minimumQ,
            error) ||
        !model.adjustSelectedFilterQ(
            1,
            error) ||
        !(model.working().filters[0].q >
          0.001))
    {
        std::fprintf(
            stderr,
            "wheel-Q minimum increment failed: %s\n",
            error.c_str());
        return 21;
    }

    auto maximumQ =
        model.working().filters[0];
    maximumQ.q = 100.0;

    if (!model.updateSelectedFilter(
            maximumQ,
            error) ||
        !model.adjustSelectedFilterQ(
            1,
            error) ||
        !approximatelyEqual(
            model.working().filters[0].q,
            100.0))
    {
        std::fprintf(
            stderr,
            "wheel-Q maximum clamp failed: %s\n",
            error.c_str());
        return 22;
    }

    if (!model.resetToBaseline() ||
        !model.selectFilter(0) ||
        !model.resetSelectedFilterGain(
            error))
    {
        std::fprintf(
            stderr,
            "gain-reset operation failed: %s\n",
            error.c_str());
        return 23;
    }

    const auto& gainReset =
        model.working().filters[0];

    if (!approximatelyEqual(
            gainReset.gainDb,
            0.0) ||
        !approximatelyEqual(
            gainReset.frequencyHz,
            preset.filters[0].frequencyHz) ||
        !approximatelyEqual(
            gainReset.q,
            preset.filters[0].q) ||
        gainReset.type !=
            preset.filters[0].type ||
        !model.dirty())
    {
        std::fprintf(
            stderr,
            "gain reset changed unrelated band state\n");
        return 24;
    }

    auto zeroGainPreset =
        preset;
    zeroGainPreset.filters[0].gainDb =
        0.0;

    Model zeroGainModel;

    if (!zeroGainModel.load(
            zeroGainPreset,
            error) ||
        !zeroGainModel.selectFilter(0) ||
        !zeroGainModel.resetSelectedFilterGain(
            error) ||
        zeroGainModel.dirty() ||
        !approximatelyEqual(
            zeroGainModel.working().filters[0].gainDb,
            0.0) ||
        zeroGainModel.working().sourcePath !=
            zeroGainPreset.sourcePath ||
        zeroGainModel.working().sourceFnv1a64 !=
            zeroGainPreset.sourceFnv1a64)
    {
        std::fprintf(
            stderr,
            "zero-gain reset was not a semantic no-op: %s\n",
            error.c_str());
        return 25;
    }

    std::printf(
        "DOUBLE_CLICK_GAIN_RESET_TESTS=PASS\n");

    InlineEqPreset::PresetDefinition emptyPreset;
    emptyPreset.schema = InlineEqPreset::kSchemaVersion;
    emptyPreset.name = "Empty editor test";
    emptyPreset.description = "Variable filter-count editor test";
    emptyPreset.channels = {0, 1};
    emptyPreset.preampDb = 0.0;

    Model countModel;

    auto oversizedPreset =
        emptyPreset;

    for (std::size_t index = 0;
         index <=
             InlineEqFilterCapacity::kMaxFilterCount;
         ++index)
    {
        InlineEqPreset::FilterDefinition filter;
        filter.type =
            InlineEqPreset::FilterType::Peaking;
        filter.frequencyHz =
            100.0 +
            static_cast<double>(index);
        filter.gainDb = 0.0;
        filter.q = 1.0;
        oversizedPreset.filters.push_back(
            filter);
    }

    if (countModel.load(
            oversizedPreset,
            error))
    {
        std::fprintf(
            stderr,
            "editor accepted an over-capacity preset\n");
        return 26;
    }

    if (!countModel.load(
            emptyPreset,
            error) ||
        !countModel.working().filters.empty())
    {
        std::fprintf(
            stderr,
            "zero-filter editor load failed: %s\n",
            error.c_str());
        return 27;
    }

    for (std::size_t count = 0;
         count <
             InlineEqFilterCapacity::kMaxFilterCount;
         ++count)
    {
        if (!countModel.addFilter(
                error))
        {
            std::fprintf(
                stderr,
                "editor add-filter failed count=%zu error=%s\n",
                count,
                error.c_str());
            return 28;
        }
    }

    if (countModel.working().filters.size() !=
            InlineEqFilterCapacity::kMaxFilterCount ||
        countModel.addFilter(
            error))
    {
        std::fprintf(
            stderr,
            "editor capacity bound failed\n");
        return 29;
    }

    while (!countModel.working().filters.empty())
    {
        if (!countModel.removeSelectedFilter(
                error))
        {
            std::fprintf(
                stderr,
                "editor remove-filter failed error=%s\n",
                error.c_str());
            return 30;
        }
    }

    if (!countModel.working().filters.empty() ||
        countModel.removeSelectedFilter(
            error))
    {
        std::fprintf(
            stderr,
            "editor zero-filter removal boundary failed\n");
        return 31;
    }

    std::printf("UNIVERSAL_EDITOR_VARIABLE_FILTER_COUNT=PASS\n");

    std::printf("MOUSE_WHEEL_Q_TESTS=PASS\n");
    std::printf("EDITOR_NUMERIC_NORMALIZATION_TESTS=PASS\n");
    std::printf("PLOT_RANGE_TESTS=PASS\n");
    std::printf("PRESET_EDITOR_MODEL_TESTS=PASS\n");
    return 0;
}
