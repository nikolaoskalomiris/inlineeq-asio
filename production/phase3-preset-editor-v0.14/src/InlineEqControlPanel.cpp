#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <d2d1.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cwchar>
#include <cwctype>
#include <string>
#include <utility>
#include <vector>

#include "BackendCatalog.h"
#include "ControlPanelState.h"
#include "HeadroomAnalysis.h"
#include "PresetEditorModel.h"
#include "PresetLoader.h"
#include "RuntimeStatusClient.h"

namespace
{
constexpr CLSID kInlineEqProxyClsid = {
    0x2cf1e84c, 0x3ac5, 0x4a4d,
    {0x9b, 0x9f, 0x7c, 0x39, 0xda, 0x21, 0xe8, 0x01}
};

constexpr wchar_t kWindowClass[] =
    L"InlineEqControlPanelWindow";
constexpr wchar_t kPlotWindowClass[] =
    L"InlineEqResponsePlotWindow";
constexpr wchar_t kWindowTitle[] =
    L"InlineEQ ASIO Control Panel";

constexpr double kReferencePlotSampleRate = 96000.0;
constexpr std::size_t kResponsePointCount = 768;

constexpr int kComboBackend = 1001;
constexpr int kButtonApplyBackend = 1002;
constexpr int kButtonRefreshBackend = 1003;

constexpr int kComboPreset = 1101;
constexpr int kButtonOpenPreset = 1102;
constexpr int kButtonResetPreset = 1103;

constexpr int kListFilters = 1201;
constexpr int kComboFilterType = 1202;
constexpr int kEditFrequency = 1203;
constexpr int kEditGain = 1204;
constexpr int kEditQ = 1205;
constexpr int kButtonUpdateBand = 1206;
constexpr int kEditPreamp = 1210;
constexpr int kButtonUpdatePreamp = 1211;

struct PresetFileEntry
{
    std::wstring display;
    std::wstring path;
};

struct App
{
    HWND window = nullptr;

    HWND backendCombo = nullptr;
    HWND applyBackendButton = nullptr;
    HWND refreshBackendButton = nullptr;
    HWND configuredText = nullptr;
    HWND runtimeText = nullptr;
    HWND backendStateText = nullptr;

    HWND presetCombo = nullptr;
    HWND openPresetButton = nullptr;
    HWND resetPresetButton = nullptr;
    HWND presetSummaryText = nullptr;
    HWND presetPathText = nullptr;
    HWND presetStatusText = nullptr;
    HWND plotRangeText = nullptr;
    HWND localEditNotice = nullptr;

    HWND filterList = nullptr;
    HWND filterTypeCombo = nullptr;
    HWND frequencyEdit = nullptr;
    HWND gainEdit = nullptr;
    HWND qEdit = nullptr;
    HWND updateBandButton = nullptr;
    HWND preampEdit = nullptr;
    HWND updatePreampButton = nullptr;
    HWND plotWindow = nullptr;

    HFONT font = nullptr;
    HFONT titleFont = nullptr;

    std::vector<InlineEqBackendCatalog::BackendDescriptor>
        backends;

    InlineEqBackendCatalog::BackendConfiguration
        configuration;

    bool hasConfiguration = false;

    InlineEqControlPanelState::RuntimeAvailability
        runtimeAvailability =
            InlineEqControlPanelState::RuntimeAvailability::Unavailable;

    std::wstring runtimeClsid;
    double runtimeSampleRate = 0.0;

    InlineEqControlPanelState::Evaluation backendEvaluation;

    std::vector<PresetFileEntry> presetFiles;
    InlineEqPresetEditor::Model presetModel;
    std::wstring loadedPresetPath;

    double plotSampleRate = kReferencePlotSampleRate;
    bool plotUsesRuntimeSampleRate = false;
    InlineEqPresetEditor::PlotRange plotRange;

    std::vector<InlineEqHeadroom::ResponsePoint> responsePoints;
    InlineEqHeadroom::AnalysisResult headroom;
    bool headroomValid = false;
    std::wstring responseError;

    int draggingFilter = -1;
    bool dragMoved = false;

    ID2D1Factory* d2dFactory = nullptr;
};

struct PlotRect
{
    float left = 48.0f;
    float top = 14.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

App* appFrom(HWND window)
{
    return reinterpret_cast<App*>(
        GetWindowLongPtrW(
            window,
            GWLP_USERDATA));
}

void setControlFont(HWND control, HFONT font)
{
    if (!control || !font)
        return;

    SendMessageW(
        control,
        WM_SETFONT,
        reinterpret_cast<WPARAM>(font),
        TRUE);
}

std::wstring wideFromUtf8(const std::string& value)
{
    if (value.empty())
        return {};

    const int count =
        MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            value.data(),
            static_cast<int>(value.size()),
            nullptr,
            0);

    if (count <= 0)
    {
        return std::wstring(
            value.begin(),
            value.end());
    }

    std::wstring result(
        static_cast<std::size_t>(count),
        L'\0');

    MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.data(),
        static_cast<int>(value.size()),
        result.data(),
        count);

    return result;
}

std::wstring wideFromAscii(const std::string& value)
{
    return std::wstring(
        value.begin(),
        value.end());
}

std::wstring moduleDirectory()
{
    wchar_t path[MAX_PATH]{};
    const DWORD length =
        GetModuleFileNameW(
            nullptr,
            path,
            MAX_PATH);

    if (length == 0 ||
        length >= MAX_PATH)
    {
        return {};
    }

    std::wstring result(
        path,
        path + length);

    const std::size_t slash =
        result.find_last_of(L"\\/");

    if (slash == std::wstring::npos)
        return {};

    result.resize(slash);
    return result;
}

std::wstring backendDisplayName(
    const InlineEqBackendCatalog::BackendDescriptor& backend)
{
    if (!backend.description.empty() &&
        backend.description != backend.registryKey)
    {
        return backend.description +
               L" (" +
               backend.registryKey +
               L")";
    }

    return backend.registryKey.empty()
        ? backend.clsidText
        : backend.registryKey;
}

const InlineEqBackendCatalog::BackendDescriptor*
selectedBackend(const App& app)
{
    const LRESULT selection =
        SendMessageW(
            app.backendCombo,
            CB_GETCURSEL,
            0,
            0);

    if (selection == CB_ERR)
        return nullptr;

    const LRESULT data =
        SendMessageW(
            app.backendCombo,
            CB_GETITEMDATA,
            static_cast<WPARAM>(selection),
            0);

    if (data == CB_ERR)
        return nullptr;

    const auto index =
        static_cast<std::size_t>(data);

    if (index >= app.backends.size())
        return nullptr;

    return &app.backends[index];
}

std::wstring configuredClsid(const App& app)
{
    if (!app.hasConfiguration)
        return {};

    return app.configuration.clsidText.empty()
        ? InlineEqBackendCatalog::formatClsid(
              app.configuration.clsid)
        : app.configuration.clsidText;
}

std::wstring selectedClsid(const App& app)
{
    const auto* backend = selectedBackend(app);
    if (!backend)
        return {};

    return backend->clsidText.empty()
        ? InlineEqBackendCatalog::formatClsid(
              backend->clsid)
        : backend->clsidText;
}

void updateConfiguredText(App& app)
{
    std::wstring text = L"Saved backend: ";

    if (!app.hasConfiguration)
    {
        text += L"not configured";
    }
    else
    {
        text += app.configuration.configuredName;
        text += L"   ";
        text += configuredClsid(app);
    }

    SetWindowTextW(
        app.configuredText,
        text.c_str());
}

void updateBackendState(App& app)
{
    InlineEqControlPanelState::Inputs inputs;
    inputs.configuredClsid = configuredClsid(app);
    inputs.selectedClsid = selectedClsid(app);
    inputs.runtimeClsid = app.runtimeClsid;
    inputs.runtimeAvailability =
        app.runtimeAvailability;

    app.backendEvaluation =
        InlineEqControlPanelState::evaluate(inputs);

    EnableWindow(
        app.applyBackendButton,
        app.backendEvaluation.applyEnabled
            ? TRUE
            : FALSE);

    SetWindowTextW(
        app.backendStateText,
        app.backendEvaluation.message.c_str());
}

void refreshRuntime(App& app)
{
    InlineEqRuntimeStatusClient::Response response;
    const auto result =
        InlineEqRuntimeStatusClient::request(response);

    if (result ==
        InlineEqRuntimeStatusClient::RequestResult::Success)
    {
        app.runtimeAvailability =
            InlineEqControlPanelState::RuntimeAvailability::Available;

        app.runtimeClsid =
            response.snapshot.backendClsid;

        app.runtimeSampleRate =
            response.snapshot.sampleRate;

        std::wstring text =
            L"Runtime backend: ";
        text += response.snapshot.backendRegistryKey;

        if (response.snapshot.streamActive)
            text += L"   (stream active)";
        else
            text += L"   (allocated, stream stopped)";

        SetWindowTextW(
            app.runtimeText,
            text.c_str());
        return;
    }

    app.runtimeClsid.clear();
    app.runtimeSampleRate = 0.0;

    if (result ==
        InlineEqRuntimeStatusClient::RequestResult::Unavailable)
    {
        app.runtimeAvailability =
            InlineEqControlPanelState::RuntimeAvailability::Unavailable;

        SetWindowTextW(
            app.runtimeText,
            L"Runtime backend: no allocated InlineEQ stream");
        return;
    }

    app.runtimeAvailability =
        InlineEqControlPanelState::RuntimeAvailability::Error;

    std::wstring text =
        L"Runtime backend: unavailable";

    if (!response.error.empty())
    {
        text += L" - ";
        text += response.error;
    }

    SetWindowTextW(
        app.runtimeText,
        text.c_str());
}

void populateBackendCombo(App& app)
{
    SendMessageW(
        app.backendCombo,
        CB_RESETCONTENT,
        0,
        0);

    int configuredIndex = -1;

    for (std::size_t index = 0;
         index < app.backends.size();
         ++index)
    {
        const auto& backend = app.backends[index];
        const std::wstring display =
            backendDisplayName(backend);

        const LRESULT item =
            SendMessageW(
                app.backendCombo,
                CB_ADDSTRING,
                0,
                reinterpret_cast<LPARAM>(
                    display.c_str()));

        if (item == CB_ERR ||
            item == CB_ERRSPACE)
        {
            continue;
        }

        SendMessageW(
            app.backendCombo,
            CB_SETITEMDATA,
            static_cast<WPARAM>(item),
            static_cast<LPARAM>(index));

        if (app.hasConfiguration &&
            IsEqualCLSID(
                backend.clsid,
                app.configuration.clsid))
        {
            configuredIndex =
                static_cast<int>(item);
        }
    }

    SendMessageW(
        app.backendCombo,
        CB_SETCURSEL,
        configuredIndex >= 0
            ? static_cast<WPARAM>(configuredIndex)
            : static_cast<WPARAM>(-1),
        0);
}

void refreshPresetAnalysis(
    App& app,
    bool runHeadroom);

bool reloadBackendState(
    App& app,
    bool showErrors)
{
    std::string error;

    std::vector<
        InlineEqBackendCatalog::BackendDescriptor>
        backends;

    if (!InlineEqBackendCatalog::enumerateInstalledBackends(
            kInlineEqProxyClsid,
            backends,
            error))
    {
        if (showErrors)
        {
            MessageBoxA(
                app.window,
                error.c_str(),
                "InlineEQ backend catalog",
                MB_OK | MB_ICONERROR);
        }
        return false;
    }

    std::sort(
        backends.begin(),
        backends.end(),
        [](
            const auto& left,
            const auto& right)
        {
            return _wcsicmp(
                       left.registryKey.c_str(),
                       right.registryKey.c_str()) < 0;
        });

    app.backends = std::move(backends);

    app.configuration = {};
    app.hasConfiguration =
        InlineEqBackendCatalog::readConfiguration(
            app.configuration,
            error);

    populateBackendCombo(app);
    updateConfiguredText(app);
    refreshRuntime(app);
    updateBackendState(app);

    if (app.presetModel.loaded())
        refreshPresetAnalysis(app, true);

    return true;
}

void applyBackend(App& app)
{
    const auto* backend =
        selectedBackend(app);

    if (!backend)
    {
        MessageBoxW(
            app.window,
            L"Select an installed ASIO backend first.",
            kWindowTitle,
            MB_OK | MB_ICONWARNING);
        return;
    }

    std::string error;
    if (!InlineEqBackendCatalog::writeConfiguration(
            kInlineEqProxyClsid,
            *backend,
            error))
    {
        MessageBoxA(
            app.window,
            error.c_str(),
            "InlineEQ backend configuration",
            MB_OK | MB_ICONERROR);
        return;
    }

    reloadBackendState(app, true);
}

bool readEditDouble(
    HWND edit,
    double& value)
{
    wchar_t text[128]{};
    GetWindowTextW(
        edit,
        text,
        static_cast<int>(
            sizeof(text) /
            sizeof(text[0])));

    wchar_t* end = nullptr;
    const double parsed =
        std::wcstod(
            text,
            &end);

    if (end == text)
        return false;

    while (end && *end &&
           std::iswspace(*end))
    {
        ++end;
    }

    if (!end ||
        *end != L'\0' ||
        !std::isfinite(parsed))
    {
        return false;
    }

    value = parsed;
    return true;
}

std::wstring formatDouble(
    double value,
    int precision)
{
    wchar_t format[32]{};
    swprintf_s(
        format,
        _countof(format),
        L"%%.%df",
        precision);

    wchar_t text[128]{};
    swprintf_s(
        text,
        _countof(text),
        format,
        value);

    return text;
}

void setEditDouble(
    HWND edit,
    double value,
    int precision)
{
    const std::wstring text =
        formatDouble(
            value,
            precision);

    SetWindowTextW(
        edit,
        text.c_str());
}

int filterTypeIndex(
    InlineEqPreset::FilterType type)
{
    switch (type)
    {
    case InlineEqPreset::FilterType::Peaking:
        return 0;
    case InlineEqPreset::FilterType::LowShelf:
        return 1;
    case InlineEqPreset::FilterType::HighShelf:
        return 2;
    default:
        return 0;
    }
}

InlineEqPreset::FilterType filterTypeFromIndex(
    int index)
{
    switch (index)
    {
    case 1:
        return InlineEqPreset::FilterType::LowShelf;
    case 2:
        return InlineEqPreset::FilterType::HighShelf;
    default:
        return InlineEqPreset::FilterType::Peaking;
    }
}

void updateBandEditors(App& app)
{
    if (!app.presetModel.loaded() ||
        app.presetModel.working().filters.empty())
    {
        EnableWindow(
            app.updateBandButton,
            FALSE);
        return;
    }

    const std::size_t index =
        app.presetModel.selectedFilter();

    if (index >=
        app.presetModel.working().filters.size())
    {
        EnableWindow(
            app.updateBandButton,
            FALSE);
        return;
    }

    const auto& filter =
        app.presetModel.working().filters[index];

    SendMessageW(
        app.filterTypeCombo,
        CB_SETCURSEL,
        static_cast<WPARAM>(
            filterTypeIndex(
                filter.type)),
        0);

    setEditDouble(
        app.frequencyEdit,
        filter.frequencyHz,
        1);

    setEditDouble(
        app.gainEdit,
        filter.gainDb,
        1);

    setEditDouble(
        app.qEdit,
        filter.q,
        3);

    EnableWindow(
        app.updateBandButton,
        TRUE);
}

void refreshFilterList(App& app)
{
    ListView_DeleteAllItems(
        app.filterList);

    if (!app.presetModel.loaded())
        return;

    const auto& preset =
        app.presetModel.working();

    for (std::size_t index = 0;
         index < preset.filters.size();
         ++index)
    {
        const auto& filter =
            preset.filters[index];

        std::wstring indexText =
            std::to_wstring(
                index + 1);

        LVITEMW item{};
        item.mask =
            LVIF_TEXT | LVIF_PARAM;
        item.iItem =
            static_cast<int>(index);
        item.pszText =
            indexText.data();
        item.lParam =
            static_cast<LPARAM>(index);

        const int row =
            ListView_InsertItem(
                app.filterList,
                &item);

        if (row < 0)
            continue;

        const std::wstring type =
            wideFromAscii(
                InlineEqPreset::filterTypeName(
                    filter.type));

        const std::wstring frequency =
            formatDouble(
                filter.frequencyHz,
                1);

        const std::wstring gain =
            formatDouble(
                filter.gainDb,
                1);

        const std::wstring q =
            formatDouble(
                filter.q,
                3);

        ListView_SetItemText(
            app.filterList,
            row,
            1,
            const_cast<wchar_t*>(
                type.c_str()));

        ListView_SetItemText(
            app.filterList,
            row,
            2,
            const_cast<wchar_t*>(
                frequency.c_str()));

        ListView_SetItemText(
            app.filterList,
            row,
            3,
            const_cast<wchar_t*>(
                gain.c_str()));

        ListView_SetItemText(
            app.filterList,
            row,
            4,
            const_cast<wchar_t*>(
                q.c_str()));
    }

    if (!preset.filters.empty())
    {
        const int selected =
            static_cast<int>(
                std::min(
                    app.presetModel.selectedFilter(),
                    preset.filters.size() - 1));

        ListView_SetItemState(
            app.filterList,
            selected,
            LVIS_SELECTED | LVIS_FOCUSED,
            LVIS_SELECTED | LVIS_FOCUSED);

        ListView_EnsureVisible(
            app.filterList,
            selected,
            FALSE);
    }
}

void updatePresetSummary(App& app)
{
    if (!app.presetModel.loaded())
    {
        SetWindowTextW(
            app.presetSummaryText,
            L"Preset: none");

        SetWindowTextW(
            app.presetPathText,
            L"");

        return;
    }

    const auto& preset =
        app.presetModel.working();

    std::wstring text =
        L"Preset: ";
    text += wideFromUtf8(
        preset.name);
    text += L"   channels ";
    text += std::to_wstring(
        preset.channels[0]);
    text += L"/";
    text += std::to_wstring(
        preset.channels[1]);
    text += L"   filters ";
    text += std::to_wstring(
        preset.filters.size());

    if (app.presetModel.dirty())
        text += L"   [LOCAL EDITS]";

    SetWindowTextW(
        app.presetSummaryText,
        text.c_str());

    std::wstring pathText =
        L"Source: ";
    pathText += app.loadedPresetPath;

    SetWindowTextW(
        app.presetPathText,
        pathText.c_str());

    setEditDouble(
        app.preampEdit,
        preset.preampDb,
        1);
}

void refreshPresetAnalysis(
    App& app,
    bool runHeadroom)
{
    app.responsePoints.clear();
    app.responseError.clear();
    app.headroomValid = false;

    if (!app.presetModel.loaded())
    {
        SetWindowTextW(
            app.presetStatusText,
            L"No preset loaded.");
        InvalidateRect(
            app.plotWindow,
            nullptr,
            TRUE);
        return;
    }

    app.plotUsesRuntimeSampleRate =
        app.runtimeAvailability ==
            InlineEqControlPanelState::RuntimeAvailability::Available &&
        std::isfinite(
            app.runtimeSampleRate) &&
        app.runtimeSampleRate > 0.0;

    app.plotSampleRate =
        app.plotUsesRuntimeSampleRate
            ? app.runtimeSampleRate
            : kReferencePlotSampleRate;

    const double nyquist =
        app.plotSampleRate * 0.5;

    app.plotRange.minimumFrequencyHz =
        20.0;
    app.plotRange.maximumFrequencyHz =
        std::min(
            20000.0,
            nyquist * 0.98);
    app.plotRange.minimumGainDb =
        -18.0;
    app.plotRange.maximumGainDb =
        18.0;

    std::string error;

    if (!(app.plotRange.maximumFrequencyHz >
          app.plotRange.minimumFrequencyHz) ||
        !InlineEqHeadroom::calculateResponseCurve(
            app.presetModel.working(),
            app.plotSampleRate,
            app.plotRange.minimumFrequencyHz,
            app.plotRange.maximumFrequencyHz,
            kResponsePointCount,
            app.responsePoints,
            error))
    {
        app.responseError =
            error.empty()
                ? L"Response plot range is invalid."
                : wideFromAscii(error);

        SetWindowTextW(
            app.presetStatusText,
            app.responseError.c_str());

        InvalidateRect(
            app.plotWindow,
            nullptr,
            TRUE);
        return;
    }

    if (runHeadroom)
    {
        if (InlineEqHeadroom::analyzePreset(
                app.presetModel.working(),
                app.plotSampleRate,
                app.headroom,
                error))
        {
            app.headroomValid = true;
        }
        else
        {
            app.responseError =
                wideFromAscii(error);
        }
    }

    std::wstring status =
        app.presetModel.dirty()
            ? L"Local model: EDITED"
            : L"Local model: clean";

    status += L"   Plot: ";
    status += formatDouble(
        app.plotSampleRate / 1000.0,
        1);
    status += L" kHz ";
    status += app.plotUsesRuntimeSampleRate
        ? L"(runtime)"
        : L"(96 kHz reference)";

    if (app.headroomValid)
    {
        status += L"   Modeled headroom ";
        status += formatDouble(
            app.headroom.modeledHeadroomDb,
            2);
        status += L" dB   Recommended preamp ";
        status += formatDouble(
            app.headroom.recommendedPreampDb,
            1);
        status += L" dB";
    }
    else if (!app.responseError.empty())
    {
        status += L"   ";
        status += app.responseError;
    }

    SetWindowTextW(
        app.presetStatusText,
        status.c_str());

    if (app.plotRangeText)
    {
        std::wstring rangeText = L"20 Hz - ";
        if (app.plotRange.maximumFrequencyHz >= 1000.0)
        {
            rangeText += formatDouble(
                app.plotRange.maximumFrequencyHz / 1000.0,
                1);
            rangeText += L" kHz";
        }
        else
        {
            rangeText += formatDouble(
                app.plotRange.maximumFrequencyHz,
                0);
            rangeText += L" Hz";
        }
        rangeText += L" (log)    vertical range -18 to +18 dB";
        SetWindowTextW(
            app.plotRangeText,
            rangeText.c_str());
    }

    InvalidateRect(
        app.plotWindow,
        nullptr,
        TRUE);
}

bool loadPresetPath(
    App& app,
    const std::wstring& path,
    bool showErrors)
{
    InlineEqPreset::PresetDefinition preset;
    std::string error;

    if (!InlineEqPreset::loadPresetFile(
            path,
            preset,
            error))
    {
        if (showErrors)
        {
            MessageBoxA(
                app.window,
                error.c_str(),
                "InlineEQ preset",
                MB_OK | MB_ICONERROR);
        }
        return false;
    }

    if (!app.presetModel.load(
            preset,
            error))
    {
        if (showErrors)
        {
            MessageBoxA(
                app.window,
                error.c_str(),
                "InlineEQ preset editor",
                MB_OK | MB_ICONERROR);
        }
        return false;
    }

    app.loadedPresetPath = path;

    refreshFilterList(app);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(app, true);

    EnableWindow(
        app.resetPresetButton,
        TRUE);

    return true;
}

void refreshPresetFiles(App& app)
{
    app.presetFiles.clear();

    SendMessageW(
        app.presetCombo,
        CB_RESETCONTENT,
        0,
        0);

    const std::wstring root =
        moduleDirectory();

    if (root.empty())
        return;

    const std::wstring presetDirectory =
        root + L"\\presets";

    const std::wstring pattern =
        presetDirectory +
        L"\\*.json";

    WIN32_FIND_DATAW data{};
    HANDLE search =
        FindFirstFileW(
            pattern.c_str(),
            &data);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if ((data.dwFileAttributes &
                 FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                continue;
            }

            PresetFileEntry entry;
            entry.display =
                data.cFileName;
            entry.path =
                presetDirectory +
                L"\\" +
                data.cFileName;

            app.presetFiles.push_back(
                std::move(entry));
        }
        while (FindNextFileW(
            search,
            &data));

        FindClose(search);
    }

    std::sort(
        app.presetFiles.begin(),
        app.presetFiles.end(),
        [](
            const PresetFileEntry& left,
            const PresetFileEntry& right)
        {
            return _wcsicmp(
                       left.display.c_str(),
                       right.display.c_str()) < 0;
        });

    int canonicalIndex = -1;

    for (std::size_t i = 0;
         i < app.presetFiles.size();
         ++i)
    {
        const LRESULT item =
            SendMessageW(
                app.presetCombo,
                CB_ADDSTRING,
                0,
                reinterpret_cast<LPARAM>(
                    app.presetFiles[i].display.c_str()));

        if (item == CB_ERR ||
            item == CB_ERRSPACE)
        {
            continue;
        }

        SendMessageW(
            app.presetCombo,
            CB_SETITEMDATA,
            static_cast<WPARAM>(item),
            static_cast<LPARAM>(i));

        if (_wcsicmp(
                app.presetFiles[i].display.c_str(),
                L"DT770-Oratory1990.json") == 0)
        {
            canonicalIndex =
                static_cast<int>(item);
        }
    }

    int selection =
        canonicalIndex >= 0
            ? canonicalIndex
            : (app.presetFiles.empty()
                   ? -1
                   : 0);

    if (selection >= 0)
    {
        SendMessageW(
            app.presetCombo,
            CB_SETCURSEL,
            static_cast<WPARAM>(selection),
            0);

        const LRESULT dataIndex =
            SendMessageW(
                app.presetCombo,
                CB_GETITEMDATA,
                static_cast<WPARAM>(selection),
                0);

        if (dataIndex != CB_ERR &&
            static_cast<std::size_t>(dataIndex) <
                app.presetFiles.size())
        {
            loadPresetPath(
                app,
                app.presetFiles[
                    static_cast<std::size_t>(
                        dataIndex)].path,
                true);
        }
    }
}

void loadPresetFromCombo(App& app)
{
    const LRESULT selection =
        SendMessageW(
            app.presetCombo,
            CB_GETCURSEL,
            0,
            0);

    if (selection == CB_ERR)
        return;

    const LRESULT data =
        SendMessageW(
            app.presetCombo,
            CB_GETITEMDATA,
            static_cast<WPARAM>(selection),
            0);

    if (data == CB_ERR)
        return;

    const auto index =
        static_cast<std::size_t>(data);

    if (index >= app.presetFiles.size())
        return;

    loadPresetPath(
        app,
        app.presetFiles[index].path,
        true);
}

void openExternalPreset(App& app)
{
    wchar_t path[32768]{};

    OPENFILENAMEW dialog{};
    dialog.lStructSize =
        sizeof(dialog);
    dialog.hwndOwner =
        app.window;
    dialog.lpstrFilter =
        L"InlineEQ JSON presets (*.json)\0*.json\0All files (*.*)\0*.*\0\0";
    dialog.lpstrFile =
        path;
    dialog.nMaxFile =
        static_cast<DWORD>(
            sizeof(path) /
            sizeof(path[0]));
    dialog.Flags =
        OFN_FILEMUSTEXIST |
        OFN_PATHMUSTEXIST |
        OFN_HIDEREADONLY;
    dialog.lpstrDefExt =
        L"json";

    if (!GetOpenFileNameW(&dialog))
        return;

    if (loadPresetPath(
            app,
            path,
            true))
    {
        SendMessageW(
            app.presetCombo,
            CB_SETCURSEL,
            static_cast<WPARAM>(-1),
            0);
    }
}

void resetPresetEdits(App& app)
{
    if (!app.presetModel.resetToBaseline())
        return;

    refreshFilterList(app);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(app, true);
}

void applyBandEditors(App& app)
{
    if (!app.presetModel.loaded())
        return;

    const LRESULT typeIndex =
        SendMessageW(
            app.filterTypeCombo,
            CB_GETCURSEL,
            0,
            0);

    double frequency = 0.0;
    double gain = 0.0;
    double q = 0.0;

    if (typeIndex == CB_ERR ||
        !readEditDouble(
            app.frequencyEdit,
            frequency) ||
        !readEditDouble(
            app.gainEdit,
            gain) ||
        !readEditDouble(
            app.qEdit,
            q))
    {
        MessageBoxW(
            app.window,
            L"Band values are invalid.",
            kWindowTitle,
            MB_OK | MB_ICONWARNING);
        return;
    }

    InlineEqPreset::FilterDefinition filter;
    filter.type =
        filterTypeFromIndex(
            static_cast<int>(
                typeIndex));
    filter.frequencyHz =
        frequency;
    filter.gainDb =
        gain;
    filter.q =
        q;

    std::string error;
    if (!app.presetModel.updateSelectedFilter(
            filter,
            error))
    {
        MessageBoxA(
            app.window,
            error.c_str(),
            "InlineEQ band edit",
            MB_OK | MB_ICONWARNING);
        return;
    }

    refreshFilterList(app);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(app, true);
}

void applyPreampEditor(App& app)
{
    double preamp = 0.0;
    if (!readEditDouble(
            app.preampEdit,
            preamp))
    {
        MessageBoxW(
            app.window,
            L"Preamp value is invalid.",
            kWindowTitle,
            MB_OK | MB_ICONWARNING);
        return;
    }

    std::string error;
    if (!app.presetModel.setPreampDb(
            preamp,
            error))
    {
        MessageBoxA(
            app.window,
            error.c_str(),
            "InlineEQ preamp edit",
            MB_OK | MB_ICONWARNING);
        return;
    }

    updatePresetSummary(app);
    refreshPresetAnalysis(app, true);
}

PlotRect plotRectFor(HWND window)
{
    RECT client{};
    GetClientRect(
        window,
        &client);

    PlotRect rect;
    rect.right =
        std::max(
            rect.left + 10.0f,
            static_cast<float>(
                client.right) -
            14.0f);

    rect.bottom =
        std::max(
            rect.top + 10.0f,
            static_cast<float>(
                client.bottom) -
            28.0f);

    return rect;
}

D2D1_POINT_2F plotPoint(
    const App& app,
    const PlotRect& rect,
    double frequencyHz,
    double gainDb)
{
    const double xUnit =
        InlineEqPresetEditor::normalizedXFromFrequency(
            frequencyHz,
            app.plotRange);

    const double yUnit =
        InlineEqPresetEditor::normalizedYFromGain(
            gainDb,
            app.plotRange);

    return D2D1::Point2F(
        rect.left +
            static_cast<float>(
                xUnit) *
            (rect.right - rect.left),
        rect.top +
            static_cast<float>(
                yUnit) *
            (rect.bottom - rect.top));
}

int hitTestFilter(
    const App& app,
    HWND plotWindow,
    int x,
    int y)
{
    if (!app.presetModel.loaded())
        return -1;

    const auto& filters =
        app.presetModel.working().filters;

    const PlotRect rect =
        plotRectFor(plotWindow);

    int bestIndex = -1;
    double bestDistanceSquared =
        12.0 * 12.0;

    for (std::size_t i = 0;
         i < filters.size();
         ++i)
    {
        const auto point =
            plotPoint(
                app,
                rect,
                filters[i].frequencyHz,
                filters[i].gainDb);

        const double dx =
            static_cast<double>(x) -
            point.x;
        const double dy =
            static_cast<double>(y) -
            point.y;

        const double distanceSquared =
            dx * dx + dy * dy;

        if (distanceSquared <=
            bestDistanceSquared)
        {
            bestDistanceSquared =
                distanceSquared;
            bestIndex =
                static_cast<int>(i);
        }
    }

    return bestIndex;
}

void drawPlot(
    App& app,
    HWND window)
{
    PAINTSTRUCT paint{};
    BeginPaint(
        window,
        &paint);

    RECT client{};
    GetClientRect(
        window,
        &client);

    if (!app.d2dFactory ||
        client.right <= 0 ||
        client.bottom <= 0)
    {
        EndPaint(
            window,
            &paint);
        return;
    }

    ID2D1HwndRenderTarget* target =
        nullptr;

    const HRESULT targetResult =
        app.d2dFactory->CreateHwndRenderTarget(
            D2D1::RenderTargetProperties(),
            D2D1::HwndRenderTargetProperties(
                window,
                D2D1::SizeU(
                    static_cast<UINT32>(
                        client.right),
                    static_cast<UINT32>(
                        client.bottom))),
            &target);

    if (FAILED(targetResult) ||
        !target)
    {
        EndPaint(
            window,
            &paint);
        return;
    }

    ID2D1SolidColorBrush* gridBrush =
        nullptr;
    ID2D1SolidColorBrush* axisBrush =
        nullptr;
    ID2D1SolidColorBrush* curveBrush =
        nullptr;
    ID2D1SolidColorBrush* handleBrush =
        nullptr;
    ID2D1SolidColorBrush* selectedBrush =
        nullptr;

    target->CreateSolidColorBrush(
        D2D1::ColorF(
            0.82f,
            0.82f,
            0.82f,
            1.0f),
        &gridBrush);

    target->CreateSolidColorBrush(
        D2D1::ColorF(
            0.42f,
            0.42f,
            0.42f,
            1.0f),
        &axisBrush);

    target->CreateSolidColorBrush(
        D2D1::ColorF(
            0.08f,
            0.08f,
            0.08f,
            1.0f),
        &curveBrush);

    target->CreateSolidColorBrush(
        D2D1::ColorF(
            0.98f,
            0.98f,
            0.98f,
            1.0f),
        &handleBrush);

    target->CreateSolidColorBrush(
        D2D1::ColorF(
            0.15f,
            0.15f,
            0.15f,
            1.0f),
        &selectedBrush);

    target->BeginDraw();
    target->Clear(
        D2D1::ColorF(
            0.97f,
            0.97f,
            0.97f,
            1.0f));

    const PlotRect rect =
        plotRectFor(window);

    const D2D1_RECT_F frame =
        D2D1::RectF(
            rect.left,
            rect.top,
            rect.right,
            rect.bottom);

    if (gridBrush &&
        axisBrush)
    {
        const double frequencyLines[] = {
            20.0,
            50.0,
            100.0,
            200.0,
            500.0,
            1000.0,
            2000.0,
            5000.0,
            10000.0,
            20000.0
        };

        for (const double frequency :
             frequencyLines)
        {
            if (frequency <
                    app.plotRange.minimumFrequencyHz ||
                frequency >
                    app.plotRange.maximumFrequencyHz)
            {
                continue;
            }

            const auto point =
                plotPoint(
                    app,
                    rect,
                    frequency,
                    0.0);

            target->DrawLine(
                D2D1::Point2F(
                    point.x,
                    rect.top),
                D2D1::Point2F(
                    point.x,
                    rect.bottom),
                gridBrush,
                1.0f);
        }

        const double gainLines[] = {
            -18.0,
            -12.0,
            -6.0,
            0.0,
            6.0,
            12.0,
            18.0
        };

        for (const double gain :
             gainLines)
        {
            const auto point =
                plotPoint(
                    app,
                    rect,
                    app.plotRange.minimumFrequencyHz,
                    gain);

            target->DrawLine(
                D2D1::Point2F(
                    rect.left,
                    point.y),
                D2D1::Point2F(
                    rect.right,
                    point.y),
                gain == 0.0
                    ? axisBrush
                    : gridBrush,
                gain == 0.0
                    ? 1.6f
                    : 1.0f);
        }

        target->DrawRectangle(
            frame,
            axisBrush,
            1.0f);
    }

    if (curveBrush &&
        app.responsePoints.size() >= 2)
    {
        D2D1_POINT_2F previous =
            plotPoint(
                app,
                rect,
                app.responsePoints[0].frequencyHz,
                std::clamp(
                    app.responsePoints[0].totalDb,
                    app.plotRange.minimumGainDb,
                    app.plotRange.maximumGainDb));

        for (std::size_t i = 1;
             i < app.responsePoints.size();
             ++i)
        {
            const D2D1_POINT_2F current =
                plotPoint(
                    app,
                    rect,
                    app.responsePoints[i].frequencyHz,
                    std::clamp(
                        app.responsePoints[i].totalDb,
                        app.plotRange.minimumGainDb,
                        app.plotRange.maximumGainDb));

            target->DrawLine(
                previous,
                current,
                curveBrush,
                2.0f);

            previous =
                current;
        }
    }

    if (app.presetModel.loaded() &&
        handleBrush &&
        selectedBrush)
    {
        const auto& filters =
            app.presetModel.working().filters;

        for (std::size_t i = 0;
             i < filters.size();
             ++i)
        {
            const auto point =
                plotPoint(
                    app,
                    rect,
                    filters[i].frequencyHz,
                    filters[i].gainDb);

            const bool selected =
                i ==
                app.presetModel.selectedFilter();

            const float radius =
                selected
                    ? 6.0f
                    : 4.5f;

            const D2D1_ELLIPSE ellipse =
                D2D1::Ellipse(
                    point,
                    radius,
                    radius);

            target->FillEllipse(
                ellipse,
                selected
                    ? selectedBrush
                    : handleBrush);

            target->DrawEllipse(
                ellipse,
                curveBrush
                    ? curveBrush
                    : selectedBrush,
                1.2f);
        }
    }

    target->EndDraw();

    if (selectedBrush)
        selectedBrush->Release();
    if (handleBrush)
        handleBrush->Release();
    if (curveBrush)
        curveBrush->Release();
    if (axisBrush)
        axisBrush->Release();
    if (gridBrush)
        gridBrush->Release();

    target->Release();

    EndPaint(
        window,
        &paint);
}

void dragPlotFilter(
    App& app,
    HWND plotWindow,
    int x,
    int y,
    bool finalUpdate)
{
    if (!app.presetModel.loaded() ||
        app.draggingFilter < 0)
    {
        return;
    }

    const PlotRect rect =
        plotRectFor(plotWindow);

    const double width =
        std::max(
            1.0,
            static_cast<double>(
                rect.right -
                rect.left));

    const double height =
        std::max(
            1.0,
            static_cast<double>(
                rect.bottom -
                rect.top));

    const double normalizedX =
        (static_cast<double>(x) -
         rect.left) /
        width;

    const double normalizedY =
        (static_cast<double>(y) -
         rect.top) /
        height;

    std::string error;
    if (!app.presetModel.dragSelectedFilter(
            normalizedX,
            normalizedY,
            app.plotRange,
            error))
    {
        return;
    }

    refreshFilterList(app);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(
        app,
        finalUpdate);
}

LRESULT CALLBACK plotWindowProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* create =
            reinterpret_cast<CREATESTRUCTW*>(
                lParam);

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(
                create->lpCreateParams));
    }

    App* app =
        appFrom(window);

    switch (message)
    {
    case WM_PAINT:
        if (app)
        {
            drawPlot(
                *app,
                window);
            return 0;
        }
        break;

    case WM_LBUTTONDOWN:
        if (app)
        {
            const int x =
                GET_X_LPARAM(lParam);
            const int y =
                GET_Y_LPARAM(lParam);

            const int hit =
                hitTestFilter(
                    *app,
                    window,
                    x,
                    y);

            if (hit >= 0 &&
                app->presetModel.selectFilter(
                    static_cast<std::size_t>(
                        hit)))
            {
                app->draggingFilter =
                    hit;
                app->dragMoved =
                    false;

                SetCapture(window);

                refreshFilterList(*app);
                updateBandEditors(*app);

                return 0;
            }
        }
        break;

    case WM_MOUSEMOVE:
        if (app &&
            app->draggingFilter >= 0 &&
            GetCapture() == window &&
            (wParam & MK_LBUTTON))
        {
            app->dragMoved =
                true;

            dragPlotFilter(
                *app,
                window,
                GET_X_LPARAM(lParam),
                GET_Y_LPARAM(lParam),
                false);
            return 0;
        }
        break;

    case WM_LBUTTONUP:
        if (app &&
            app->draggingFilter >= 0)
        {
            if (app->dragMoved)
            {
                dragPlotFilter(
                    *app,
                    window,
                    GET_X_LPARAM(lParam),
                    GET_Y_LPARAM(lParam),
                    true);
            }

            app->draggingFilter =
                -1;
            app->dragMoved =
                false;

            if (GetCapture() == window)
                ReleaseCapture();

            return 0;
        }
        break;

    case WM_CAPTURECHANGED:
        if (app)
        {
            app->draggingFilter =
                -1;
            app->dragMoved =
                false;
        }
        break;

    case WM_ERASEBKGND:
        return 1;
    }

    return DefWindowProcW(
        window,
        message,
        wParam,
        lParam);
}

HWND createControl(
    DWORD exStyle,
    const wchar_t* className,
    const wchar_t* text,
    DWORD style,
    int x,
    int y,
    int width,
    int height,
    HWND parent,
    HMENU id,
    HINSTANCE instance,
    void* parameter = nullptr)
{
    return CreateWindowExW(
        exStyle,
        className,
        text,
        style,
        x,
        y,
        width,
        height,
        parent,
        id,
        instance,
        parameter);
}

void initializeFilterList(
    App& app)
{
    ListView_SetExtendedListViewStyle(
        app.filterList,
        LVS_EX_FULLROWSELECT |
        LVS_EX_GRIDLINES |
        LVS_EX_DOUBLEBUFFER);

    struct Column
    {
        const wchar_t* title;
        int width;
    };

    const Column columns[] = {
        {L"#", 42},
        {L"Type", 58},
        {L"Frequency Hz", 120},
        {L"Gain dB", 88},
        {L"Q", 88}
    };

    for (int i = 0;
         i < static_cast<int>(
             sizeof(columns) /
             sizeof(columns[0]));
         ++i)
    {
        LVCOLUMNW column{};
        column.mask =
            LVCF_TEXT |
            LVCF_WIDTH |
            LVCF_SUBITEM;
        column.pszText =
            const_cast<wchar_t*>(
                columns[i].title);
        column.cx =
            columns[i].width;
        column.iSubItem =
            i;

        ListView_InsertColumn(
            app.filterList,
            i,
            &column);
    }
}

LRESULT CALLBACK windowProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* create =
            reinterpret_cast<CREATESTRUCTW*>(
                lParam);

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(
                create->lpCreateParams));
    }

    App* app =
        appFrom(window);

    switch (message)
    {
    case WM_CREATE:
    {
        if (!app)
            return -1;

        app->window =
            window;

        NONCLIENTMETRICSW metrics{};
        metrics.cbSize =
            sizeof(metrics);

        if (SystemParametersInfoW(
                SPI_GETNONCLIENTMETRICS,
                sizeof(metrics),
                &metrics,
                0))
        {
            app->font =
                CreateFontIndirectW(
                    &metrics.lfMessageFont);

            LOGFONTW titleLogFont =
                metrics.lfMessageFont;

            titleLogFont.lfHeight =
                static_cast<LONG>(
                    titleLogFont.lfHeight *
                    1.45);

            titleLogFont.lfWeight =
                FW_SEMIBOLD;

            app->titleFont =
                CreateFontIndirectW(
                    &titleLogFont);
        }

        HINSTANCE instance =
            reinterpret_cast<HINSTANCE>(
                GetWindowLongPtrW(
                    window,
                    GWLP_HINSTANCE));

        HWND title =
            createControl(
                0,
                L"STATIC",
                L"InlineEQ ASIO",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                14,
                700,
                30,
                window,
                nullptr,
                instance);

        HWND backendLabel =
            createControl(
                0,
                L"STATIC",
                L"Audio backend",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                52,
                150,
                20,
                window,
                nullptr,
                instance);

        app->backendCombo =
            createControl(
                0,
                L"COMBOBOX",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    CBS_DROPDOWNLIST |
                    WS_VSCROLL,
                20,
                72,
                420,
                260,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kComboBackend)),
                instance);

        app->applyBackendButton =
            createControl(
                0,
                L"BUTTON",
                L"Apply backend",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                450,
                70,
                104,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonApplyBackend)),
                instance);

        app->refreshBackendButton =
            createControl(
                0,
                L"BUTTON",
                L"Refresh",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                564,
                70,
                82,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonRefreshBackend)),
                instance);

        app->configuredText =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                108,
                1170,
                20,
                window,
                nullptr,
                instance);

        app->runtimeText =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                132,
                1170,
                20,
                window,
                nullptr,
                instance);

        app->backendStateText =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                156,
                1170,
                24,
                window,
                nullptr,
                instance);

        HWND separator =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    SS_ETCHEDHORZ,
                20,
                187,
                1170,
                2,
                window,
                nullptr,
                instance);

        HWND presetLabel =
            createControl(
                0,
                L"STATIC",
                L"Preset",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                204,
                120,
                20,
                window,
                nullptr,
                instance);

        app->presetCombo =
            createControl(
                0,
                L"COMBOBOX",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    CBS_DROPDOWNLIST |
                    WS_VSCROLL,
                20,
                224,
                420,
                260,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kComboPreset)),
                instance);

        app->openPresetButton =
            createControl(
                0,
                L"BUTTON",
                L"Open...",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                450,
                222,
                82,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonOpenPreset)),
                instance);

        app->resetPresetButton =
            createControl(
                0,
                L"BUTTON",
                L"Reset edits",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                542,
                222,
                96,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonResetPreset)),
                instance);

        app->presetSummaryText =
            createControl(
                0,
                L"STATIC",
                L"Preset: none",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                260,
                1170,
                20,
                window,
                nullptr,
                instance);

        app->presetPathText =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    SS_PATHELLIPSIS,
                20,
                284,
                1170,
                20,
                window,
                nullptr,
                instance);

        app->filterList =
            createControl(
                WS_EX_CLIENTEDGE,
                WC_LISTVIEWW,
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    LVS_REPORT |
                    LVS_SINGLESEL |
                    LVS_SHOWSELALWAYS,
                20,
                318,
                520,
                286,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kListFilters)),
                instance);

        initializeFilterList(
            *app);

        HWND typeLabel =
            createControl(
                0,
                L"STATIC",
                L"Type",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                614,
                64,
                18,
                window,
                nullptr,
                instance);

        app->filterTypeCombo =
            createControl(
                0,
                L"COMBOBOX",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    CBS_DROPDOWNLIST,
                20,
                634,
                82,
                160,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kComboFilterType)),
                instance);

        SendMessageW(
            app->filterTypeCombo,
            CB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(
                L"PK"));
        SendMessageW(
            app->filterTypeCombo,
            CB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(
                L"LSC"));
        SendMessageW(
            app->filterTypeCombo,
            CB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(
                L"HSC"));

        HWND frequencyLabel =
            createControl(
                0,
                L"STATIC",
                L"Frequency Hz",
                WS_CHILD |
                    WS_VISIBLE,
                112,
                614,
                94,
                18,
                window,
                nullptr,
                instance);

        app->frequencyEdit =
            createControl(
                WS_EX_CLIENTEDGE,
                L"EDIT",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    ES_AUTOHSCROLL,
                112,
                634,
                104,
                24,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kEditFrequency)),
                instance);

        HWND gainLabel =
            createControl(
                0,
                L"STATIC",
                L"Gain dB",
                WS_CHILD |
                    WS_VISIBLE,
                226,
                614,
                72,
                18,
                window,
                nullptr,
                instance);

        app->gainEdit =
            createControl(
                WS_EX_CLIENTEDGE,
                L"EDIT",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    ES_AUTOHSCROLL,
                226,
                634,
                82,
                24,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kEditGain)),
                instance);

        HWND qLabel =
            createControl(
                0,
                L"STATIC",
                L"Q",
                WS_CHILD |
                    WS_VISIBLE,
                318,
                614,
                44,
                18,
                window,
                nullptr,
                instance);

        app->qEdit =
            createControl(
                WS_EX_CLIENTEDGE,
                L"EDIT",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    ES_AUTOHSCROLL,
                318,
                634,
                76,
                24,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kEditQ)),
                instance);

        app->updateBandButton =
            createControl(
                0,
                L"BUTTON",
                L"Update band",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                404,
                632,
                136,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonUpdateBand)),
                instance);

        HWND preampLabel =
            createControl(
                0,
                L"STATIC",
                L"Preamp dB",
                WS_CHILD |
                    WS_VISIBLE,
                20,
                672,
                80,
                18,
                window,
                nullptr,
                instance);

        app->preampEdit =
            createControl(
                WS_EX_CLIENTEDGE,
                L"EDIT",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    ES_AUTOHSCROLL,
                20,
                692,
                92,
                24,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kEditPreamp)),
                instance);

        app->updatePreampButton =
            createControl(
                0,
                L"BUTTON",
                L"Update preamp",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                122,
                690,
                118,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonUpdatePreamp)),
                instance);

        HWND plotLabel =
            createControl(
                0,
                L"STATIC",
                L"Modeled total response (preamp + filters) / drag band handles",
                WS_CHILD |
                    WS_VISIBLE,
                564,
                318,
                620,
                20,
                window,
                nullptr,
                instance);

        app->plotWindow =
            createControl(
                WS_EX_CLIENTEDGE,
                kPlotWindowClass,
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP,
                564,
                342,
                620,
                316,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        1301)),
                instance,
                app);

        app->plotRangeText =
            createControl(
                0,
                L"STATIC",
                L"20 Hz - 20 kHz (log)    vertical range -18 to +18 dB",
                WS_CHILD |
                    WS_VISIBLE,
                564,
                666,
                620,
                20,
                window,
                nullptr,
                instance);

        app->presetStatusText =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD |
                    WS_VISIBLE,
                260,
                692,
                924,
                24,
                window,
                nullptr,
                instance);

        app->localEditNotice =
            createControl(
                0,
                L"STATIC",
                L"Local preset edits only - not published to audio.",
                WS_CHILD |
                    WS_VISIBLE |
                    SS_CENTER,
                20,
                736,
                1164,
                24,
                window,
                nullptr,
                instance);

        const HWND controlsToFont[] = {
            title,
            backendLabel,
            app->backendCombo,
            app->applyBackendButton,
            app->refreshBackendButton,
            app->configuredText,
            app->runtimeText,
            app->backendStateText,
            separator,
            presetLabel,
            app->presetCombo,
            app->openPresetButton,
            app->resetPresetButton,
            app->presetSummaryText,
            app->presetPathText,
            app->filterList,
            typeLabel,
            app->filterTypeCombo,
            frequencyLabel,
            app->frequencyEdit,
            gainLabel,
            app->gainEdit,
            qLabel,
            app->qEdit,
            app->updateBandButton,
            preampLabel,
            app->preampEdit,
            app->updatePreampButton,
            plotLabel,
            app->plotRangeText,
            app->presetStatusText,
            app->localEditNotice
        };

        for (HWND control :
             controlsToFont)
        {
            setControlFont(
                control,
                control == title &&
                        app->titleFont
                    ? app->titleFont
                    : app->font);
        }

        EnableWindow(
            app->resetPresetButton,
            FALSE);

        reloadBackendState(
            *app,
            false);

        refreshPresetFiles(
            *app);

        return 0;
    }

    case WM_COMMAND:
        if (!app)
            break;

        if (LOWORD(wParam) ==
                kComboBackend &&
            HIWORD(wParam) ==
                CBN_SELCHANGE)
        {
            updateBackendState(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonApplyBackend &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            applyBackend(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonRefreshBackend &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            reloadBackendState(
                *app,
                true);
            return 0;
        }

        if (LOWORD(wParam) ==
                kComboPreset &&
            HIWORD(wParam) ==
                CBN_SELCHANGE)
        {
            loadPresetFromCombo(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonOpenPreset &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            openExternalPreset(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonResetPreset &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            resetPresetEdits(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonUpdateBand &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            applyBandEditors(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonUpdatePreamp &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            applyPreampEditor(*app);
            return 0;
        }
        break;

    case WM_NOTIFY:
        if (app)
        {
            const auto* header =
                reinterpret_cast<NMHDR*>(
                    lParam);

            if (header &&
                header->idFrom ==
                    static_cast<UINT_PTR>(
                        kListFilters) &&
                header->code ==
                    LVN_ITEMCHANGED)
            {
                const auto* changed =
                    reinterpret_cast<NMLISTVIEW*>(
                        lParam);

                if ((changed->uNewState &
                     LVIS_SELECTED) != 0 &&
                    changed->iItem >= 0)
                {
                    app->presetModel.selectFilter(
                        static_cast<std::size_t>(
                            changed->iItem));

                    updateBandEditors(*app);

                    InvalidateRect(
                        app->plotWindow,
                        nullptr,
                        FALSE);
                }

                return 0;
            }
        }
        break;

    case WM_DESTROY:
        if (app)
        {
            if (app->d2dFactory)
            {
                app->d2dFactory->Release();
                app->d2dFactory =
                    nullptr;
            }

            if (app->font)
            {
                DeleteObject(
                    app->font);
                app->font =
                    nullptr;
            }

            if (app->titleFont)
            {
                DeleteObject(
                    app->titleFont);
                app->titleFont =
                    nullptr;
            }
        }

        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(
        window,
        message,
        wParam,
        lParam);
}
} // namespace

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int showCommand)
{
    SetProcessDpiAwarenessContext(
        DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    INITCOMMONCONTROLSEX controls{};
    controls.dwSize =
        sizeof(controls);
    controls.dwICC =
        ICC_STANDARD_CLASSES |
        ICC_LISTVIEW_CLASSES;

    InitCommonControlsEx(
        &controls);

    WNDCLASSEXW plotClass{};
    plotClass.cbSize =
        sizeof(plotClass);
    plotClass.style =
        CS_HREDRAW |
        CS_VREDRAW;
    plotClass.lpfnWndProc =
        plotWindowProc;
    plotClass.hInstance =
        instance;
    plotClass.hCursor =
        LoadCursorW(
            nullptr,
            IDC_CROSS);
    plotClass.lpszClassName =
        kPlotWindowClass;

    if (!RegisterClassExW(
            &plotClass))
    {
        return 2;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize =
        sizeof(windowClass);
    windowClass.style =
        CS_HREDRAW |
        CS_VREDRAW;
    windowClass.lpfnWndProc =
        windowProc;
    windowClass.hInstance =
        instance;
    windowClass.hCursor =
        LoadCursorW(
            nullptr,
            IDC_ARROW);
    windowClass.hIcon =
        LoadIconW(
            nullptr,
            IDI_APPLICATION);
    windowClass.hbrBackground =
        reinterpret_cast<HBRUSH>(
            COLOR_WINDOW + 1);
    windowClass.lpszClassName =
        kWindowClass;
    windowClass.hIconSm =
        windowClass.hIcon;

    if (!RegisterClassExW(
            &windowClass))
    {
        return 3;
    }

    App app;

    if (FAILED(
            D2D1CreateFactory(
                D2D1_FACTORY_TYPE_SINGLE_THREADED,
                &app.d2dFactory)))
    {
        return 4;
    }

    HWND window =
        CreateWindowExW(
            0,
            kWindowClass,
            kWindowTitle,
            WS_OVERLAPPED |
                WS_CAPTION |
                WS_SYSMENU |
                WS_MINIMIZEBOX,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            1220,
            810,
            nullptr,
            nullptr,
            instance,
            &app);

    if (!window)
    {
        app.d2dFactory->Release();
        app.d2dFactory =
            nullptr;
        return 5;
    }

    ShowWindow(
        window,
        showCommand);

    UpdateWindow(
        window);

    MSG message{};
    while (GetMessageW(
               &message,
               nullptr,
               0,
               0) > 0)
    {
        if (!IsDialogMessageW(
                window,
                &message))
        {
            TranslateMessage(
                &message);

            DispatchMessageW(
                &message);
        }
    }

    return static_cast<int>(
        message.wParam);
}
