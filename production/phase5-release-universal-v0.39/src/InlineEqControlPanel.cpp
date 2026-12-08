#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>

#if defined(_MSC_VER)
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <string>
#include <utility>
#include <vector>

#include "BackendCatalog.h"
#include "BackendPanelClient.h"
#include "BypassClient.h"
#include "ControlPanelState.h"
#include "FilterCapacity.h"
#include "HeadroomAnalysis.h"
#include "InlineEqResource.h"
#include "LivePresetClient.h"
#include "PreviewClient.h"
#include "PreviewControl.h"
#include "PreviewLatencyPolicy.h"
#include "PresetEditorModel.h"
#include "PresetLoader.h"
#include "PresetPersistence.h"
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
constexpr int kButtonBypass = 1004;
constexpr int kButtonHardwarePanel = 1005;
constexpr int kComboPreviewLatency = 1006;

constexpr int kComboPreset = 1101;
constexpr int kButtonOpenPreset = 1102;
constexpr int kButtonResetPreset = 1103;
constexpr int kButtonSavePreset = 1104;
constexpr int kButtonPublishPreset = 1105;
constexpr int kButtonListen = 1106;

constexpr UINT_PTR kPreviewPublishTimerId = 2001;
constexpr UINT_PTR kBypassPollTimerId = 2002;
constexpr UINT_PTR kRuntimeUiPollTimerId = 2003;
constexpr UINT_PTR kBackendPanelForegroundTimerId = 2004;
constexpr UINT kBypassPollIntervalMs = 50;
constexpr UINT kRuntimeUiPollIntervalMs = 1000;
constexpr UINT kBackendPanelForegroundPollMs = 25;
constexpr ULONGLONG kBackendPanelForegroundTimeoutMs = 1500;

constexpr int kNativeFieldInsetDip = 3;
constexpr int kListHeaderHeightDip = 24;

constexpr int kListFilters = 1201;
constexpr int kComboFilterType = 1202;
constexpr int kEditFrequency = 1203;
constexpr int kEditGain = 1204;
constexpr int kEditQ = 1205;
constexpr int kButtonUpdateBand = 1206;
constexpr int kButtonAddBand = 1207;
constexpr int kButtonRemoveBand = 1208;
constexpr int kEditPreamp = 1210;
constexpr int kButtonUpdatePreamp = 1211;

struct PresetFileEntry
{
    std::wstring display;
    std::wstring path;
};

struct LivePublicationState
{
    bool serverAvailable = false;
    bool hasPublishedJson = false;

    InlineEqLivePresetClient::RequestResult lastResult =
        InlineEqLivePresetClient::RequestResult::Unavailable;

    std::uint64_t generation = 0;
    std::uint64_t sourceFnv1a64 = 0;
    double preampDb = 0.0;

    std::string publishedJson;
    std::wstring message;
    std::wstring error;
};

struct App
{
    HWND window = nullptr;

    HWND title = nullptr;
    HWND bypassButton = nullptr;
    HWND previewLatencyLabel = nullptr;
    HWND previewLatencyCombo = nullptr;
    HWND backendLabel = nullptr;
    HWND separator = nullptr;
    HWND presetLabel = nullptr;
    HWND typeLabel = nullptr;
    HWND frequencyLabel = nullptr;
    HWND gainLabel = nullptr;
    HWND qLabel = nullptr;
    HWND preampLabel = nullptr;
    HWND plotLabel = nullptr;

    HWND backendCombo = nullptr;
    HWND applyBackendButton = nullptr;
    HWND refreshBackendButton = nullptr;
    HWND hardwarePanelButton = nullptr;
    HWND configuredText = nullptr;
    HWND runtimeText = nullptr;
    HWND backendStateText = nullptr;

    HWND presetCombo = nullptr;
    HWND openPresetButton = nullptr;
    HWND resetPresetButton = nullptr;
    HWND savePresetButton = nullptr;
    HWND listenButton = nullptr;
    HWND publishPresetButton = nullptr;
    HWND presetSummaryText = nullptr;
    HWND presetPathText = nullptr;
    HWND presetStatusText = nullptr;
    HWND localEditNotice = nullptr;

    HWND filterList = nullptr;
    HWND filterTypeCombo = nullptr;
    HWND frequencyEdit = nullptr;
    HWND gainEdit = nullptr;
    HWND qEdit = nullptr;
    HWND updateBandButton = nullptr;
    HWND addBandButton = nullptr;
    HWND removeBandButton = nullptr;
    HWND preampEdit = nullptr;
    HWND updatePreampButton = nullptr;
    HWND plotWindow = nullptr;

    HFONT font = nullptr;
    HFONT titleFont = nullptr;

    bool darkMode = false;
    HBRUSH themeBackgroundBrush = nullptr;
    HBRUSH themeSurfaceBrush = nullptr;
    HBRUSH themeInputBrush = nullptr;
    HBRUSH themeButtonBrush = nullptr;
    HBRUSH themeButtonHotBrush = nullptr;
    HBRUSH themeButtonPressedBrush = nullptr;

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
    bool runtimeStreamActive = false;

    InlineEqControlPanelState::Evaluation backendEvaluation;
    InlineEqControlPanelState::HardwarePanelEvaluation
        hardwarePanelEvaluation;

    InlineEqBackendPanelClient::RequestResult
        backendPanelResult =
            InlineEqBackendPanelClient::RequestResult::Unavailable;
    InlineEqBackendPanelClient::State
        backendPanelState;

    DWORD backendPanelForegroundProcessId = 0;
    ULONGLONG backendPanelForegroundDeadline = 0;
    std::vector<HWND>
        backendPanelWindowsBefore;

    std::vector<PresetFileEntry> presetFiles;
    InlineEqPresetEditor::Model presetModel;
    std::wstring loadedPresetPath;

    LivePublicationState livePublication;
    std::wstring stagingPresetPath;

    InlineEqBypassClient::Result bypassResult =
        InlineEqBypassClient::Result::Unavailable;
    InlineEqBypassClient::State bypassState;

    InlineEqPreviewClient::RequestResult previewResult =
        InlineEqPreviewClient::RequestResult::Unavailable;
    InlineEqPreviewClient::State previewState;
    bool listenEnabled = false;
    bool previewDirty = false;
    unsigned previewPublishIntervalMs =
        InlineEqPreviewLatency::kDefaultIntervalMs;
    ULONGLONG previewLastSubmitTick = 0;
    HANDLE listenOwnerMutex = nullptr;
    std::wstring listenError;

    double plotSampleRate = kReferencePlotSampleRate;
    bool plotUsesRuntimeSampleRate = false;
    InlineEqPresetEditor::PlotRange plotRange;

    std::vector<InlineEqHeadroom::ResponsePoint> responsePoints;
    InlineEqHeadroom::AnalysisResult headroom;
    bool headroomValid = false;
    std::wstring responseError;

    int draggingFilter = -1;
    bool dragMoved = false;
    int wheelFilter = -1;
    int wheelDeltaRemainder = 0;

    ID2D1Factory* d2dFactory = nullptr;
    IDWriteFactory* dwriteFactory = nullptr;
    IDWriteTextFormat* frequencyTextFormat = nullptr;
    IDWriteTextFormat* gainTextFormat = nullptr;
};

void updateLivePublicationUi(
    App& app);

void refreshLivePublicationCapability(
    App& app);

void submitPreviewNow(
    App& app);

void schedulePreview(
    App& app);

void refreshBypassStatus(
    App& app);

void updateListenApplyUi(
    App& app);

struct PlotRect
{
    float left = 62.0f;
    float top = 16.0f;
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

struct DarkThemeColors
{
    COLORREF background = RGB(24, 24, 27);
    COLORREF surface = RGB(35, 35, 39);
    COLORREF input = RGB(29, 29, 33);
    COLORREF text = RGB(238, 238, 241);
    COLORREF disabledText = RGB(137, 137, 145);
    COLORREF border = RGB(74, 74, 82);
    COLORREF focusBorder = RGB(104, 104, 116);
    COLORREF button = RGB(45, 45, 50);
    COLORREF buttonHot = RGB(56, 56, 62);
    COLORREF buttonPressed = RGB(66, 66, 73);
    COLORREF selection = RGB(238, 238, 241);
    COLORREF selectionText = RGB(29, 29, 33);
};

struct LightThemeColors
{
    COLORREF button = RGB(246, 247, 248);
    COLORREF buttonHot = RGB(229, 236, 243);
    COLORREF buttonPressed = RGB(210, 222, 233);
    COLORREF buttonBorder = RGB(181, 187, 193);
    COLORREF accent = RGB(67, 94, 121);
    COLORREF selection = RGB(221, 230, 239);
    COLORREF selectionText = RGB(31, 43, 56);
};

constexpr wchar_t kThemeHotProperty[] =
    L"InlineEqThemeHot";

DarkThemeColors darkThemeColors()
{
    return DarkThemeColors{};
}

LightThemeColors lightThemeColors()
{
    return LightThemeColors{};
}

void deleteBrush(HBRUSH& brush)
{
    if (brush)
    {
        DeleteObject(brush);
        brush = nullptr;
    }
}

void rebuildThemeBrushes(App& app)
{
    deleteBrush(app.themeBackgroundBrush);
    deleteBrush(app.themeSurfaceBrush);
    deleteBrush(app.themeInputBrush);
    deleteBrush(app.themeButtonBrush);
    deleteBrush(app.themeButtonHotBrush);
    deleteBrush(app.themeButtonPressedBrush);

    if (!app.darkMode)
        return;

    const DarkThemeColors colors =
        darkThemeColors();

    app.themeBackgroundBrush =
        CreateSolidBrush(colors.background);
    app.themeSurfaceBrush =
        CreateSolidBrush(colors.surface);
    app.themeInputBrush =
        CreateSolidBrush(colors.input);
    app.themeButtonBrush =
        CreateSolidBrush(colors.button);
    app.themeButtonHotBrush =
        CreateSolidBrush(colors.buttonHot);
    app.themeButtonPressedBrush =
        CreateSolidBrush(colors.buttonPressed);
}

bool highContrastEnabled()
{
    HIGHCONTRASTW contrast{};
    contrast.cbSize =
        sizeof(contrast);

    return
        SystemParametersInfoW(
            SPI_GETHIGHCONTRAST,
            sizeof(contrast),
            &contrast,
            0) &&
        (contrast.dwFlags &
         HCF_HIGHCONTRASTON) != 0;
}

bool systemPrefersDarkApps()
{
    // Do not impose the custom neutral palette over a Windows contrast theme.
    if (highContrastEnabled())
        return false;

    DWORD appsUseLightTheme = 1;
    DWORD size =
        sizeof(appsUseLightTheme);

    const LSTATUS result =
        RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme",
            RRF_RT_REG_DWORD,
            nullptr,
            &appsUseLightTheme,
            &size);

    if (result != ERROR_SUCCESS)
        return false;

    return appsUseLightTheme == 0;
}

void setClientEdgeForTheme(
    HWND control,
    bool dark)
{
    if (!control)
        return;

    LONG_PTR style =
        GetWindowLongPtrW(
            control,
            GWL_STYLE);

    LONG_PTR exStyle =
        GetWindowLongPtrW(
            control,
            GWL_EXSTYLE);

    const LONG_PTR newStyle =
        dark
            ? style | WS_BORDER
            : style & ~static_cast<LONG_PTR>(
                  WS_BORDER);

    const LONG_PTR newExStyle =
        dark
            ? exStyle &
                  ~static_cast<LONG_PTR>(
                      WS_EX_CLIENTEDGE)
            : exStyle |
                  WS_EX_CLIENTEDGE;

    if (newStyle == style &&
        newExStyle == exStyle)
    {
        return;
    }

    SetWindowLongPtrW(
        control,
        GWL_STYLE,
        newStyle);

    SetWindowLongPtrW(
        control,
        GWL_EXSTYLE,
        newExStyle);

    SetWindowPos(
        control,
        nullptr,
        0,
        0,
        0,
        0,
        SWP_NOMOVE |
            SWP_NOSIZE |
            SWP_NOZORDER |
            SWP_NOACTIVATE |
            SWP_FRAMECHANGED);
}

void drawDarkButton(
    App& app,
    HWND button)
{
    PAINTSTRUCT paint{};
    HDC dc =
        BeginPaint(
            button,
            &paint);

    RECT rect{};
    GetClientRect(
        button,
        &rect);

    const DarkThemeColors colors =
        darkThemeColors();

    const bool enabled =
        IsWindowEnabled(button) != FALSE;

    const LRESULT buttonState =
        SendMessageW(
            button,
            BM_GETSTATE,
            0,
            0);

    const bool pressed =
        (buttonState & BST_PUSHED) != 0;
    const bool checked =
        (buttonState & BST_CHECKED) != 0;

    const bool hot =
        GetPropW(
            button,
            kThemeHotProperty) !=
        nullptr;

    HBRUSH background =
        (pressed || checked)
            ? app.themeButtonPressedBrush
            : hot
                  ? app.themeButtonHotBrush
                  : app.themeButtonBrush;

    FillRect(
        dc,
        &rect,
        background
            ? background
            : app.themeSurfaceBrush);

    HBRUSH borderBrush =
        CreateSolidBrush(
            colors.border);
    FrameRect(
        dc,
        &rect,
        borderBrush);
    DeleteObject(
        borderBrush);

    wchar_t text[256]{};
    GetWindowTextW(
        button,
        text,
        static_cast<int>(
            std::size(text)));

    HFONT font =
        reinterpret_cast<HFONT>(
            SendMessageW(
                button,
                WM_GETFONT,
                0,
                0));

    HGDIOBJ oldFont =
        font
            ? SelectObject(
                  dc,
                  font)
            : nullptr;

    SetBkMode(
        dc,
        TRANSPARENT);

    SetTextColor(
        dc,
        enabled
            ? colors.text
            : colors.disabledText);

    DrawTextW(
        dc,
        text,
        -1,
        &rect,
        DT_CENTER |
            DT_VCENTER |
            DT_SINGLELINE |
            DT_NOPREFIX);

    if (oldFont)
        SelectObject(
            dc,
            oldFont);

    EndPaint(
        button,
        &paint);
}

void drawLightButton(
    App& app,
    HWND button)
{
    PAINTSTRUCT paint{};
    HDC dc =
        BeginPaint(
            button,
            &paint);

    RECT rect{};
    GetClientRect(
        button,
        &rect);

    const LightThemeColors colors =
        lightThemeColors();

    const bool enabled =
        IsWindowEnabled(button) != FALSE;

    const LRESULT buttonState =
        SendMessageW(
            button,
            BM_GETSTATE,
            0,
            0);

    const bool pressed =
        (buttonState & BST_PUSHED) != 0;
    const bool checked =
        (buttonState & BST_CHECKED) != 0;

    const bool hot =
        GetPropW(
            button,
            kThemeHotProperty) !=
        nullptr;

    COLORREF background =
        colors.button;

    if (enabled)
    {
        if (pressed || checked)
            background =
                colors.buttonPressed;
        else if (hot)
            background =
                colors.buttonHot;
    }

    HBRUSH backgroundBrush =
        CreateSolidBrush(
            background);

    FillRect(
        dc,
        &rect,
        backgroundBrush);

    DeleteObject(
        backgroundBrush);

    const COLORREF border =
        enabled &&
        (pressed ||
         hot)
            ? colors.accent
            : colors.buttonBorder;

    HBRUSH borderBrush =
        CreateSolidBrush(
            border);

    FrameRect(
        dc,
        &rect,
        borderBrush);

    DeleteObject(
        borderBrush);

    wchar_t text[256]{};

    GetWindowTextW(
        button,
        text,
        static_cast<int>(
            std::size(text)));

    HFONT font =
        reinterpret_cast<HFONT>(
            SendMessageW(
                button,
                WM_GETFONT,
                0,
                0));

    HGDIOBJ oldFont =
        font
            ? SelectObject(
                  dc,
                  font)
            : nullptr;

    SetBkMode(
        dc,
        TRANSPARENT);

    SetTextColor(
        dc,
        enabled
            ? GetSysColor(
                  COLOR_BTNTEXT)
            : GetSysColor(
                  COLOR_GRAYTEXT));

    DrawTextW(
        dc,
        text,
        -1,
        &rect,
        DT_CENTER |
            DT_VCENTER |
            DT_SINGLELINE |
            DT_NOPREFIX);

    if (oldFont)
    {
        SelectObject(
            dc,
            oldFont);
    }

    EndPaint(
        button,
        &paint);
}

void drawBypassSwitch(
    App& app,
    HWND button)
{
    PAINTSTRUCT paint{};
    HDC dc =
        BeginPaint(
            button,
            &paint);

    RECT rect{};
    GetClientRect(
        button,
        &rect);

    const bool enabled =
        IsWindowEnabled(button) != FALSE;

    const bool requestedOn =
        app.bypassState.requestedEnabled;

    const bool appliedOn =
        app.bypassState.appliedEnabled;

    const bool pending =
        enabled &&
        requestedOn != appliedOn;

    const bool hot =
        GetPropW(
            button,
            kThemeHotProperty) !=
        nullptr;

    COLORREF inactiveBackground = RGB(45, 45, 50);
    COLORREF inactiveText = RGB(137, 137, 145);
    COLORREF activeBackground = RGB(238, 238, 241);
    COLORREF activeText = RGB(29, 29, 33);
    COLORREF border = RGB(74, 74, 82);
    COLORREF pendingBorder = RGB(150, 150, 160);

    if (!app.darkMode)
    {
        const LightThemeColors colors =
            lightThemeColors();

        inactiveBackground =
            colors.button;
        inactiveText =
            enabled
                ? RGB(104, 110, 117)
                : GetSysColor(
                      COLOR_GRAYTEXT);
        activeBackground =
            enabled
                ? colors.accent
                : colors.buttonPressed;
        activeText =
            enabled
                ? RGB(255, 255, 255)
                : GetSysColor(
                      COLOR_GRAYTEXT);
        border =
            colors.buttonBorder;
        pendingBorder =
            colors.accent;
    }
    else if (!enabled)
    {
        inactiveText =
            darkThemeColors().disabledText;
        activeBackground =
            darkThemeColors().buttonPressed;
        activeText =
            darkThemeColors().disabledText;
    }

    if (enabled &&
        hot &&
        !pending)
    {
        border =
            app.darkMode
                ? darkThemeColors().focusBorder
                : lightThemeColors().accent;
    }

    const int width =
        rect.right -
        rect.left;

    const int height =
        rect.bottom -
        rect.top;

    const int radius =
        std::max(
            4,
            height / 2);

    HBRUSH inactiveBrush =
        CreateSolidBrush(
            inactiveBackground);

    HPEN borderPen =
        CreatePen(
            PS_SOLID,
            1,
            pending
                ? pendingBorder
                : border);

    HGDIOBJ oldBrush =
        SelectObject(
            dc,
            inactiveBrush);

    HGDIOBJ oldPen =
        SelectObject(
            dc,
            borderPen);

    RoundRect(
        dc,
        rect.left,
        rect.top,
        rect.right,
        rect.bottom,
        radius,
        radius);

    RECT leftRect =
        rect;
    leftRect.right =
        rect.left +
        width / 2;

    RECT rightRect =
        rect;
    rightRect.left =
        leftRect.right;

    HRGN capsuleRegion =
        CreateRoundRectRgn(
            rect.left,
            rect.top,
            rect.right + 1,
            rect.bottom + 1,
            radius,
            radius);

    HRGN activeHalfRegion =
        CreateRectRgnIndirect(
            requestedOn
                ? &leftRect
                : &rightRect);

    CombineRgn(
        activeHalfRegion,
        activeHalfRegion,
        capsuleRegion,
        RGN_AND);

    HBRUSH activeBrush =
        CreateSolidBrush(
            activeBackground);

    FillRgn(
        dc,
        activeHalfRegion,
        activeBrush);

    DeleteObject(
        activeBrush);
    DeleteObject(
        activeHalfRegion);
    DeleteObject(
        capsuleRegion);

    const int dividerX =
        leftRect.right;

    HPEN dividerPen =
        CreatePen(
            PS_SOLID,
            1,
            border);

    SelectObject(
        dc,
        dividerPen);

    MoveToEx(
        dc,
        dividerX,
        rect.top + 4,
        nullptr);

    LineTo(
        dc,
        dividerX,
        rect.bottom - 4);

    HFONT font =
        reinterpret_cast<HFONT>(
            SendMessageW(
                button,
                WM_GETFONT,
                0,
                0));

    HGDIOBJ oldFont =
        font
            ? SelectObject(
                  dc,
                  font)
            : nullptr;

    SetBkMode(
        dc,
        TRANSPARENT);

    SetTextColor(
        dc,
        requestedOn
            ? activeText
            : inactiveText);

    DrawTextW(
        dc,
        L"ON",
        -1,
        &leftRect,
        DT_CENTER |
            DT_VCENTER |
            DT_SINGLELINE |
            DT_NOPREFIX);

    SetTextColor(
        dc,
        requestedOn
            ? inactiveText
            : activeText);

    DrawTextW(
        dc,
        L"OFF",
        -1,
        &rightRect,
        DT_CENTER |
            DT_VCENTER |
            DT_SINGLELINE |
            DT_NOPREFIX);

    if (pending)
    {
        const int centerX =
            rect.left +
            width / 2;

        const int centerY =
            rect.top +
            height / 2;

        HBRUSH pendingBrush =
            CreateSolidBrush(
                pendingBorder);

        HGDIOBJ oldPendingBrush =
            SelectObject(
                dc,
                pendingBrush);

        HPEN pendingPen =
            CreatePen(
                PS_NULL,
                0,
                pendingBorder);

        HGDIOBJ oldPendingPen =
            SelectObject(
                dc,
                pendingPen);

        Ellipse(
            dc,
            centerX - 2,
            centerY - 2,
            centerX + 3,
            centerY + 3);

        SelectObject(
            dc,
            oldPendingPen);

        SelectObject(
            dc,
            oldPendingBrush);

        DeleteObject(
            pendingPen);

        DeleteObject(
            pendingBrush);
    }

    if (oldFont)
    {
        SelectObject(
            dc,
            oldFont);
    }

    SelectObject(
        dc,
        oldPen);

    SelectObject(
        dc,
        oldBrush);

    DeleteObject(
        dividerPen);

    DeleteObject(
        borderPen);

    DeleteObject(
        inactiveBrush);

    EndPaint(
        button,
        &paint);
}

LRESULT CALLBACK themedButtonSubclassProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR subclassId,
    DWORD_PTR referenceData)
{
    App* app =
        reinterpret_cast<App*>(
            referenceData);

    if (!app)
    {
        if (message == WM_NCDESTROY)
        {
            RemovePropW(
                window,
                kThemeHotProperty);
            RemoveWindowSubclass(
                window,
                themedButtonSubclassProc,
                subclassId);
        }

        return DefSubclassProc(
            window,
            message,
            wParam,
            lParam);
    }

    switch (message)
    {
    case WM_MOUSEMOVE:
        if (!GetPropW(
                window,
                kThemeHotProperty))
        {
            SetPropW(
                window,
                kThemeHotProperty,
                reinterpret_cast<HANDLE>(
                    static_cast<INT_PTR>(1)));

            TRACKMOUSEEVENT track{};
            track.cbSize =
                sizeof(track);
            track.dwFlags =
                TME_LEAVE;
            track.hwndTrack =
                window;
            TrackMouseEvent(
                &track);

            InvalidateRect(
                window,
                nullptr,
                FALSE);
        }
        break;

    case WM_MOUSELEAVE:
        RemovePropW(
            window,
            kThemeHotProperty);
        InvalidateRect(
            window,
            nullptr,
            FALSE);
        return 0;

    case WM_PAINT:
        if (window ==
            app->bypassButton)
        {
            drawBypassSwitch(
                *app,
                window);
        }
        else if (app->darkMode)
        {
            drawDarkButton(
                *app,
                window);
        }
        else
        {
            drawLightButton(
                *app,
                window);
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_ENABLE:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(
            window,
            nullptr,
            FALSE);
        break;

    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    {
        const LRESULT result =
            DefSubclassProc(
                window,
                message,
                wParam,
                lParam);

        InvalidateRect(
            window,
            nullptr,
            FALSE);
        return result;
    }

    case WM_NCDESTROY:
        RemovePropW(
            window,
            kThemeHotProperty);
        RemoveWindowSubclass(
            window,
            themedButtonSubclassProc,
            subclassId);
        break;
    }

    return DefSubclassProc(
        window,
        message,
        wParam,
        lParam);
}

void drawThemedCombo(
    App& app,
    HWND combo)
{
    PAINTSTRUCT paint{};
    HDC dc =
        BeginPaint(
            combo,
            &paint);

    RECT rect{};
    GetClientRect(
        combo,
        &rect);

    const DarkThemeColors darkColors =
        darkThemeColors();

    const COLORREF backgroundColor =
        app.darkMode
            ? darkColors.input
            : GetSysColor(
                  COLOR_WINDOW);

    const COLORREF textColor =
        IsWindowEnabled(combo)
            ? (app.darkMode
                   ? darkColors.text
                   : GetSysColor(
                         COLOR_WINDOWTEXT))
            : (app.darkMode
                   ? darkColors.disabledText
                   : GetSysColor(
                         COLOR_GRAYTEXT));

    const COLORREF neutralBorder =
        app.darkMode
            ? darkColors.border
            : GetSysColor(
                  COLOR_3DSHADOW);

    const COLORREF focusBorder =
        app.darkMode
            ? darkColors.focusBorder
            : GetSysColor(
                  COLOR_BTNSHADOW);

    HBRUSH backgroundBrush =
        CreateSolidBrush(
            backgroundColor);

    FillRect(
        dc,
        &rect,
        backgroundBrush);

    DeleteObject(
        backgroundBrush);

    const bool focused =
        GetFocus() == combo;

    HBRUSH borderBrush =
        CreateSolidBrush(
            focused
                ? focusBorder
                : neutralBorder);

    FrameRect(
        dc,
        &rect,
        borderBrush);

    DeleteObject(
        borderBrush);

    const UINT dpiValue =
        GetDpiForWindow(
            combo);

    const int arrowWidth =
        MulDiv(
            24,
            dpiValue != 0
                ? static_cast<int>(
                      dpiValue)
                : 96,
            96);

    RECT textRect =
        rect;
    textRect.left +=
        MulDiv(
            7,
            dpiValue != 0
                ? static_cast<int>(
                      dpiValue)
                : 96,
            96);
    textRect.right -=
        arrowWidth +
        4;

    const int textLength =
        GetWindowTextLengthW(
            combo);

    std::wstring text(
        static_cast<std::size_t>(
            std::max(
                0,
                textLength)) +
            1,
        L'\0');

    const int copied =
        GetWindowTextW(
            combo,
            text.data(),
            static_cast<int>(
                text.size()));

    text.resize(
        static_cast<std::size_t>(
            std::max(
                0,
                copied)));

    HFONT font =
        reinterpret_cast<HFONT>(
            SendMessageW(
                combo,
                WM_GETFONT,
                0,
                0));

    HGDIOBJ oldFont =
        font
            ? SelectObject(
                  dc,
                  font)
            : nullptr;

    SetBkMode(
        dc,
        TRANSPARENT);

    SetTextColor(
        dc,
        textColor);

    DrawTextW(
        dc,
        text.c_str(),
        static_cast<int>(
            text.size()),
        &textRect,
        DT_LEFT |
            DT_VCENTER |
            DT_SINGLELINE |
            DT_END_ELLIPSIS |
            DT_NOPREFIX);

    if (oldFont)
        SelectObject(
            dc,
            oldFont);

    const int arrowCenterX =
        rect.right -
        arrowWidth / 2;

    const int arrowCenterY =
        (rect.top +
         rect.bottom) /
        2;

    HPEN pen =
        CreatePen(
            PS_SOLID,
            1,
            textColor);

    HGDIOBJ oldPen =
        SelectObject(
            dc,
            pen);

    MoveToEx(
        dc,
        arrowCenterX - 4,
        arrowCenterY - 2,
        nullptr);
    LineTo(
        dc,
        arrowCenterX,
        arrowCenterY + 2);
    LineTo(
        dc,
        arrowCenterX + 4,
        arrowCenterY - 2);

    SelectObject(
        dc,
        oldPen);

    DeleteObject(
        pen);

    EndPaint(
        combo,
        &paint);
}

void drawComboListNeutralFrame(
    App& app,
    HWND listWindow)
{
    HDC dc =
        GetWindowDC(
            listWindow);

    if (!dc)
        return;

    RECT rect{};
    GetWindowRect(
        listWindow,
        &rect);

    OffsetRect(
        &rect,
        -rect.left,
        -rect.top);

    const COLORREF borderColor =
        app.darkMode
            ? darkThemeColors().border
            : GetSysColor(
                  COLOR_3DSHADOW);

    HBRUSH borderBrush =
        CreateSolidBrush(
            borderColor);

    FrameRect(
        dc,
        &rect,
        borderBrush);

    DeleteObject(
        borderBrush);

    ReleaseDC(
        listWindow,
        dc);
}

LRESULT CALLBACK themedComboListSubclassProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR subclassId,
    DWORD_PTR referenceData)
{
    App* app =
        reinterpret_cast<App*>(
            referenceData);

    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(
            window,
            themedComboListSubclassProc,
            subclassId);
    }

    switch (message)
    {
    case WM_NCPAINT:
    case WM_NCACTIVATE:
    {
        const LRESULT result =
            DefSubclassProc(
                window,
                message,
                wParam,
                lParam);

        if (app)
        {
            drawComboListNeutralFrame(
                *app,
                window);
        }

        return result;
    }

    case WM_SHOWWINDOW:
    {
        const LRESULT result =
            DefSubclassProc(
                window,
                message,
                wParam,
                lParam);

        if (app &&
            wParam)
        {
            RedrawWindow(
                window,
                nullptr,
                nullptr,
                RDW_INVALIDATE |
                    RDW_FRAME |
                    RDW_UPDATENOW);
        }

        return result;
    }
    }

    return DefSubclassProc(
        window,
        message,
        wParam,
        lParam);
}

HWND comboListWindow(
    HWND combo)
{
    COMBOBOXINFO info{};
    info.cbSize =
        sizeof(info);

    if (!combo ||
        !GetComboBoxInfo(
            combo,
            &info))
    {
        return nullptr;
    }

    return info.hwndList;
}

struct SelectionColors
{
    COLORREF background = RGB(0, 0, 0);
    COLORREF text = RGB(255, 255, 255);
};

SelectionColors editorSelectionColors(
    const App& app)
{
    if (app.darkMode)
    {
        const DarkThemeColors colors =
            darkThemeColors();

        return {
            colors.selection,
            colors.selectionText
        };
    }

    const LightThemeColors colors =
        lightThemeColors();

    return {
        colors.selection,
        colors.selectionText
    };
}

bool isEditorComboId(
    UINT controlId)
{
    return
        controlId ==
            static_cast<UINT>(
                kComboBackend) ||
        controlId ==
            static_cast<UINT>(
                kComboPreset) ||
        controlId ==
            static_cast<UINT>(
                kComboPreviewLatency) ||
        controlId ==
            static_cast<UINT>(
                kComboFilterType);
}

void drawEditorComboItem(
    App& app,
    const DRAWITEMSTRUCT& draw)
{
    if (draw.CtlType != ODT_COMBOBOX ||
        !draw.hwndItem)
    {
        return;
    }

    RECT rect =
        draw.rcItem;

    const bool selectionField =
        (draw.itemState &
         ODS_COMBOBOXEDIT) != 0;

    const bool selected =
        !selectionField &&
        (draw.itemState &
         ODS_SELECTED) != 0;

    const bool disabled =
        (draw.itemState &
         ODS_DISABLED) != 0 ||
        IsWindowEnabled(
            draw.hwndItem) == FALSE;

    COLORREF background =
        app.darkMode
            ? darkThemeColors().input
            : GetSysColor(
                  COLOR_WINDOW);

    COLORREF textColor =
        app.darkMode
            ? darkThemeColors().text
            : GetSysColor(
                  COLOR_WINDOWTEXT);

    if (disabled)
    {
        textColor =
            app.darkMode
                ? darkThemeColors().disabledText
                : GetSysColor(
                      COLOR_GRAYTEXT);
    }
    else if (selected)
    {
        const SelectionColors selection =
            editorSelectionColors(app);

        background =
            selection.background;
        textColor =
            selection.text;
    }

    HBRUSH backgroundBrush =
        CreateSolidBrush(
            background);

    FillRect(
        draw.hDC,
        &rect,
        backgroundBrush);

    DeleteObject(
        backgroundBrush);

    int item =
        static_cast<int>(
            draw.itemID);

    if (item < 0)
    {
        item =
            static_cast<int>(
                SendMessageW(
                    draw.hwndItem,
                    CB_GETCURSEL,
                    0,
                    0));
    }

    std::wstring text;

    if (item >= 0)
    {
        const LRESULT length =
            SendMessageW(
                draw.hwndItem,
                CB_GETLBTEXTLEN,
                static_cast<WPARAM>(
                    item),
                0);

        if (length >= 0)
        {
            text.resize(
                static_cast<std::size_t>(
                    length) +
                1);

            const LRESULT copied =
                SendMessageW(
                    draw.hwndItem,
                    CB_GETLBTEXT,
                    static_cast<WPARAM>(
                        item),
                    reinterpret_cast<LPARAM>(
                        text.data()));

            if (copied >= 0)
            {
                text.resize(
                    static_cast<std::size_t>(
                        copied));
            }
            else
            {
                text.clear();
            }
        }
    }

    HFONT font =
        reinterpret_cast<HFONT>(
            SendMessageW(
                draw.hwndItem,
                WM_GETFONT,
                0,
                0));

    HGDIOBJ oldFont =
        font
            ? SelectObject(
                  draw.hDC,
                  font)
            : nullptr;

    SetBkMode(
        draw.hDC,
        TRANSPARENT);

    SetTextColor(
        draw.hDC,
        textColor);

    RECT textRect =
        rect;
    textRect.left +=
        6;
    textRect.right -=
        4;

    DrawTextW(
        draw.hDC,
        text.c_str(),
        static_cast<int>(
            text.size()),
        &textRect,
        DT_LEFT |
            DT_VCENTER |
            DT_SINGLELINE |
            DT_END_ELLIPSIS |
            DT_NOPREFIX);

    if (oldFont)
    {
        SelectObject(
            draw.hDC,
            oldFont);
    }

    // The popup selection itself is the focus cue. Avoid XOR/accent focus
    // rectangles so the editor keeps one monochrome selection language.
}

LRESULT CALLBACK themedComboSubclassProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR subclassId,
    DWORD_PTR referenceData)
{
    App* app =
        reinterpret_cast<App*>(
            referenceData);

    if (!app)
    {
        if (message == WM_NCDESTROY)
        {
            RemoveWindowSubclass(
                window,
                themedComboSubclassProc,
                subclassId);
        }

        return DefSubclassProc(
            window,
            message,
            wParam,
            lParam);
    }

    switch (message)
    {
    case WM_PAINT:
        drawThemedCombo(
            *app,
            window);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_ENABLE:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case CB_SETCURSEL:
    {
        const LRESULT result =
            DefSubclassProc(
                window,
                message,
                wParam,
                lParam);

        InvalidateRect(
            window,
            nullptr,
            FALSE);
        return result;
    }

    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    {
        const LRESULT result =
            DefSubclassProc(
                window,
                message,
                wParam,
                lParam);

        InvalidateRect(
            window,
            nullptr,
            FALSE);
        return result;
    }

    case WM_NCDESTROY:
        RemoveWindowSubclass(
            window,
            themedComboSubclassProc,
            subclassId);
        break;
    }

    return DefSubclassProc(
        window,
        message,
        wParam,
        lParam);
}

void drawThemedStaticBand(
    App& app,
    HWND control)
{
    PAINTSTRUCT paint{};
    HDC dc =
        BeginPaint(
            control,
            &paint);

    RECT rect{};
    GetClientRect(
        control,
        &rect);

    const bool isTitle =
        control == app.title;

    HBRUSH background =
        isTitle
            ? (app.darkMode
                   ? app.themeBackgroundBrush
                   : GetSysColorBrush(
                         COLOR_WINDOW))
            : (app.darkMode
                   ? app.themeSurfaceBrush
                   : GetSysColorBrush(
                         COLOR_3DFACE));

    FillRect(
        dc,
        &rect,
        background);

    const COLORREF textColor =
        app.darkMode
            ? darkThemeColors().text
            : GetSysColor(
                  COLOR_WINDOWTEXT);

    SetTextColor(
        dc,
        textColor);

    SetBkMode(
        dc,
        TRANSPARENT);

    HFONT font =
        reinterpret_cast<HFONT>(
            SendMessageW(
                control,
                WM_GETFONT,
                0,
                0));

    HGDIOBJ oldFont =
        font
            ? SelectObject(
                  dc,
                  font)
            : nullptr;

    const int length =
        GetWindowTextLengthW(
            control);

    std::wstring text(
        static_cast<std::size_t>(
            std::max(
                0,
                length)) +
            1,
        L'\0');

    const int copied =
        GetWindowTextW(
            control,
            text.data(),
            static_cast<int>(
                text.size()));

    text.resize(
        static_cast<std::size_t>(
            std::max(
                0,
                copied)));

    const UINT dpi =
        GetDpiForWindow(
            control);

    const int inset =
        MulDiv(
            6,
            dpi != 0
                ? static_cast<int>(
                      dpi)
                : 96,
            96);

    RECT textRect =
        rect;

    const LONG_PTR style =
        GetWindowLongPtrW(
            control,
            GWL_STYLE);

    const bool centered =
        (style &
         SS_TYPEMASK) ==
        SS_CENTER;

    if (!centered)
    {
        textRect.left +=
            inset;
        textRect.right -=
            inset;
    }

    UINT format =
        DT_SINGLELINE |
        DT_VCENTER |
        DT_NOPREFIX;

    if (centered)
    {
        format |=
            DT_CENTER;
    }
    else
    {
        format |=
            DT_LEFT;

        if ((style &
             SS_PATHELLIPSIS) != 0)
        {
            format |=
                DT_PATH_ELLIPSIS;
        }
        else
        {
            format |=
                DT_END_ELLIPSIS;
        }
    }

    DrawTextW(
        dc,
        text.c_str(),
        static_cast<int>(
            text.size()),
        &textRect,
        format);

    if (oldFont)
    {
        SelectObject(
            dc,
            oldFont);
    }

    EndPaint(
        control,
        &paint);
}

LRESULT CALLBACK themedStaticBandSubclassProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR subclassId,
    DWORD_PTR referenceData)
{
    App* app =
        reinterpret_cast<App*>(
            referenceData);

    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(
            window,
            themedStaticBandSubclassProc,
            subclassId);
    }

    if (app &&
        message == WM_PAINT)
    {
        drawThemedStaticBand(
            *app,
            window);
        return 0;
    }

    if (message == WM_ERASEBKGND)
        return 1;

    if (message == WM_SETTEXT)
    {
        const LRESULT result =
            DefSubclassProc(
                window,
                message,
                wParam,
                lParam);

        InvalidateRect(
            window,
            nullptr,
            FALSE);

        return result;
    }

    return DefSubclassProc(
        window,
        message,
        wParam,
        lParam);
}

LRESULT CALLBACK themedHeaderSubclassProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR subclassId,
    DWORD_PTR referenceData)
{
    App* app =
        reinterpret_cast<App*>(
            referenceData);

    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(
            window,
            themedHeaderSubclassProc,
            subclassId);
    }

    if (message == HDM_LAYOUT &&
        lParam != 0)
    {
        const LRESULT result =
            DefSubclassProc(
                window,
                message,
                wParam,
                lParam);

        auto* layout =
            reinterpret_cast<HDLAYOUT*>(
                lParam);

        if (layout &&
            layout->prc &&
            layout->pwpos)
        {
            const UINT dpi =
                GetDpiForWindow(
                    window);

            const int height =
                MulDiv(
                    kListHeaderHeightDip,
                    static_cast<int>(
                        dpi),
                    96);

            layout->pwpos->cy =
                height;
            layout->prc->top =
                layout->pwpos->y +
                height;
        }

        return result;
    }

    if (app &&
        app->darkMode &&
        message == WM_PAINT)
    {
        PAINTSTRUCT paint{};
        HDC dc =
            BeginPaint(
                window,
                &paint);

        RECT client{};
        GetClientRect(
            window,
            &client);

        FillRect(
            dc,
            &client,
            app->themeSurfaceBrush);

        const DarkThemeColors colors =
            darkThemeColors();

        HFONT font =
            reinterpret_cast<HFONT>(
                SendMessageW(
                    window,
                    WM_GETFONT,
                    0,
                    0));

        HGDIOBJ oldFont =
            font
                ? SelectObject(
                      dc,
                      font)
                : nullptr;

        SetBkMode(
            dc,
            TRANSPARENT);
        SetTextColor(
            dc,
            colors.text);

        const int count =
            Header_GetItemCount(
                window);

        for (int i = 0;
             i < count;
             ++i)
        {
            RECT rect{};
            if (!Header_GetItemRect(
                    window,
                    i,
                    &rect))
            {
                continue;
            }

            wchar_t text[128]{};
            HDITEMW item{};
            item.mask =
                HDI_TEXT;
            item.pszText =
                text;
            item.cchTextMax =
                static_cast<int>(
                    std::size(text));

            Header_GetItem(
                window,
                i,
                &item);

            RECT textRect =
                rect;
            textRect.left +=
                6;
            textRect.right -=
                4;

            DrawTextW(
                dc,
                text,
                -1,
                &textRect,
                DT_LEFT |
                    DT_VCENTER |
                    DT_SINGLELINE |
                    DT_END_ELLIPSIS |
                    DT_NOPREFIX);

            HPEN pen =
                CreatePen(
                    PS_SOLID,
                    1,
                    colors.border);

            HGDIOBJ oldPen =
                SelectObject(
                    dc,
                    pen);

            MoveToEx(
                dc,
                rect.right - 1,
                rect.top,
                nullptr);
            LineTo(
                dc,
                rect.right - 1,
                rect.bottom);

            MoveToEx(
                dc,
                rect.left,
                rect.bottom - 1,
                nullptr);
            LineTo(
                dc,
                rect.right,
                rect.bottom - 1);

            SelectObject(
                dc,
                oldPen);
            DeleteObject(
                pen);
        }

        if (oldFont)
        {
            SelectObject(
                dc,
                oldFont);
        }

        EndPaint(
            window,
            &paint);
        return 0;
    }

    if (app &&
        app->darkMode &&
        message == WM_ERASEBKGND)
    {
        return 1;
    }

    return DefSubclassProc(
        window,
        message,
        wParam,
        lParam);
}

LRESULT CALLBACK themedSeparatorSubclassProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR subclassId,
    DWORD_PTR referenceData)
{
    App* app =
        reinterpret_cast<App*>(
            referenceData);

    if (message == WM_NCDESTROY)
    {
        RemoveWindowSubclass(
            window,
            themedSeparatorSubclassProc,
            subclassId);
    }

    if (app &&
        message == WM_PAINT)
    {
        PAINTSTRUCT paint{};
        HDC dc =
            BeginPaint(
                window,
                &paint);

        RECT rect{};
        GetClientRect(
            window,
            &rect);

        HBRUSH background =
            app->darkMode
                ? app->themeBackgroundBrush
                : GetSysColorBrush(
                      COLOR_WINDOW);

        FillRect(
            dc,
            &rect,
            background);

        const COLORREF lineColor =
            app->darkMode
                ? darkThemeColors().border
                : GetSysColor(
                      COLOR_3DSHADOW);

        HPEN pen =
            CreatePen(
                PS_SOLID,
                1,
                lineColor);

        HGDIOBJ oldPen =
            SelectObject(
                dc,
                pen);

        const int y =
            (rect.top +
             rect.bottom) /
            2;

        MoveToEx(
            dc,
            rect.left,
            y,
            nullptr);
        LineTo(
            dc,
            rect.right,
            y);

        SelectObject(
            dc,
            oldPen);
        DeleteObject(
            pen);

        EndPaint(
            window,
            &paint);
        return 0;
    }

    if (message == WM_ERASEBKGND)
        return 1;

    return DefSubclassProc(
        window,
        message,
        wParam,
        lParam);
}

void installThemeSubclasses(
    App& app)
{
    const HWND buttons[] = {
        app.applyBackendButton,
        app.refreshBackendButton,
        app.hardwarePanelButton,
        app.bypassButton,
        app.openPresetButton,
        app.resetPresetButton,
        app.savePresetButton,
        app.listenButton,
        app.publishPresetButton,
        app.updateBandButton,
        app.addBandButton,
        app.removeBandButton,
        app.updatePreampButton
    };

    UINT_PTR id = 1;
    for (HWND button :
         buttons)
    {
        if (button)
        {
            SetWindowSubclass(
                button,
                themedButtonSubclassProc,
                id++,
                reinterpret_cast<DWORD_PTR>(
                    &app));
        }
    }

    const HWND combos[] = {
        app.backendCombo,
        app.presetCombo,
        app.previewLatencyCombo,
        app.filterTypeCombo
    };

    for (HWND combo :
         combos)
    {
        if (combo)
        {
            SetWindowSubclass(
                combo,
                themedComboSubclassProc,
                id++,
                reinterpret_cast<DWORD_PTR>(
                    &app));

            HWND listWindow =
                comboListWindow(
                    combo);

            if (listWindow)
            {
                SetWindowSubclass(
                    listWindow,
                    themedComboListSubclassProc,
                    id++,
                    reinterpret_cast<DWORD_PTR>(
                        &app));
            }
        }
    }

    const HWND staticBands[] = {
        app.title,
        app.backendLabel,
        app.configuredText,
        app.runtimeText,
        app.backendStateText,
        app.previewLatencyLabel,
        app.presetLabel,
        app.presetSummaryText,
        app.presetPathText,
        app.typeLabel,
        app.frequencyLabel,
        app.gainLabel,
        app.qLabel,
        app.preampLabel,
        app.plotLabel,
        app.presetStatusText,
        app.localEditNotice
    };

    for (HWND band :
         staticBands)
    {
        if (band)
        {
            SetWindowSubclass(
                band,
                themedStaticBandSubclassProc,
                id++,
                reinterpret_cast<DWORD_PTR>(
                    &app));
        }
    }

    HWND listHeader =
        app.filterList
            ? ListView_GetHeader(
                  app.filterList)
            : nullptr;

    if (listHeader)
    {
        SetWindowSubclass(
            listHeader,
            themedHeaderSubclassProc,
            id++,
            reinterpret_cast<DWORD_PTR>(
                &app));
    }

    if (app.separator)
    {
        SetWindowSubclass(
            app.separator,
            themedSeparatorSubclassProc,
            id++,
            reinterpret_cast<DWORD_PTR>(
                &app));
    }
}

void applyTheme(
    App& app,
    bool force)
{
    const bool dark =
        systemPrefersDarkApps();

    if (!force &&
        dark == app.darkMode)
    {
        return;
    }

    app.darkMode =
        dark;

    rebuildThemeBrushes(
        app);

    if (app.window)
    {
        const BOOL useDark =
            app.darkMode
                ? TRUE
                : FALSE;

        DwmSetWindowAttribute(
            app.window,
            DWMWA_USE_IMMERSIVE_DARK_MODE,
            &useDark,
            sizeof(useDark));
    }

    const HWND framedControls[] = {
        app.frequencyEdit,
        app.gainEdit,
        app.qEdit,
        app.preampEdit,
        app.filterList,
        app.plotWindow
    };

    for (HWND control :
         framedControls)
    {
        setClientEdgeForTheme(
            control,
            app.darkMode);
    }

    if (app.filterList)
    {
        if (app.darkMode)
        {
            const DarkThemeColors colors =
                darkThemeColors();

            ListView_SetBkColor(
                app.filterList,
                colors.input);
            ListView_SetTextBkColor(
                app.filterList,
                colors.input);
            ListView_SetTextColor(
                app.filterList,
                colors.text);

            ListView_SetExtendedListViewStyle(
                app.filterList,
                LVS_EX_FULLROWSELECT |
                    LVS_EX_DOUBLEBUFFER);
        }
        else
        {
            ListView_SetBkColor(
                app.filterList,
                GetSysColor(
                    COLOR_WINDOW));
            ListView_SetTextBkColor(
                app.filterList,
                GetSysColor(
                    COLOR_WINDOW));
            ListView_SetTextColor(
                app.filterList,
                GetSysColor(
                    COLOR_WINDOWTEXT));

            ListView_SetExtendedListViewStyle(
                app.filterList,
                LVS_EX_FULLROWSELECT |
                    LVS_EX_GRIDLINES |
                    LVS_EX_DOUBLEBUFFER);
        }

        HWND header =
            ListView_GetHeader(
                app.filterList);

        if (header)
        {
            InvalidateRect(
                header,
                nullptr,
                TRUE);
        }
    }

    const HWND themedCombos[] = {
        app.backendCombo,
        app.presetCombo,
        app.previewLatencyCombo,
        app.filterTypeCombo
    };

    for (HWND combo :
         themedCombos)
    {
        HWND listWindow =
            comboListWindow(
                combo);

        if (listWindow)
        {
            RedrawWindow(
                listWindow,
                nullptr,
                nullptr,
                RDW_INVALIDATE |
                    RDW_FRAME);
        }
    }

    if (app.window)
    {
        RedrawWindow(
            app.window,
            nullptr,
            nullptr,
            RDW_INVALIDATE |
                RDW_ERASE |
                RDW_FRAME |
                RDW_ALLCHILDREN);
    }

    if (app.plotWindow)
    {
        InvalidateRect(
            app.plotWindow,
            nullptr,
            FALSE);
    }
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

void initializePreviewLatencyCombo(
    App& app)
{
    if (!app.previewLatencyCombo)
        return;

    struct DisplayOption
    {
        unsigned intervalMs;
        const wchar_t* text;
    };

    constexpr DisplayOption kOptions[] = {
        {10u, L"10 ms (Fast)"},
        {16u, L"16 ms"},
        {34u, L"34 ms (Default)"}
    };

    SendMessageW(
        app.previewLatencyCombo,
        CB_RESETCONTENT,
        0,
        0);

    for (const auto& option :
         kOptions)
    {
        const LRESULT item =
            SendMessageW(
                app.previewLatencyCombo,
                CB_ADDSTRING,
                0,
                reinterpret_cast<LPARAM>(
                    option.text));

        if (item == CB_ERR ||
            item == CB_ERRSPACE)
        {
            continue;
        }

        SendMessageW(
            app.previewLatencyCombo,
            CB_SETITEMDATA,
            static_cast<WPARAM>(
                item),
            static_cast<LPARAM>(
                option.intervalMs));
    }

    const std::size_t defaultIndex =
        InlineEqPreviewLatency::optionIndexForInterval(
            app.previewPublishIntervalMs);

    SendMessageW(
        app.previewLatencyCombo,
        CB_SETCURSEL,
        static_cast<WPARAM>(
            defaultIndex),
        0);
}

void selectPreviewLatencyComboValue(
    App& app,
    unsigned intervalMs)
{
    if (!app.previewLatencyCombo)
        return;

    const LRESULT count =
        SendMessageW(
            app.previewLatencyCombo,
            CB_GETCOUNT,
            0,
            0);

    for (LRESULT item = 0;
         item < count;
         ++item)
    {
        const LRESULT data =
            SendMessageW(
                app.previewLatencyCombo,
                CB_GETITEMDATA,
                static_cast<WPARAM>(
                    item),
                0);

        if (data != CB_ERR &&
            static_cast<unsigned>(
                data) ==
                InlineEqPreviewLatency::normalize(
                    intervalMs))
        {
            SendMessageW(
                app.previewLatencyCombo,
                CB_SETCURSEL,
                static_cast<WPARAM>(
                    item),
                0);
            return;
        }
    }
}

bool applyPreviewLatencySelection(
    App& app)
{
    if (!app.previewLatencyCombo)
        return false;

    const LRESULT selection =
        SendMessageW(
            app.previewLatencyCombo,
            CB_GETCURSEL,
            0,
            0);

    if (selection == CB_ERR)
        return false;

    const LRESULT data =
        SendMessageW(
            app.previewLatencyCombo,
            CB_GETITEMDATA,
            static_cast<WPARAM>(
                selection),
            0);

    if (data == CB_ERR)
        return false;

    const auto change =
        InlineEqPreviewLatency::evaluateSelectionChange(
            app.previewPublishIntervalMs,
            static_cast<unsigned>(
                data),
            app.listenEnabled);

    if (change.rearmTimer)
    {
        if (!app.window ||
            SetTimer(
                app.window,
                kPreviewPublishTimerId,
                change.intervalMs,
                nullptr) == 0)
        {
            selectPreviewLatencyComboValue(
                app,
                app.previewPublishIntervalMs);
            return false;
        }
    }

    app.previewPublishIntervalMs =
        change.intervalMs;

    return true;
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

void refreshBackendPanelCapability(
    App& app)
{
    app.backendPanelState =
        InlineEqBackendPanelClient::State{};

    app.backendPanelResult =
        InlineEqBackendPanelClient::status(
            app.backendPanelState);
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

    InlineEqControlPanelState::HardwarePanelInputs
        hardwareInputs;

    hardwareInputs.hasSelectedBackend =
        selectedBackend(app) != nullptr;
    hardwareInputs.selectedClsid =
        selectedClsid(app);
    hardwareInputs.liveControlAvailable =
        app.backendPanelResult ==
            InlineEqBackendPanelClient::RequestResult::Success;
    hardwareInputs.liveBackendClsid =
        app.backendPanelState.backendClsid;
    hardwareInputs.runtimeAvailability =
        app.runtimeAvailability;

    app.hardwarePanelEvaluation =
        InlineEqControlPanelState::evaluateHardwarePanel(
            hardwareInputs);

    EnableWindow(
        app.hardwarePanelButton,
        app.hardwarePanelEvaluation.launchEnabled
            ? TRUE
            : FALSE);

    std::wstring message =
        app.backendEvaluation.message;

    if (!app.hardwarePanelEvaluation.message.empty())
    {
        message += L"   ";
        message +=
            app.hardwarePanelEvaluation.message;
    }

    SetWindowTextW(
        app.backendStateText,
        message.c_str());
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

        app.runtimeStreamActive =
            response.snapshot.streamActive != 0;

        std::wstring text =
            L"Runtime backend: ";
        text += response.snapshot.backendRegistryKey;

        if (app.runtimeStreamActive)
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
    app.runtimeStreamActive = false;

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

void refreshLivePublicationCapability(
    App& app)
{
    auto& state =
        app.livePublication;

    state.serverAvailable =
        false;
    state.message.clear();
    state.error.clear();

    if (app.runtimeAvailability !=
        InlineEqControlPanelState::RuntimeAvailability::Available)
    {
        state.hasPublishedJson =
            false;
        state.lastResult =
            InlineEqLivePresetClient::RequestResult::Unavailable;
        updateLivePublicationUi(app);
        return;
    }

    if (!app.runtimeStreamActive)
    {
        state.hasPublishedJson =
            false;
        state.lastResult =
            InlineEqLivePresetClient::RequestResult::Unavailable;
        updateLivePublicationUi(app);
        return;
    }

    InlineEqLivePresetClient::Response response;
    const auto result =
        InlineEqLivePresetClient::status(
            response);

    state.lastResult =
        result;
    state.message =
        response.message;

    if (result ==
        InlineEqLivePresetClient::RequestResult::Success)
    {
        state.serverAvailable =
            true;

        if (state.hasPublishedJson &&
            (state.sourceFnv1a64 !=
                 response.sourceFnv1a64 ||
             std::fabs(
                 state.preampDb -
                 response.preampDb) > 0.0005))
        {
            state.hasPublishedJson =
                false;
            state.publishedJson.clear();
        }

        state.generation =
            response.generation;
        state.sourceFnv1a64 =
            response.sourceFnv1a64;
        state.preampDb =
            response.preampDb;

        updateLivePublicationUi(app);
        return;
    }

    state.hasPublishedJson =
        false;
    state.publishedJson.clear();

    if (!response.error.empty())
    {
        state.error =
            response.error;
    }
    else if (!response.message.empty())
    {
        state.error =
            response.message;
    }
    else
    {
        state.error =
            L"Live preset control request failed.";
    }

    updateLivePublicationUi(app);
}

void updateBypassUi(
    App& app)
{
    if (!app.bypassButton)
        return;

    const bool available =
        app.bypassResult ==
        InlineEqBypassClient::Result::Success;

    EnableWindow(
        app.bypassButton,
        available ? TRUE : FALSE);

    if (!available)
    {
        SendMessageW(
            app.bypassButton,
            BM_SETCHECK,
            BST_UNCHECKED,
            0);

        InvalidateRect(
            app.bypassButton,
            nullptr,
            FALSE);
        return;
    }

    SendMessageW(
        app.bypassButton,
        BM_SETCHECK,
        app.bypassState.requestedEnabled
            ? BST_CHECKED
            : BST_UNCHECKED,
        0);

    InvalidateRect(
        app.bypassButton,
        nullptr,
        FALSE);
}

void refreshBypassStatus(
    App& app)
{
    InlineEqBypassClient::State state;
    app.bypassResult =
        InlineEqBypassClient::status(state);

    if (app.bypassResult ==
        InlineEqBypassClient::Result::Success)
    {
        app.bypassState =
            std::move(state);
    }

    updateBypassUi(app);
}

void toggleBypass(
    App& app)
{
    refreshBypassStatus(app);

    if (app.bypassResult !=
        InlineEqBypassClient::Result::Success)
    {
        return;
    }

    InlineEqBypassClient::State state;
    app.bypassResult =
        InlineEqBypassClient::setEnabled(
            !app.bypassState.requestedEnabled,
            state);

    if (app.bypassResult ==
        InlineEqBypassClient::Result::Success)
    {
        app.bypassState =
            std::move(state);

        if (app.bypassState.requestedEnabled !=
            app.bypassState.appliedEnabled)
        {
            SetTimer(
                app.window,
                kBypassPollTimerId,
                kBypassPollIntervalMs,
                nullptr);
        }
        else
        {
            KillTimer(
                app.window,
                kBypassPollTimerId);
        }
    }

    updateBypassUi(app);
}

void releaseListenOwner(
    App& app)
{
    if (!app.listenOwnerMutex)
        return;

    ReleaseMutex(
        app.listenOwnerMutex);

    CloseHandle(
        app.listenOwnerMutex);

    app.listenOwnerMutex =
        nullptr;
}

bool acquireListenOwner(
    App& app)
{
    if (app.listenOwnerMutex)
        return true;

    HANDLE mutex =
        CreateMutexW(
            nullptr,
            FALSE,
            InlineEqPreviewControl::kListenOwnerMutexName);

    if (!mutex)
    {
        app.listenError =
            L"Could not create the Listen ownership mutex.";
        return false;
    }

    const DWORD wait =
        WaitForSingleObject(
            mutex,
            0);

    if (wait != WAIT_OBJECT_0 &&
        wait != WAIT_ABANDONED)
    {
        CloseHandle(mutex);
        app.listenError =
            L"Listen is already owned by another InlineEQ panel.";
        return false;
    }

    app.listenOwnerMutex =
        mutex;
    return true;
}

void refreshPreviewStatus(
    App& app)
{
    app.previewState =
        InlineEqPreviewClient::State{};

    if (app.runtimeAvailability !=
            InlineEqControlPanelState::RuntimeAvailability::Available ||
        !app.runtimeStreamActive)
    {
        app.previewResult =
            InlineEqPreviewClient::RequestResult::Unavailable;
        updateListenApplyUi(app);
        return;
    }

    app.previewResult =
        InlineEqPreviewClient::status(
            app.previewState);

    updateListenApplyUi(app);
}

void updateListenApplyUi(
    App& app)
{
    if (!app.listenButton)
        return;

    const bool previewAvailable =
        app.previewResult ==
        InlineEqPreviewClient::RequestResult::Success;

    const bool anotherPreviewOwnsRuntime =
        app.previewState.previewActive &&
        !app.listenEnabled;

    const bool canListen =
        app.presetModel.loaded() &&
        app.runtimeAvailability ==
            InlineEqControlPanelState::RuntimeAvailability::Available &&
        app.runtimeStreamActive &&
        previewAvailable &&
        !anotherPreviewOwnsRuntime;

    EnableWindow(
        app.listenButton,
        (canListen || app.listenEnabled)
            ? TRUE
            : FALSE);

    if (app.applyBackendButton)
    {
        EnableWindow(
            app.applyBackendButton,
            (!app.listenEnabled &&
             app.backendEvaluation.applyEnabled)
                ? TRUE
                : FALSE);
    }

    SendMessageW(
        app.listenButton,
        BM_SETCHECK,
        app.listenEnabled
            ? BST_CHECKED
            : BST_UNCHECKED,
        0);

    InvalidateRect(
        app.listenButton,
        nullptr,
        FALSE);
}

void schedulePreview(
    App& app)
{
    if (!app.listenEnabled ||
        !app.presetModel.loaded())
    {
        return;
    }

    // Latest-value-wins remains the preview policy, but continuous mouse input
    // must not depend solely on WM_TIMER. WM_TIMER is a low-priority message
    // and can be delayed while higher-priority input messages are queued.
    //
    // When the selected cadence has elapsed, submit the current model directly
    // from this non-realtime UI path. The existing timer remains armed as a
    // tail/retry path so a final dirty state is eventually submitted after
    // input stops or after a transient Busy result.
    app.previewDirty =
        true;

    const ULONGLONG now =
        GetTickCount64();

    if (InlineEqPreviewLatency::submissionDue(
            static_cast<std::uint64_t>(now),
            static_cast<std::uint64_t>(
                app.previewLastSubmitTick),
            app.previewPublishIntervalMs))
    {
        submitPreviewNow(app);
    }
}

void submitPreviewNow(
    App& app)
{
    if (!app.listenEnabled ||
        !app.previewDirty ||
        !app.presetModel.loaded())
    {
        return;
    }

    InlineEqPreviewClient::State state;
    const auto result =
        InlineEqPreviewClient::submitPreview(
            app.presetModel.working(),
            state);

    if (result ==
        InlineEqPreviewClient::RequestResult::Success)
    {
        app.previewResult =
            result;
        app.previewState =
            std::move(state);
        app.previewDirty =
            false;
        app.previewLastSubmitTick =
            GetTickCount64();
        app.listenError.clear();
        return;
    }

    if (result ==
        InlineEqPreviewClient::RequestResult::Busy)
    {
        // Latest-value-wins: leave dirty set and try again on the next timer.
        return;
    }

    app.previewResult =
        result;
    app.previewState =
        std::move(state);

    app.listenError =
        !app.previewState.error.empty()
            ? app.previewState.error
            : L"Listen preview submission failed.";

    InlineEqPreviewClient::State restored;
    const auto restoreResult =
        InlineEqPreviewClient::restoreCommitted(
            restored);

    app.previewDirty =
        false;

    KillTimer(
        app.window,
        kPreviewPublishTimerId);

    if (restoreResult ==
        InlineEqPreviewClient::RequestResult::Success)
    {
        app.previewState =
            std::move(restored);
        app.previewResult =
            restoreResult;
        app.listenEnabled =
            false;

        releaseListenOwner(app);
    }
    else
    {
        app.listenEnabled =
            true;

        if (!restored.error.empty())
        {
            app.listenError +=
                L" Restore failed: ";
            app.listenError +=
                restored.error;
        }
        else
        {
            app.listenError +=
                L" Restore failed; Listen remains active.";
        }
    }

    updateListenApplyUi(app);
    updateLivePublicationUi(app);
}

void toggleListen(
    App& app)
{
    if (!app.listenEnabled)
    {
        refreshRuntime(app);
        refreshLivePublicationCapability(app);
        refreshPreviewStatus(app);

        if (app.previewResult !=
                InlineEqPreviewClient::RequestResult::Success ||
            !app.runtimeStreamActive ||
            !app.presetModel.loaded())
        {
            if (app.listenError.empty())
            {
                app.listenError =
                    L"Listen is unavailable for the current runtime.";
            }

            updateListenApplyUi(app);
            updateLivePublicationUi(app);
            return;
        }

        if (!acquireListenOwner(app))
        {
            updateListenApplyUi(app);
            updateLivePublicationUi(app);
            return;
        }

        app.listenEnabled =
            true;
        app.previewDirty =
            true;
        app.previewLastSubmitTick = 0;
        app.listenError.clear();

        SetTimer(
            app.window,
            kPreviewPublishTimerId,
            app.previewPublishIntervalMs,
            nullptr);

        submitPreviewNow(app);
        updateListenApplyUi(app);
        updateLivePublicationUi(app);
        return;
    }

    KillTimer(
        app.window,
        kPreviewPublishTimerId);

    app.previewDirty =
        false;

    InlineEqPreviewClient::State state;
    const auto result =
        InlineEqPreviewClient::restoreCommitted(
            state);

    if (result !=
        InlineEqPreviewClient::RequestResult::Success)
    {
        app.previewResult =
            result;
        app.previewState =
            std::move(state);

        app.listenError =
            !app.previewState.error.empty()
                ? app.previewState.error
                : L"Could not restore committed playback; Listen remains active.";

        SetTimer(
            app.window,
            kPreviewPublishTimerId,
            app.previewPublishIntervalMs,
            nullptr);

        updateListenApplyUi(app);
        updateLivePublicationUi(app);
        return;
    }

    app.previewResult =
        result;
    app.previewState =
        std::move(state);
    app.listenEnabled =
        false;
    app.previewLastSubmitTick = 0;
    app.listenError.clear();

    releaseListenOwner(app);

    refreshRuntime(app);
    refreshLivePublicationCapability(app);
    updateListenApplyUi(app);
    updateLivePublicationUi(app);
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
    refreshBackendPanelCapability(app);
    updateBackendState(app);
    refreshLivePublicationCapability(app);
    refreshBypassStatus(app);
    refreshPreviewStatus(app);

    if (app.presetModel.loaded())
    {
        refreshPresetAnalysis(
            app,
            true);
    }

    return true;
}

namespace
{
struct TopLevelWindowScan
{
    DWORD processId = 0;
    std::vector<HWND>* windows = nullptr;
};

BOOL CALLBACK collectVisibleTopLevelWindow(
    HWND window,
    LPARAM contextValue)
{
    auto* context =
        reinterpret_cast<TopLevelWindowScan*>(
            contextValue);

    if (!context ||
        !context->windows ||
        !IsWindowVisible(
            window))
    {
        return TRUE;
    }

    DWORD processId = 0;
    GetWindowThreadProcessId(
        window,
        &processId);

    if (processId ==
        context->processId)
    {
        context->windows->push_back(
            window);
    }

    return TRUE;
}

std::vector<HWND> visibleTopLevelWindowsForProcess(
    DWORD processId)
{
    std::vector<HWND> windows;

    if (processId == 0)
        return windows;

    TopLevelWindowScan context;
    context.processId =
        processId;
    context.windows =
        &windows;

    EnumWindows(
        collectVisibleTopLevelWindow,
        reinterpret_cast<LPARAM>(
            &context));

    return windows;
}

bool wasWindowPresentBeforePanelRequest(
    const App& app,
    HWND window)
{
    return
        std::find(
            app.backendPanelWindowsBefore.begin(),
            app.backendPanelWindowsBefore.end(),
            window) !=
        app.backendPanelWindowsBefore.end();
}

void clearBackendPanelForegroundPromotion(
    App& app)
{
    if (app.window)
    {
        KillTimer(
            app.window,
            kBackendPanelForegroundTimerId);
    }

    app.backendPanelForegroundProcessId = 0;
    app.backendPanelForegroundDeadline = 0;
    app.backendPanelWindowsBefore.clear();
}

bool promoteNewBackendPanelWindow(
    App& app)
{
    if (app.backendPanelForegroundProcessId == 0)
        return false;

    const auto windows =
        visibleTopLevelWindowsForProcess(
            app.backendPanelForegroundProcessId);

    for (HWND window :
         windows)
    {
        if (!window ||
            window == app.window ||
            wasWindowPresentBeforePanelRequest(
                app,
                window))
        {
            continue;
        }

        if (IsIconic(
                window))
        {
            ShowWindow(
                window,
                SW_RESTORE);
        }

        BringWindowToTop(
            window);

        SetWindowPos(
            window,
            HWND_TOP,
            0,
            0,
            0,
            0,
            SWP_NOMOVE |
                SWP_NOSIZE |
                SWP_SHOWWINDOW);

        SetForegroundWindow(
            window);

        clearBackendPanelForegroundPromotion(
            app);
        return true;
    }

    return false;
}

void beginBackendPanelForegroundPromotion(
    App& app,
    DWORD processId,
    std::vector<HWND> windowsBefore)
{
    clearBackendPanelForegroundPromotion(
        app);

    if (!app.window ||
        processId == 0)
    {
        return;
    }

    app.backendPanelForegroundProcessId =
        processId;
    app.backendPanelForegroundDeadline =
        GetTickCount64() +
        kBackendPanelForegroundTimeoutMs;
    app.backendPanelWindowsBefore =
        std::move(
            windowsBefore);

    SetTimer(
        app.window,
        kBackendPanelForegroundTimerId,
        kBackendPanelForegroundPollMs,
        nullptr);

    promoteNewBackendPanelWindow(
        app);
}
} // namespace

void launchBackendHardwarePanel(
    App& app)
{
    refreshRuntime(app);
    refreshBackendPanelCapability(app);
    updateBackendState(app);

    const auto* backend =
        selectedBackend(app);

    if (!app.hardwarePanelEvaluation.launchEnabled ||
        !backend)
    {
        MessageBoxW(
            app.window,
            app.hardwarePanelEvaluation.message.c_str(),
            kWindowTitle,
            MB_OK | MB_ICONWARNING);
        return;
    }

    const std::wstring clsid =
        backend->clsidText.empty()
            ? InlineEqBackendCatalog::formatClsid(
                  backend->clsid)
            : backend->clsidText;

    if (clsid.empty())
    {
        MessageBoxW(
            app.window,
            L"The selected ASIO backend CLSID could not be formatted.",
            kWindowTitle,
            MB_OK | MB_ICONERROR);
        return;
    }

    if (app.hardwarePanelEvaluation.route ==
        InlineEqControlPanelState::HardwarePanelRoute::LiveBackend)
    {
        const DWORD hostProcessId =
            app.backendPanelState.dispatcherProcessId;

        auto windowsBefore =
            visibleTopLevelWindowsForProcess(
                hostProcessId);

        InlineEqBackendPanelClient::State state;
        const auto result =
            InlineEqBackendPanelClient::open(
                clsid,
                state);

        app.backendPanelResult =
            result;
        app.backendPanelState =
            std::move(state);

        if (result ==
            InlineEqBackendPanelClient::RequestResult::Success)
        {
            beginBackendPanelForegroundPromotion(
                app,
                hostProcessId != 0
                    ? hostProcessId
                    : app.backendPanelState.dispatcherProcessId,
                std::move(
                    windowsBefore));
        }
        else
        {
            const std::wstring error =
                !app.backendPanelState.error.empty()
                    ? app.backendPanelState.error
                    : !app.backendPanelState.message.empty()
                          ? app.backendPanelState.message
                          : L"Could not open the active backend hardware panel.";

            MessageBoxW(
                app.window,
                error.c_str(),
                kWindowTitle,
                MB_OK | MB_ICONERROR);
        }

        refreshBackendPanelCapability(app);
        updateBackendState(app);
        return;
    }

    const std::wstring directory =
        moduleDirectory();

    if (directory.empty())
    {
        MessageBoxW(
            app.window,
            L"InlineEQ could not resolve the control-panel executable directory.",
            kWindowTitle,
            MB_OK | MB_ICONERROR);
        return;
    }

    const std::wstring launcher =
        directory +
        L"\\InlineEqBackendPanelLauncher.exe";

    const DWORD attributes =
        GetFileAttributesW(
            launcher.c_str());

    if (attributes ==
            INVALID_FILE_ATTRIBUTES ||
        (attributes &
         FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
        MessageBoxW(
            app.window,
            L"InlineEqBackendPanelLauncher.exe is missing from the build output.",
            kWindowTitle,
            MB_OK | MB_ICONERROR);
        return;
    }

    std::wstring commandLine =
        L"\"" +
        launcher +
        L"\" " +
        clsid;

    std::vector<wchar_t> mutableCommand(
        commandLine.begin(),
        commandLine.end());
    mutableCommand.push_back(
        L'\0');

    STARTUPINFOW startup{};
    startup.cb =
        sizeof(startup);

    PROCESS_INFORMATION process{};

    if (!CreateProcessW(
            launcher.c_str(),
            mutableCommand.data(),
            nullptr,
            nullptr,
            FALSE,
            0,
            nullptr,
            directory.c_str(),
            &startup,
            &process))
    {
        const DWORD code =
            GetLastError();

        std::wstring message =
            L"Could not start the ASIO hardware-panel helper (Windows error ";
        message +=
            std::to_wstring(code);
        message +=
            L").";

        MessageBoxW(
            app.window,
            message.c_str(),
            kWindowTitle,
            MB_OK | MB_ICONERROR);
        return;
    }

    CloseHandle(
        process.hThread);
    CloseHandle(
        process.hProcess);
}

void applyBackend(App& app)
{
    if (app.listenEnabled)
    {
        app.listenError =
            L"Switch Listen off before changing the ASIO backend.";
        updateLivePublicationUi(app);
        return;
    }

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

bool windowTextEquals(
    HWND window,
    const std::wstring& text)
{
    if (!window)
        return false;

    const int length =
        GetWindowTextLengthW(
            window);

    if (length < 0 ||
        static_cast<std::size_t>(
            length) != text.size())
    {
        return false;
    }

    std::wstring current(
        static_cast<std::size_t>(
            length) + 1,
        L'\0');

    const int copied =
        GetWindowTextW(
            window,
            current.data(),
            length + 1);

    if (copied < 0)
        return false;

    current.resize(
        static_cast<std::size_t>(
            copied));

    return current == text;
}

void setWindowTextIfChanged(
    HWND window,
    const std::wstring& text)
{
    if (!windowTextEquals(
            window,
            text))
    {
        SetWindowTextW(
            window,
            text.c_str());
    }
}

bool ensureDirectoryExists(
    const std::wstring& path,
    std::wstring& error)
{
    const DWORD attributes =
        GetFileAttributesW(
            path.c_str());

    if (attributes !=
        INVALID_FILE_ATTRIBUTES)
    {
        if ((attributes &
             FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            return true;
        }

        error =
            L"Staging path exists but is not a directory: " +
            path;
        return false;
    }

    if (CreateDirectoryW(
            path.c_str(),
            nullptr))
    {
        return true;
    }

    const DWORD code =
        GetLastError();

    if (code ==
        ERROR_ALREADY_EXISTS)
    {
        return true;
    }

    error =
        L"Could not create staging directory (" +
        std::to_wstring(code) +
        L"): " +
        path;
    return false;
}

bool ensureStagingPresetPath(
    App& app,
    std::wstring& error)
{
    if (!app.stagingPresetPath.empty())
        return true;

    const DWORD required =
        GetEnvironmentVariableW(
            L"LOCALAPPDATA",
            nullptr,
            0);

    if (required == 0)
    {
        error =
            L"LOCALAPPDATA is unavailable for the live-preset staging file.";
        return false;
    }

    std::wstring localAppData(
        required,
        L'\0');

    const DWORD copied =
        GetEnvironmentVariableW(
            L"LOCALAPPDATA",
            localAppData.data(),
            required);

    if (copied == 0 ||
        copied >= required)
    {
        error =
            L"Could not resolve LOCALAPPDATA for the live-preset staging file.";
        return false;
    }

    localAppData.resize(
        copied);

    const std::wstring root =
        localAppData +
        L"\\InlineEQ";

    if (!ensureDirectoryExists(
            root,
            error))
    {
        return false;
    }

    const std::wstring staging =
        root +
        L"\\Staging";

    if (!ensureDirectoryExists(
            staging,
            error))
    {
        return false;
    }

    app.stagingPresetPath =
        staging +
        L"\\live-preset-" +
        std::to_wstring(
            GetCurrentProcessId()) +
        L".json";

    return true;
}

void updateLivePublicationUi(
    App& app)
{
    if (!app.localEditNotice ||
        !app.publishPresetButton)
    {
        return;
    }

    bool serializable =
        false;
    bool matchesPublished =
        false;
    std::wstring serializationError;

    if (app.presetModel.loaded())
    {
        std::string json;
        std::string error;

        if (InlineEqPreset::serializePresetJson(
                app.presetModel.working(),
                json,
                error))
        {
            serializable =
                true;

            matchesPublished =
                app.livePublication.hasPublishedJson &&
                json ==
                    app.livePublication.publishedJson;
        }
        else
        {
            serializationError =
                wideFromAscii(
                    error);
        }
    }

    const bool canPublish =
        app.presetModel.loaded() &&
        serializable &&
        app.runtimeAvailability ==
            InlineEqControlPanelState::RuntimeAvailability::Available &&
        app.runtimeStreamActive &&
        app.livePublication.serverAvailable &&
        !app.listenEnabled;

    EnableWindow(
        app.publishPresetButton,
        canPublish
            ? TRUE
            : FALSE);

    std::wstring text;

    if (app.runtimeAvailability ==
        InlineEqControlPanelState::RuntimeAvailability::Unavailable)
    {
        text =
            L"Playback: no allocated InlineEQ stream.";
    }
    else if (app.runtimeAvailability ==
             InlineEqControlPanelState::RuntimeAvailability::Error)
    {
        text =
            L"Playback: runtime status unavailable.";
    }
    else if (!app.runtimeStreamActive)
    {
        text =
            L"Playback: InlineEQ stream allocated but stopped.";
    }
    else if (!app.livePublication.serverAvailable)
    {
        text =
            L"Playback: live preset control unavailable";

        if (!app.livePublication.error.empty())
        {
            text +=
                L" - ";
            text +=
                app.livePublication.error;
        }

        text +=
            L".";
    }
    else if (!app.presetModel.loaded())
    {
        text =
            L"Playback: live control ready - load a preset to apply.";
    }
    else if (!serializable)
    {
        text =
            L"Playback: preset cannot be serialized";

        if (!serializationError.empty())
        {
            text +=
                L" - ";
            text +=
                serializationError;
        }

        text +=
            L".";
    }
    else if (!app.listenError.empty())
    {
        text =
            L"Listen: ";
        text +=
            app.listenError;
    }
    else if (app.listenEnabled)
    {
        text =
            L"Listen: auditioning local EQ - switch Listen off before Apply.";
    }
    else if (!app.livePublication.error.empty())
    {
        if (app.livePublication.lastResult ==
            InlineEqLivePresetClient::RequestResult::Success)
        {
            text =
                L"Playback: applied - ";
        }
        else
        {
            text =
                L"Playback: apply failed - ";
        }

        text +=
            app.livePublication.error;
    }
    else if (matchesPublished)
    {
        text =
            L"Playback: applied   Generation ";
        text +=
            std::to_wstring(
                app.livePublication.generation);
        text +=
            L"   Preamp ";
        text +=
            formatDouble(
                app.livePublication.preampDb,
                1);
        text +=
            L" dB";
    }
    else
    {
        text =
            L"Playback: local preset not applied - use Apply.";
    }

    setWindowTextIfChanged(
        app.localEditNotice,
        text);

    updateListenApplyUi(app);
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

    setWindowTextIfChanged(
        edit,
        text);
}

bool normalizeEditorEditIfValid(
    HWND edit,
    InlineEqPresetEditor::EditorNumericField field)
{
    double parsed = 0.0;

    if (!readEditDouble(
            edit,
            parsed))
    {
        return false;
    }

    double normalized = 0.0;
    std::string error;

    if (!InlineEqPresetEditor::normalizeEditorNumericValue(
            field,
            parsed,
            normalized,
            error))
    {
        return false;
    }

    setEditDouble(
        edit,
        normalized,
        InlineEqPresetEditor::editorNumericPrecision(
            field));

    return true;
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
    const bool loaded =
        app.presetModel.loaded();

    const std::size_t filterCount =
        loaded
            ? app.presetModel.working().filters.size()
            : 0u;

    EnableWindow(
        app.addBandButton,
        loaded &&
                filterCount <
                    InlineEqFilterCapacity::kMaxFilterCount
            ? TRUE
            : FALSE);

    EnableWindow(
        app.removeBandButton,
        loaded &&
                filterCount > 0u
            ? TRUE
            : FALSE);

    if (!loaded ||
        filterCount == 0u)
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

    const int desiredTypeIndex =
        filterTypeIndex(
            filter.type);

    if (SendMessageW(
            app.filterTypeCombo,
            CB_GETCURSEL,
            0,
            0) != desiredTypeIndex)
    {
        SendMessageW(
            app.filterTypeCombo,
            CB_SETCURSEL,
            static_cast<WPARAM>(
                desiredTypeIndex),
            0);
    }

    setEditDouble(
        app.frequencyEdit,
        filter.frequencyHz,
        InlineEqPresetEditor::editorNumericPrecision(
            InlineEqPresetEditor::EditorNumericField::FrequencyHz));

    setEditDouble(
        app.gainEdit,
        filter.gainDb,
        InlineEqPresetEditor::editorNumericPrecision(
            InlineEqPresetEditor::EditorNumericField::GainDb));

    setEditDouble(
        app.qEdit,
        filter.q,
        InlineEqPresetEditor::editorNumericPrecision(
            InlineEqPresetEditor::EditorNumericField::Q));

    EnableWindow(
        app.updateBandButton,
        TRUE);
}

void setFilterListTextIfChanged(
    HWND list,
    int row,
    int subItem,
    const std::wstring& text)
{
    wchar_t current[256]{};

    ListView_GetItemText(
        list,
        row,
        subItem,
        current,
        static_cast<int>(
            std::size(current)));

    if (text != current)
    {
        ListView_SetItemText(
            list,
            row,
            subItem,
            const_cast<wchar_t*>(
                text.c_str()));
    }
}

void updateFilterListRow(
    App& app,
    std::size_t index)
{
    if (!app.presetModel.loaded() ||
        index >=
            app.presetModel.working().filters.size() ||
        static_cast<int>(index) >=
            ListView_GetItemCount(
                app.filterList))
    {
        return;
    }

    const auto& filter =
        app.presetModel.working().filters[index];

    const std::wstring type =
        wideFromAscii(
            InlineEqPreset::filterTypeName(
                filter.type));

    const std::wstring frequency =
        formatDouble(
            filter.frequencyHz,
            InlineEqPresetEditor::editorNumericPrecision(
                InlineEqPresetEditor::EditorNumericField::FrequencyHz));

    const std::wstring gain =
        formatDouble(
            filter.gainDb,
            InlineEqPresetEditor::editorNumericPrecision(
                InlineEqPresetEditor::EditorNumericField::GainDb));

    const std::wstring q =
        formatDouble(
            filter.q,
            InlineEqPresetEditor::editorNumericPrecision(
                InlineEqPresetEditor::EditorNumericField::Q));

    const int row =
        static_cast<int>(
            index);

    setFilterListTextIfChanged(
        app.filterList,
        row,
        1,
        type);

    setFilterListTextIfChanged(
        app.filterList,
        row,
        2,
        frequency);

    setFilterListTextIfChanged(
        app.filterList,
        row,
        3,
        gain);

    setFilterListTextIfChanged(
        app.filterList,
        row,
        4,
        q);
}

void selectFilterListRow(
    App& app,
    std::size_t index)
{
    const int row =
        static_cast<int>(
            index);

    if (row < 0 ||
        row >=
            ListView_GetItemCount(
                app.filterList))
    {
        return;
    }

    const int selected =
        ListView_GetNextItem(
            app.filterList,
            -1,
            LVNI_SELECTED);

    if (selected != row)
    {
        if (selected >= 0)
        {
            ListView_SetItemState(
                app.filterList,
                selected,
                0,
                LVIS_SELECTED |
                    LVIS_FOCUSED);
        }

        ListView_SetItemState(
            app.filterList,
            row,
            LVIS_SELECTED |
                LVIS_FOCUSED,
            LVIS_SELECTED |
                LVIS_FOCUSED);

        ListView_SetSelectionMark(
            app.filterList,
            row);

        ListView_EnsureVisible(
            app.filterList,
            row,
            FALSE);
    }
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
                InlineEqPresetEditor::editorNumericPrecision(
                    InlineEqPresetEditor::EditorNumericField::FrequencyHz));

        const std::wstring gain =
            formatDouble(
                filter.gainDb,
                InlineEqPresetEditor::editorNumericPrecision(
                    InlineEqPresetEditor::EditorNumericField::GainDb));

        const std::wstring q =
            formatDouble(
                filter.q,
                InlineEqPresetEditor::editorNumericPrecision(
                    InlineEqPresetEditor::EditorNumericField::Q));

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

        ListView_SetSelectionMark(
            app.filterList,
            selected);

        if (selected == 0)
        {
            ListView_Scroll(
                app.filterList,
                0,
                -100000);
        }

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
        setWindowTextIfChanged(
            app.presetSummaryText,
            L"EQ Preset: none");

        setWindowTextIfChanged(
            app.presetPathText,
            L"");

        EnableWindow(
            app.resetPresetButton,
            FALSE);

        EnableWindow(
            app.savePresetButton,
            FALSE);

        updateLivePublicationUi(
            app);
        return;
    }

    const auto& preset =
        app.presetModel.working();

    std::wstring text =
        L"EQ Preset: ";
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

    setWindowTextIfChanged(
        app.presetSummaryText,
        text);

    std::wstring pathText =
        L"Source: ";
    pathText += app.loadedPresetPath;

    setWindowTextIfChanged(
        app.presetPathText,
        pathText);

    setEditDouble(
        app.preampEdit,
        preset.preampDb,
        InlineEqPresetEditor::editorNumericPrecision(
            InlineEqPresetEditor::EditorNumericField::PreampDb));

    EnableWindow(
        app.resetPresetButton,
        app.presetModel.dirty()
            ? TRUE
            : FALSE);

    EnableWindow(
        app.savePresetButton,
        TRUE);

    updateLivePublicationUi(
        app);
}

void refreshPresetAnalysis(
    App& app,
    bool runHeadroom)
{
    app.responsePoints.clear();
    app.responseError.clear();

    if (runHeadroom)
        app.headroomValid = false;

    if (!app.presetModel.loaded())
    {
        setWindowTextIfChanged(
            app.presetStatusText,
            L"No preset loaded.");
        InvalidateRect(
            app.plotWindow,
            nullptr,
            FALSE);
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
        5.0;
    app.plotRange.maximumFrequencyHz =
        nyquist;
    app.plotRange.maximumEditableFrequencyHz =
        std::max(
            app.plotRange.minimumFrequencyHz,
            std::floor(nyquist) - 1.0);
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

        setWindowTextIfChanged(
            app.presetStatusText,
            app.responseError);

        InvalidateRect(
            app.plotWindow,
            nullptr,
            FALSE);
        return;
    }

    if (!runHeadroom)
    {
        InvalidateRect(
            app.plotWindow,
            nullptr,
            FALSE);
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
        L"Sample Rate: ";
    status +=
        InlineEqControlPanelState::formatSampleRateKhz(
            app.plotSampleRate);

    if (!app.plotUsesRuntimeSampleRate)
        status += L" (reference)";

    status += L"   Modeled DSP headroom: ";

    if (app.headroomValid)
    {
        status += formatDouble(
            app.headroom.modeledHeadroomDb,
            2);
        status += L" dB   Recommended preamp: ";
        status += formatDouble(
            app.headroom.recommendedPreampDb,
            1);
        status += L" dB";
    }
    else
    {
        status += L"-";
    }

    setWindowTextIfChanged(
        app.presetStatusText,
        status);

    InvalidateRect(
        app.plotWindow,
        nullptr,
        FALSE);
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
    schedulePreview(app);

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

    int neutralIndex = -1;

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
                L"InlineEQ-Neutral.json") == 0)
        {
            neutralIndex =
                static_cast<int>(item);
        }
    }

    int selection =
        neutralIndex >= 0
            ? neutralIndex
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

    InlineEqPreset::PresetDefinition currentPreset;
    std::wstring currentPresetPath;
    std::string currentPresetError;

    if (InlineEqPresetPersistence::loadCurrentPreset(
            currentPreset,
            currentPresetPath,
            currentPresetError) ==
        InlineEqPresetPersistence::LoadResult::Loaded)
    {
        if (loadPresetPath(
                app,
                currentPresetPath,
                false))
        {
            // CurrentPreset.json is a durable copy, so its source path no longer
            // identifies the packaged preset that produced it. Reflect a
            // packaged preset in the combo only when its canonical serialized
            // semantics exactly match the durable current preset. This avoids
            // both the blank selector for an unchanged packaged preset and a
            // false name/path match for an edited or external preset.
            int currentSelection = -1;
            std::string currentSerialized;
            std::string serializationError;

            if (InlineEqPreset::serializePresetJson(
                    currentPreset,
                    currentSerialized,
                    serializationError))
            {
                for (std::size_t i = 0;
                     i < app.presetFiles.size();
                     ++i)
                {
                    InlineEqPreset::PresetDefinition packagedPreset;
                    std::string packagedError;

                    if (!InlineEqPreset::loadPresetFile(
                            app.presetFiles[i].path,
                            packagedPreset,
                            packagedError))
                    {
                        continue;
                    }

                    std::string packagedSerialized;
                    if (!InlineEqPreset::serializePresetJson(
                            packagedPreset,
                            packagedSerialized,
                            packagedError) ||
                        packagedSerialized != currentSerialized)
                    {
                        continue;
                    }

                    const int itemCount =
                        static_cast<int>(
                            SendMessageW(
                                app.presetCombo,
                                CB_GETCOUNT,
                                0,
                                0));

                    for (int item = 0;
                         item < itemCount;
                         ++item)
                    {
                        const LRESULT dataIndex =
                            SendMessageW(
                                app.presetCombo,
                                CB_GETITEMDATA,
                                static_cast<WPARAM>(
                                    item),
                                0);

                        if (dataIndex != CB_ERR &&
                            static_cast<std::size_t>(
                                dataIndex) == i)
                        {
                            currentSelection = item;
                            break;
                        }
                    }

                    break;
                }
            }

            SendMessageW(
                app.presetCombo,
                CB_SETCURSEL,
                currentSelection >= 0
                    ? static_cast<WPARAM>(
                          currentSelection)
                    : static_cast<WPARAM>(-1),
                0);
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


void selectPresetComboForPath(
    App& app,
    const std::wstring& path)
{
    int match = -1;

    for (std::size_t i = 0;
         i < app.presetFiles.size();
         ++i)
    {
        if (_wcsicmp(
                app.presetFiles[i].path.c_str(),
                path.c_str()) != 0)
        {
            continue;
        }

        for (int item = 0;
             item <
                 static_cast<int>(
                     SendMessageW(
                         app.presetCombo,
                         CB_GETCOUNT,
                         0,
                         0));
             ++item)
        {
            const LRESULT data =
                SendMessageW(
                    app.presetCombo,
                    CB_GETITEMDATA,
                    static_cast<WPARAM>(
                        item),
                    0);

            if (data != CB_ERR &&
                static_cast<std::size_t>(
                    data) == i)
            {
                match = item;
                break;
            }
        }

        break;
    }

    SendMessageW(
        app.presetCombo,
        CB_SETCURSEL,
        match >= 0
            ? static_cast<WPARAM>(match)
            : static_cast<WPARAM>(-1),
        0);
}

void publishWorkingPreset(
    App& app)
{
    if (app.listenEnabled)
    {
        app.listenError =
            L"Switch Listen off before Apply.";
        updateLivePublicationUi(app);
        return;
    }

    if (!app.presetModel.loaded())
    {
        updateLivePublicationUi(
            app);
        return;
    }

    refreshRuntime(
        app);
    refreshLivePublicationCapability(
        app);

    if (app.runtimeAvailability !=
            InlineEqControlPanelState::RuntimeAvailability::Available ||
        !app.runtimeStreamActive ||
        !app.livePublication.serverAvailable)
    {
        updateLivePublicationUi(
            app);
        return;
    }

    std::string json;
    std::string error;

    if (!InlineEqPreset::serializePresetJson(
            app.presetModel.working(),
            json,
            error))
    {
        app.livePublication.error =
            wideFromAscii(
                error.empty()
                    ? std::string(
                          "preset serialization failed")
                    : error);

        updateLivePublicationUi(
            app);
        return;
    }

    std::wstring pathError;
    if (!ensureStagingPresetPath(
            app,
            pathError))
    {
        app.livePublication.error =
            pathError;
        updateLivePublicationUi(
            app);
        return;
    }

    if (!InlineEqPreset::savePresetFile(
            app.stagingPresetPath,
            app.presetModel.working(),
            error))
    {
        app.livePublication.error =
            wideFromAscii(
                error.empty()
                    ? std::string(
                          "staging preset write failed")
                    : error);

        updateLivePublicationUi(
            app);
        return;
    }

    InlineEqLivePresetClient::Response response;
    const auto result =
        InlineEqLivePresetClient::loadPreset(
            app.stagingPresetPath,
            response);

    app.livePublication.lastResult =
        result;
    app.livePublication.message =
        response.message;

    if (result !=
        InlineEqLivePresetClient::RequestResult::Success)
    {
        app.livePublication.serverAvailable =
            response.serverResponded;

        if (!response.error.empty())
        {
            app.livePublication.error =
                response.error;
        }
        else if (!response.message.empty())
        {
            app.livePublication.error =
                response.message;
        }
        else
        {
            app.livePublication.error =
                L"Live preset publication failed.";
        }

        updateLivePublicationUi(
            app);
        return;
    }

    app.livePublication.serverAvailable =
        true;
    app.livePublication.hasPublishedJson =
        true;
    app.livePublication.publishedJson =
        std::move(json);
    app.livePublication.generation =
        response.generation;
    app.livePublication.sourceFnv1a64 =
        response.sourceFnv1a64;
    app.livePublication.preampDb =
        response.preampDb;
    app.livePublication.error.clear();

    std::wstring currentPresetPath;
    std::string persistenceError;

    if (!InlineEqPresetPersistence::saveCurrentPreset(
            app.presetModel.working(),
            currentPresetPath,
            persistenceError))
    {
        app.livePublication.error =
            L"Preset applied, but startup persistence failed: " +
            wideFromAscii(
                persistenceError.empty()
                    ? std::string(
                          "unknown persistence error")
                    : persistenceError);
    }

    refreshRuntime(
        app);
    refreshPreviewStatus(
        app);
    updateLivePublicationUi(
        app);
}

void savePresetAs(App& app)
{
    if (!app.presetModel.loaded())
        return;

    wchar_t path[32768]{};

    if (!app.loadedPresetPath.empty())
    {
        wcsncpy_s(
            path,
            _countof(path),
            app.loadedPresetPath.c_str(),
            _TRUNCATE);
    }
    else
    {
        wcsncpy_s(
            path,
            _countof(path),
            L"InlineEQ-Preset.json",
            _TRUNCATE);
    }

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
            _countof(path));
    dialog.Flags =
        OFN_PATHMUSTEXIST |
        OFN_OVERWRITEPROMPT |
        OFN_HIDEREADONLY;
    dialog.lpstrDefExt =
        L"json";

    if (!GetSaveFileNameW(&dialog))
        return;

    std::string error;
    if (!InlineEqPreset::savePresetFile(
            path,
            app.presetModel.working(),
            error))
    {
        MessageBoxA(
            app.window,
            error.c_str(),
            "InlineEQ preset save",
            MB_OK | MB_ICONERROR);
        return;
    }

    if (!loadPresetPath(
            app,
            path,
            true))
    {
        return;
    }

    selectPresetComboForPath(
        app,
        path);
}

void resetPresetEdits(App& app)
{
    if (!app.presetModel.resetToBaseline())
        return;

    refreshFilterList(app);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(app, true);
    schedulePreview(app);
}

void addBand(App& app)
{
    std::string error;

    if (!app.presetModel.addFilter(
            error))
    {
        if (!error.empty())
        {
            MessageBoxA(
                app.window,
                error.c_str(),
                "InlineEQ add band",
                MB_OK | MB_ICONWARNING);
        }
        return;
    }

    refreshFilterList(app);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(app, true);
    schedulePreview(app);
}

void removeBand(App& app)
{
    std::string error;

    if (!app.presetModel.removeSelectedFilter(
            error))
    {
        if (!error.empty())
        {
            MessageBoxA(
                app.window,
                error.c_str(),
                "InlineEQ remove band",
                MB_OK | MB_ICONWARNING);
        }
        return;
    }

    refreshFilterList(app);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(app, true);
    schedulePreview(app);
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

    std::string error;

    double normalizedFrequency = 0.0;
    double normalizedGain = 0.0;
    double normalizedQ = 0.0;

    if (!InlineEqPresetEditor::normalizeEditorNumericValue(
            InlineEqPresetEditor::EditorNumericField::FrequencyHz,
            frequency,
            normalizedFrequency,
            error) ||
        !InlineEqPresetEditor::normalizeEditorNumericValue(
            InlineEqPresetEditor::EditorNumericField::GainDb,
            gain,
            normalizedGain,
            error) ||
        !InlineEqPresetEditor::normalizeEditorNumericValue(
            InlineEqPresetEditor::EditorNumericField::Q,
            q,
            normalizedQ,
            error))
    {
        MessageBoxA(
            app.window,
            error.c_str(),
            "InlineEQ band edit",
            MB_OK | MB_ICONWARNING);
        return;
    }

    InlineEqPreset::FilterDefinition filter;
    filter.type =
        filterTypeFromIndex(
            static_cast<int>(
                typeIndex));
    filter.frequencyHz =
        normalizedFrequency;
    filter.gainDb =
        normalizedGain;
    filter.q =
        normalizedQ;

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
    schedulePreview(app);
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
    double normalizedPreamp = 0.0;

    if (!InlineEqPresetEditor::normalizeEditorNumericValue(
            InlineEqPresetEditor::EditorNumericField::PreampDb,
            preamp,
            normalizedPreamp,
            error))
    {
        MessageBoxA(
            app.window,
            error.c_str(),
            "InlineEQ preamp edit",
            MB_OK | MB_ICONWARNING);
        return;
    }

    if (!app.presetModel.setPreampDb(
            normalizedPreamp,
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
    schedulePreview(app);
}

D2D1_SIZE_F clientSizeDip(
    HWND window)
{
    RECT client{};
    GetClientRect(
        window,
        &client);

    const UINT dpiValue =
        GetDpiForWindow(
            window);

    const float dpi =
        dpiValue != 0
            ? static_cast<float>(dpiValue)
            : 96.0f;

    return D2D1::SizeF(
        static_cast<float>(
            client.right - client.left) *
            96.0f /
            dpi,
        static_cast<float>(
            client.bottom - client.top) *
            96.0f /
            dpi);
}

D2D1_POINT_2F physicalPointToDip(
    HWND window,
    int x,
    int y)
{
    const UINT dpiValue =
        GetDpiForWindow(
            window);

    const float dpi =
        dpiValue != 0
            ? static_cast<float>(dpiValue)
            : 96.0f;

    return D2D1::Point2F(
        static_cast<float>(x) *
            96.0f /
            dpi,
        static_cast<float>(y) *
            96.0f /
            dpi);
}

PlotRect plotRectForSize(
    const D2D1_SIZE_F& size)
{
    PlotRect rect;
    rect.right =
        std::max(
            rect.left + 10.0f,
            size.width -
                18.0f);

    rect.bottom =
        std::max(
            rect.top + 10.0f,
            size.height -
                40.0f);

    return rect;
}

PlotRect plotRectFor(
    HWND window)
{
    return plotRectForSize(
        clientSizeDip(window));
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

std::wstring formatFrequencyAxisLabel(
    double frequencyHz)
{
    std::wstring label;

    if (frequencyHz >= 1000.0)
    {
        const double khz =
            frequencyHz / 1000.0;

        const double rounded =
            std::round(khz);

        const int precision =
            std::fabs(khz - rounded) < 0.005
                ? 0
                : (khz < 10.0 ? 2 : 1);

        label =
            formatDouble(
                khz,
                precision);
        label += L"k";
    }
    else
    {
        label =
            formatDouble(
                frequencyHz,
                0);
    }

    return label;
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

    const D2D1_POINT_2F mouse =
        physicalPointToDip(
            plotWindow,
            x,
            y);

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
            static_cast<double>(mouse.x) -
            point.x;
        const double dy =
            static_cast<double>(mouse.y) -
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

void updatePlotCursor(
    const App& app,
    HWND plotWindow)
{
    POINT cursor{};
    if (!GetCursorPos(&cursor) ||
        !ScreenToClient(
            plotWindow,
            &cursor))
    {
        SetCursor(
            LoadCursorW(
                nullptr,
                IDC_ARROW));
        return;
    }

    const bool dragging =
        app.draggingFilter >= 0 &&
        GetCapture() == plotWindow;

    const int hit =
        dragging
            ? app.draggingFilter
            : hitTestFilter(
                  app,
                  plotWindow,
                  cursor.x,
                  cursor.y);

    SetCursor(
        LoadCursorW(
            nullptr,
            hit >= 0
                ? IDC_SIZEALL
                : IDC_ARROW));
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
        !app.frequencyTextFormat ||
        !app.gainTextFormat ||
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

    const bool dark =
        app.darkMode;

    target->CreateSolidColorBrush(
        dark
            ? D2D1::ColorF(
                  0.24f,
                  0.24f,
                  0.27f,
                  1.0f)
            : D2D1::ColorF(
                  0.84f,
                  0.84f,
                  0.84f,
                  1.0f),
        &gridBrush);

    target->CreateSolidColorBrush(
        dark
            ? D2D1::ColorF(
                  0.64f,
                  0.64f,
                  0.68f,
                  1.0f)
            : D2D1::ColorF(
                  0.38f,
                  0.38f,
                  0.38f,
                  1.0f),
        &axisBrush);

    target->CreateSolidColorBrush(
        dark
            ? D2D1::ColorF(
                  0.92f,
                  0.92f,
                  0.94f,
                  1.0f)
            : D2D1::ColorF(
                  0.263f,
                  0.369f,
                  0.475f,
                  1.0f),
        &curveBrush);

    target->CreateSolidColorBrush(
        dark
            ? D2D1::ColorF(
                  0.16f,
                  0.16f,
                  0.18f,
                  1.0f)
            : D2D1::ColorF(
                  0.98f,
                  0.98f,
                  0.98f,
                  1.0f),
        &handleBrush);

    target->CreateSolidColorBrush(
        dark
            ? D2D1::ColorF(
                  0.92f,
                  0.92f,
                  0.94f,
                  1.0f)
            : D2D1::ColorF(
                  0.263f,
                  0.369f,
                  0.475f,
                  1.0f),
        &selectedBrush);

    target->BeginDraw();
    target->Clear(
        dark
            ? D2D1::ColorF(
                  0.105f,
                  0.105f,
                  0.12f,
                  1.0f)
            : D2D1::ColorF(
                  0.97f,
                  0.97f,
                  0.97f,
                  1.0f));

    const D2D1_SIZE_F targetSize =
        target->GetSize();

    const PlotRect rect =
        plotRectForSize(
            targetSize);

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
            5.0,
            10.0,
            20.0,
            50.0,
            100.0,
            200.0,
            500.0,
            1000.0,
            2000.0,
            5000.0,
            10000.0,
            20000.0,
            50000.0,
            100000.0,
            200000.0,
            500000.0
        };

        float previousLabelX =
            -1000.0f;

        constexpr float kMinimumLabelSpacing =
            42.0f;

        for (const double frequency :
             frequencyLines)
        {
            if (frequency <
                    app.plotRange.minimumFrequencyHz ||
                frequency >=
                    app.plotRange.maximumFrequencyHz)
            {
                continue;
            }

            // Leave room for the explicit Nyquist label when the last
            // engineering tick is very close to the right boundary.
            if (frequency >
                app.plotRange.maximumFrequencyHz /
                    1.28)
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

            if (point.x -
                    previousLabelX >=
                kMinimumLabelSpacing)
            {
                const std::wstring label =
                    formatFrequencyAxisLabel(
                        frequency);

                const float labelLeft =
                    std::max(
                        0.0f,
                        point.x - 28.0f);

                const float labelRight =
                    std::min(
                        targetSize.width,
                        point.x + 28.0f);

                target->DrawText(
                    label.c_str(),
                    static_cast<UINT32>(
                        label.size()),
                    app.frequencyTextFormat,
                    D2D1::RectF(
                        labelLeft,
                        rect.bottom + 5.0f,
                        labelRight,
                        targetSize.height - 2.0f),
                    axisBrush);

                previousLabelX =
                    point.x;
            }
        }

        // Nyquist is always an explicit right-edge boundary.
        target->DrawLine(
            D2D1::Point2F(
                rect.right,
                rect.top),
            D2D1::Point2F(
                rect.right,
                rect.bottom),
            axisBrush,
            1.4f);

        const std::wstring nyquistLabel =
            formatFrequencyAxisLabel(
                app.plotRange.maximumFrequencyHz);

        target->DrawText(
            nyquistLabel.c_str(),
            static_cast<UINT32>(
                nyquistLabel.size()),
            app.frequencyTextFormat,
            D2D1::RectF(
                std::max(
                    0.0f,
                    rect.right - 28.0f),
                rect.bottom + 5.0f,
                std::min(
                    targetSize.width,
                    rect.right + 28.0f),
                targetSize.height - 2.0f),
            axisBrush);

        const double gainLines[] = {
            18.0,
            12.0,
            6.0,
            0.0,
            -6.0,
            -12.0,
            -18.0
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

            std::wstring label;
            if (gain > 0.0)
                label += L"+";

            label +=
                formatDouble(
                    gain,
                    0);
            label += L" dB";

            target->DrawText(
                label.c_str(),
                static_cast<UINT32>(
                    label.size()),
                app.gainTextFormat,
                D2D1::RectF(
                    1.0f,
                    point.y - 10.0f,
                    rect.left - 7.0f,
                    point.y + 10.0f),
                axisBrush);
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

    const D2D1_POINT_2F mouse =
        physicalPointToDip(
            plotWindow,
            x,
            y);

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
        (static_cast<double>(mouse.x) -
         rect.left) /
        width;

    const double normalizedY =
        (static_cast<double>(mouse.y) -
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

    const std::size_t selected =
        app.presetModel.selectedFilter();

    schedulePreview(app);

    updateFilterListRow(
        app,
        selected);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(
        app,
        finalUpdate);
}

void adjustPlotFilterQ(
    App& app,
    std::size_t filterIndex,
    int wheelSteps)
{
    if (wheelSteps == 0 ||
        !app.presetModel.selectFilter(
            filterIndex))
    {
        return;
    }

    std::string error;

    if (!app.presetModel.adjustSelectedFilterQ(
            wheelSteps,
            error))
    {
        return;
    }

    selectFilterListRow(
        app,
        filterIndex);
    updateFilterListRow(
        app,
        filterIndex);
    updateBandEditors(app);
    updatePresetSummary(app);
    refreshPresetAnalysis(
        app,
        true);
    schedulePreview(app);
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

    case WM_SIZE:
        InvalidateRect(
            window,
            nullptr,
            FALSE);
        return 0;

    case WM_SETCURSOR:
        if (app &&
            LOWORD(lParam) == HTCLIENT)
        {
            updatePlotCursor(
                *app,
                window);
            return TRUE;
        }
        break;

    case WM_MOUSEWHEEL:
        if (app &&
            app->presetModel.loaded())
        {
            POINT point{
                GET_X_LPARAM(lParam),
                GET_Y_LPARAM(lParam)
            };

            if (!ScreenToClient(
                    window,
                    &point))
            {
                break;
            }

            const int hit =
                hitTestFilter(
                    *app,
                    window,
                    point.x,
                    point.y);

            if (hit < 0)
            {
                app->wheelFilter = -1;
                app->wheelDeltaRemainder = 0;
                break;
            }

            if (app->wheelFilter != hit)
            {
                app->wheelFilter = hit;
                app->wheelDeltaRemainder = 0;
            }

            app->wheelDeltaRemainder +=
                GET_WHEEL_DELTA_WPARAM(
                    wParam);

            const int wheelSteps =
                app->wheelDeltaRemainder /
                WHEEL_DELTA;

            app->wheelDeltaRemainder -=
                wheelSteps *
                WHEEL_DELTA;

            if (wheelSteps != 0)
            {
                adjustPlotFilterQ(
                    *app,
                    static_cast<std::size_t>(
                        hit),
                    wheelSteps);
            }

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
                app->wheelFilter =
                    -1;
                app->wheelDeltaRemainder =
                    0;

                SetCapture(window);
                updatePlotCursor(
                    *app,
                    window);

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

            updatePlotCursor(
                *app,
                window);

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
            app->wheelFilter =
                -1;
            app->wheelDeltaRemainder =
                0;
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


constexpr int kMinimumClientWidthDip = 1100;
constexpr int kMinimumClientHeightDip = 700;
constexpr int kInitialClientWidthDip = 1180;
constexpr int kInitialClientHeightDip = 760;

int dipToPx(
    int value,
    UINT dpi)
{
    return MulDiv(
        value,
        static_cast<int>(dpi),
        96);
}

int pxToDip(
    int value,
    UINT dpi)
{
    return MulDiv(
        value,
        96,
        static_cast<int>(dpi));
}

void moveControlDip(
    HWND control,
    UINT dpi,
    int x,
    int y,
    int width,
    int height,
    BOOL repaint = TRUE)
{
    if (!control)
        return;

    MoveWindow(
        control,
        dipToPx(x, dpi),
        dipToPx(y, dpi),
        std::max(
            1,
            dipToPx(width, dpi)),
        std::max(
            1,
            dipToPx(height, dpi)),
        repaint);
}

void layoutControls(
    App& app)
{
    if (!app.window)
        return;

    RECT client{};
    GetClientRect(
        app.window,
        &client);

    const UINT dpi =
        GetDpiForWindow(
            app.window);

    const int clientWidth =
        pxToDip(
            client.right - client.left,
            dpi);

    const int clientHeight =
        pxToDip(
            client.bottom - client.top,
            dpi);

    const int width =
        std::max(
            clientWidth,
            kMinimumClientWidthDip);

    const int height =
        std::max(
            clientHeight,
            kMinimumClientHeightDip);

    constexpr int margin = 18;
    constexpr int columnGap = 20;
    const int innerWidth =
        width - margin * 2;

    const int leftWidth =
        std::clamp(
            static_cast<int>(
                innerWidth * 0.44),
            460,
            540);

    const int rightX =
        margin +
        leftWidth +
        columnGap;

    const int rightWidth =
        std::max(
            360,
            width -
                margin -
                rightX);

    const int backendComboWidth =
        std::clamp(
            innerWidth - 214,
            360,
            520);

    const int presetComboWidth =
        std::clamp(
            innerWidth - 306,
            360,
            520);

    // Centered product header. The ON/OFF switch remains independently
    // anchored at the upper-right edge.
    constexpr int titleWidth = 340;
    moveControlDip(
        app.title,
        dpi,
        (width - titleWidth) / 2,
        10,
        titleWidth,
        34);

    moveControlDip(
        app.bypassButton,
        dpi,
        width - margin - 112,
        12,
        112,
        30);

    constexpr int previewLatencyWidth = 138;
    const int previewLatencyX =
        width -
        margin -
        previewLatencyWidth;

    moveControlDip(
        app.previewLatencyLabel,
        dpi,
        previewLatencyX,
        54,
        previewLatencyWidth,
        20);

    moveControlDip(
        app.previewLatencyCombo,
        dpi,
        previewLatencyX,
        75 + kNativeFieldInsetDip,
        previewLatencyWidth,
        120);

    // ASIO Device section.
    moveControlDip(
        app.backendLabel,
        dpi,
        margin,
        54,
        180,
        20);

    moveControlDip(
        app.backendCombo,
        dpi,
        margin,
        75 + kNativeFieldInsetDip,
        backendComboWidth,
        260);

    moveControlDip(
        app.applyBackendButton,
        dpi,
        margin + backendComboWidth + 10,
        75,
        72,
        30);

    moveControlDip(
        app.refreshBackendButton,
        dpi,
        margin + backendComboWidth + 92,
        75,
        82,
        30);

    moveControlDip(
        app.hardwarePanelButton,
        dpi,
        margin,
        116,
        128,
        30);

    // Development/runtime diagnostic bands are intentionally hidden. Their
    // HWNDs remain alive for internal state/error handling.
    ShowWindow(
        app.configuredText,
        SW_HIDE);
    ShowWindow(
        app.runtimeText,
        SW_HIDE);
    ShowWindow(
        app.backendStateText,
        SW_HIDE);
    ShowWindow(
        app.separator,
        SW_HIDE);

    // EQ Preset section, with a deliberate visual gap after ASIO Device.
    moveControlDip(
        app.presetLabel,
        dpi,
        margin,
        180,
        120,
        20);

    moveControlDip(
        app.presetCombo,
        dpi,
        margin,
        201 + kNativeFieldInsetDip,
        presetComboWidth,
        260);

    moveControlDip(
        app.openPresetButton,
        dpi,
        margin + presetComboWidth + 10,
        201,
        78,
        30);

    moveControlDip(
        app.resetPresetButton,
        dpi,
        margin + presetComboWidth + 98,
        201,
        78,
        30);

    moveControlDip(
        app.savePresetButton,
        dpi,
        margin + presetComboWidth + 186,
        201,
        78,
        30);

    ShowWindow(
        app.presetSummaryText,
        SW_HIDE);
    ShowWindow(
        app.presetPathText,
        SW_HIDE);

    // Bottom-centered playback actions replace the removed development
    // playback-status band.
    constexpr int actionWidth = 92;
    constexpr int actionGap = 10;
    const int actionGroupWidth =
        actionWidth * 2 +
        actionGap;
    const int actionY =
        height -
        margin -
        30;
    const int listenX =
        (width -
         actionGroupWidth) /
        2;
    const int applyX =
        listenX +
        actionWidth +
        actionGap;

    moveControlDip(
        app.listenButton,
        dpi,
        listenX,
        actionY,
        actionWidth,
        30);

    moveControlDip(
        app.publishPresetButton,
        dpi,
        applyX,
        actionY,
        actionWidth,
        30);

    ShowWindow(
        app.localEditNotice,
        SW_HIDE);

    // Editor rows remain bottom-anchored so the list/graph expand with the
    // window without shifting field alignment.
    const int preampLabelY =
        actionY -
        78;
    const int preampEditY =
        preampLabelY +
        22;
    const int bandLabelY =
        preampLabelY -
        58;
    const int bandEditY =
        bandLabelY +
        22;

    constexpr int editorTop = 264;

    moveControlDip(
        app.addBandButton,
        dpi,
        margin,
        editorTop - 28,
        88,
        24);

    moveControlDip(
        app.removeBandButton,
        dpi,
        margin + 98,
        editorTop - 28,
        104,
        24);

    const int filterBottom =
        bandLabelY -
        12;
    const int filterHeight =
        std::max(
            180,
            filterBottom -
                editorTop);

    moveControlDip(
        app.filterList,
        dpi,
        margin,
        editorTop,
        leftWidth,
        filterHeight);

    constexpr int typeWidth = 72;
    constexpr int frequencyWidth = 106;
    constexpr int gainWidth = 80;
    constexpr int qWidth = 72;
    constexpr int editorGap = 10;

    const int typeX =
        margin;
    const int frequencyX =
        typeX +
        typeWidth +
        editorGap;
    const int gainX =
        frequencyX +
        frequencyWidth +
        editorGap;
    const int qX =
        gainX +
        gainWidth +
        editorGap;
    const int updateX =
        qX +
        qWidth +
        editorGap;
    const int updateWidth =
        std::max(
            100,
            margin +
                leftWidth -
                updateX);

    moveControlDip(
        app.typeLabel,
        dpi,
        typeX,
        bandLabelY,
        typeWidth,
        20);

    moveControlDip(
        app.filterTypeCombo,
        dpi,
        typeX,
        bandEditY + kNativeFieldInsetDip,
        typeWidth,
        160);

    moveControlDip(
        app.frequencyLabel,
        dpi,
        frequencyX,
        bandLabelY,
        frequencyWidth,
        20);

    moveControlDip(
        app.frequencyEdit,
        dpi,
        frequencyX,
        bandEditY + kNativeFieldInsetDip,
        frequencyWidth,
        24);

    moveControlDip(
        app.gainLabel,
        dpi,
        gainX,
        bandLabelY,
        gainWidth,
        20);

    moveControlDip(
        app.gainEdit,
        dpi,
        gainX,
        bandEditY + kNativeFieldInsetDip,
        gainWidth,
        24);

    moveControlDip(
        app.qLabel,
        dpi,
        qX,
        bandLabelY,
        qWidth,
        20);

    moveControlDip(
        app.qEdit,
        dpi,
        qX,
        bandEditY + kNativeFieldInsetDip,
        qWidth,
        24);

    moveControlDip(
        app.updateBandButton,
        dpi,
        updateX,
        bandEditY,
        updateWidth,
        30);

    moveControlDip(
        app.preampLabel,
        dpi,
        margin,
        preampLabelY,
        92,
        20);

    moveControlDip(
        app.preampEdit,
        dpi,
        margin,
        preampEditY + kNativeFieldInsetDip,
        92,
        24);

    moveControlDip(
        app.updatePreampButton,
        dpi,
        margin + 102,
        preampEditY,
        126,
        30);

    // EQ graph and its compact runtime/headroom strip share the same left/right
    // edges for visual stability.
    moveControlDip(
        app.plotLabel,
        dpi,
        rightX,
        editorTop,
        rightWidth,
        24);

    const int plotTop =
        editorTop +
        30;
    const int plotBottom =
        preampEditY -
        8;
    const int plotHeight =
        std::max(
            190,
            plotBottom -
                plotTop);

    moveControlDip(
        app.plotWindow,
        dpi,
        rightX,
        plotTop,
        rightWidth,
        plotHeight);

    moveControlDip(
        app.presetStatusText,
        dpi,
        rightX,
        preampEditY,
        rightWidth,
        24);

    InvalidateRect(
        app.plotWindow,
        nullptr,
        TRUE);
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

        app->title =
            createControl(
                0,
                L"STATIC",
                L"InlineEQ ASIO",
                WS_CHILD |
                    WS_VISIBLE |
                    SS_CENTER,
                20,
                14,
                700,
                30,
                window,
                nullptr,
                instance);

        app->bypassButton =
            createControl(
                0,
                L"BUTTON",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_AUTOCHECKBOX,
                1054,
                12,
                112,
                30,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonBypass)),
                instance);

        app->previewLatencyLabel =
            createControl(
                0,
                L"STATIC",
                L"Preview Latency",
                WS_CHILD |
                    WS_VISIBLE,
                1030,
                50,
                138,
                20,
                window,
                nullptr,
                instance);

        app->previewLatencyCombo =
            createControl(
                0,
                L"COMBOBOX",
                L"",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    CBS_DROPDOWNLIST |
                    CBS_OWNERDRAWFIXED |
                    CBS_HASSTRINGS,
                1030,
                73,
                138,
                120,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kComboPreviewLatency)),
                instance);

        initializePreviewLatencyCombo(
            *app);

        app->backendLabel =
            createControl(
                0,
                L"STATIC",
                L"ASIO Device",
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
                    CBS_OWNERDRAWFIXED |
                    CBS_HASSTRINGS |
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
                L"Apply",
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

        app->hardwarePanelButton =
            createControl(
                0,
                L"BUTTON",
                L"Hardware Panel",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                656,
                70,
                128,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonHardwarePanel)),
                instance);

        app->configuredText =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD,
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
                WS_CHILD,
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
                WS_CHILD,
                20,
                156,
                1170,
                24,
                window,
                nullptr,
                instance);

        app->separator =
            createControl(
                0,
                L"STATIC",
                L"",
                WS_CHILD,
                20,
                187,
                1170,
                2,
                window,
                nullptr,
                instance);

        app->presetLabel =
            createControl(
                0,
                L"STATIC",
                L"EQ Preset",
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
                    CBS_OWNERDRAWFIXED |
                    CBS_HASSTRINGS |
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
                L"Open",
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
                L"Reset",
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

        app->savePresetButton =
            createControl(
                0,
                L"BUTTON",
                L"Save",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                648,
                222,
                82,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonSavePreset)),
                instance);

        app->listenButton =
            createControl(
                0,
                L"BUTTON",
                L"Listen",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_AUTOCHECKBOX |
                    BS_PUSHLIKE,
                990,
                690,
                92,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonListen)),
                instance);

        app->publishPresetButton =
            createControl(
                0,
                L"BUTTON",
                L"Apply",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                1092,
                690,
                92,
                28,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonPublishPreset)),
                instance);

        app->presetSummaryText =
            createControl(
                0,
                L"STATIC",
                L"EQ Preset: none",
                WS_CHILD,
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

        app->typeLabel =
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
                    CBS_DROPDOWNLIST |
                    CBS_OWNERDRAWFIXED |
                    CBS_HASSTRINGS,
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

        app->frequencyLabel =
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

        app->gainLabel =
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

        app->qLabel =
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

        app->addBandButton =
            createControl(
                0,
                L"BUTTON",
                L"Add band",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                20,
                238,
                88,
                24,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonAddBand)),
                instance);

        app->removeBandButton =
            createControl(
                0,
                L"BUTTON",
                L"Remove band",
                WS_CHILD |
                    WS_VISIBLE |
                    WS_TABSTOP |
                    BS_PUSHBUTTON,
                118,
                238,
                104,
                24,
                window,
                reinterpret_cast<HMENU>(
                    static_cast<INT_PTR>(
                        kButtonRemoveBand)),
                instance);

        app->preampLabel =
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

        app->plotLabel =
            createControl(
                0,
                L"STATIC",
                L"EQ Graph",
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
                L"Playback: no allocated InlineEQ stream.",
                WS_CHILD |
                    SS_CENTER,
                20,
                736,
                1164,
                24,
                window,
                nullptr,
                instance);

        const HWND controlsToFont[] = {
            app->title,
            app->bypassButton,
            app->previewLatencyLabel,
            app->previewLatencyCombo,
            app->backendLabel,
            app->backendCombo,
            app->applyBackendButton,
            app->refreshBackendButton,
            app->hardwarePanelButton,
            app->configuredText,
            app->runtimeText,
            app->backendStateText,
            app->separator,
            app->presetLabel,
            app->presetCombo,
            app->openPresetButton,
            app->resetPresetButton,
            app->savePresetButton,
            app->listenButton,
            app->publishPresetButton,
            app->presetSummaryText,
            app->presetPathText,
            app->filterList,
            app->typeLabel,
            app->filterTypeCombo,
            app->frequencyLabel,
            app->frequencyEdit,
            app->gainLabel,
            app->gainEdit,
            app->qLabel,
            app->qEdit,
            app->updateBandButton,
            app->addBandButton,
            app->removeBandButton,
            app->preampLabel,
            app->preampEdit,
            app->updatePreampButton,
            app->plotLabel,
            app->presetStatusText,
            app->localEditNotice
        };

        for (HWND control :
             controlsToFont)
        {
            setControlFont(
                control,
                control == app->title &&
                        app->titleFont
                    ? app->titleFont
                    : app->font);
        }

        installThemeSubclasses(
            *app);

        applyTheme(
            *app,
            true);

        EnableWindow(
            app->resetPresetButton,
            FALSE);

        EnableWindow(
            app->savePresetButton,
            FALSE);

        EnableWindow(
            app->addBandButton,
            FALSE);

        EnableWindow(
            app->removeBandButton,
            FALSE);

        EnableWindow(
            app->listenButton,
            FALSE);

        EnableWindow(
            app->publishPresetButton,
            FALSE);

        EnableWindow(
            app->bypassButton,
            FALSE);

        EnableWindow(
            app->hardwarePanelButton,
            FALSE);

        reloadBackendState(
            *app,
            false);

        refreshPresetFiles(
            *app);

        layoutControls(
            *app);

        SetTimer(
            window,
            kRuntimeUiPollTimerId,
            kRuntimeUiPollIntervalMs,
            nullptr);

        return 0;
    }

    case WM_ERASEBKGND:
        if (app &&
            app->darkMode &&
            app->themeBackgroundBrush)
        {
            RECT rect{};
            GetClientRect(
                window,
                &rect);

            FillRect(
                reinterpret_cast<HDC>(
                    wParam),
                &rect,
                app->themeBackgroundBrush);
            return 1;
        }
        break;

    case WM_CTLCOLORSTATIC:
        if (app &&
            app->darkMode &&
            app->themeSurfaceBrush)
        {
            HDC dc =
                reinterpret_cast<HDC>(
                    wParam);

            const DarkThemeColors colors =
                darkThemeColors();

            SetTextColor(
                dc,
                colors.text);
            SetBkColor(
                dc,
                colors.surface);
            SetBkMode(
                dc,
                OPAQUE);

            return reinterpret_cast<LRESULT>(
                app->themeSurfaceBrush);
        }
        break;

    case WM_CTLCOLOREDIT:
        if (app &&
            app->darkMode &&
            app->themeInputBrush)
        {
            HDC dc =
                reinterpret_cast<HDC>(
                    wParam);

            const DarkThemeColors colors =
                darkThemeColors();

            SetTextColor(
                dc,
                colors.text);
            SetBkColor(
                dc,
                colors.input);
            SetBkMode(
                dc,
                OPAQUE);

            return reinterpret_cast<LRESULT>(
                app->themeInputBrush);
        }
        break;

    case WM_CTLCOLORLISTBOX:
        if (app &&
            app->darkMode &&
            app->themeInputBrush)
        {
            HDC dc =
                reinterpret_cast<HDC>(
                    wParam);

            const DarkThemeColors colors =
                darkThemeColors();

            SetTextColor(
                dc,
                colors.text);
            SetBkColor(
                dc,
                colors.input);

            return reinterpret_cast<LRESULT>(
                app->themeInputBrush);
        }
        break;

    case WM_SETTINGCHANGE:
        if (app)
        {
            // Microsoft documents that applications should reload the system
            // settings they consume when WM_SETTINGCHANGE is received.
            applyTheme(
                *app,
                false);
        }
        break;

    case WM_THEMECHANGED:
        if (app)
        {
            applyTheme(
                *app,
                true);
        }
        return 0;

    case WM_GETMINMAXINFO:
        if (app)
        {
            auto* info =
                reinterpret_cast<MINMAXINFO*>(
                    lParam);

            const UINT dpi =
                GetDpiForWindow(
                    window);

            RECT minimum{
                0,
                0,
                dipToPx(
                    kMinimumClientWidthDip,
                    dpi),
                dipToPx(
                    kMinimumClientHeightDip,
                    dpi)
            };

            AdjustWindowRectExForDpi(
                &minimum,
                static_cast<DWORD>(
                    GetWindowLongPtrW(
                        window,
                        GWL_STYLE)),
                FALSE,
                static_cast<DWORD>(
                    GetWindowLongPtrW(
                        window,
                        GWL_EXSTYLE)),
                dpi);

            info->ptMinTrackSize.x =
                minimum.right -
                minimum.left;

            info->ptMinTrackSize.y =
                minimum.bottom -
                minimum.top;
        }
        return 0;

    case WM_SIZE:
        if (app &&
            wParam != SIZE_MINIMIZED)
        {
            layoutControls(
                *app);
        }
        return 0;

    case WM_DPICHANGED:
        if (app)
        {
            const auto* suggested =
                reinterpret_cast<RECT*>(
                    lParam);

            SetWindowPos(
                window,
                nullptr,
                suggested->left,
                suggested->top,
                suggested->right -
                    suggested->left,
                suggested->bottom -
                    suggested->top,
                SWP_NOZORDER |
                    SWP_NOACTIVATE);

            layoutControls(
                *app);
        }
        return 0;

    case WM_TIMER:
        if (!app)
            break;

        if (wParam ==
            kPreviewPublishTimerId)
        {
            if (!app->listenEnabled)
            {
                KillTimer(
                    window,
                    kPreviewPublishTimerId);
                return 0;
            }

            submitPreviewNow(*app);
            return 0;
        }

        if (wParam ==
            kBypassPollTimerId)
        {
            refreshBypassStatus(*app);

            if (app->bypassResult !=
                    InlineEqBypassClient::Result::Success ||
                app->bypassState.requestedEnabled ==
                    app->bypassState.appliedEnabled)
            {
                KillTimer(
                    window,
                    kBypassPollTimerId);
            }

            return 0;
        }

        if (wParam ==
            kBackendPanelForegroundTimerId)
        {
            if (promoteNewBackendPanelWindow(
                    *app))
            {
                return 0;
            }

            if (GetTickCount64() >=
                app->backendPanelForegroundDeadline)
            {
                clearBackendPanelForegroundPromotion(
                    *app);
            }

            return 0;
        }

        if (wParam ==
            kRuntimeUiPollTimerId)
        {
            const auto previousAvailability =
                app->runtimeAvailability;
            const double previousSampleRate =
                app->runtimeSampleRate;
            const bool previousStreamActive =
                app->runtimeStreamActive;

            refreshRuntime(*app);
            refreshBackendPanelCapability(*app);
            updateBackendState(*app);

            const bool runtimeChanged =
                previousAvailability !=
                    app->runtimeAvailability ||
                previousStreamActive !=
                    app->runtimeStreamActive ||
                std::fabs(
                    previousSampleRate -
                    app->runtimeSampleRate) >
                    0.5;

            // Runtime allocation can become visible before its live-preset
            // and preview control endpoints finish coming online. Retry only
            // while an active stream is still missing either capability, so
            // Apply/Listen become available without reopening the Control
            // Panel while successful steady-state behavior remains unchanged.
            const bool liveControlsNeedRetry =
                app->runtimeAvailability ==
                    InlineEqControlPanelState::RuntimeAvailability::Available &&
                app->runtimeStreamActive &&
                (!app->livePublication.serverAvailable ||
                 app->previewResult !=
                     InlineEqPreviewClient::RequestResult::Success);

            if (runtimeChanged ||
                liveControlsNeedRetry)
            {
                refreshLivePublicationCapability(*app);
                refreshPreviewStatus(*app);
                refreshBypassStatus(*app);
            }

            if (runtimeChanged &&
                app->presetModel.loaded())
            {
                refreshPresetAnalysis(
                    *app,
                    true);
            }

            return 0;
        }

        break;

    case WM_COMMAND:
        if (!app)
            break;

        if (HIWORD(wParam) ==
            EN_KILLFOCUS)
        {
            switch (LOWORD(wParam))
            {
            case kEditFrequency:
                normalizeEditorEditIfValid(
                    app->frequencyEdit,
                    InlineEqPresetEditor::EditorNumericField::FrequencyHz);
                return 0;

            case kEditGain:
                normalizeEditorEditIfValid(
                    app->gainEdit,
                    InlineEqPresetEditor::EditorNumericField::GainDb);
                return 0;

            case kEditQ:
                normalizeEditorEditIfValid(
                    app->qEdit,
                    InlineEqPresetEditor::EditorNumericField::Q);
                return 0;

            case kEditPreamp:
                normalizeEditorEditIfValid(
                    app->preampEdit,
                    InlineEqPresetEditor::EditorNumericField::PreampDb);
                return 0;

            default:
                break;
            }
        }

        if (LOWORD(wParam) ==
                kComboPreviewLatency &&
            HIWORD(wParam) ==
                CBN_SELCHANGE)
        {
            if (!applyPreviewLatencySelection(
                    *app))
            {
                MessageBoxW(
                    window,
                    L"Preview Latency could not be updated. The previous setting remains active.",
                    kWindowTitle,
                    MB_OK | MB_ICONERROR);
            }

            return 0;
        }

        if (LOWORD(wParam) ==
                kComboBackend &&
            HIWORD(wParam) ==
                CBN_SELCHANGE)
        {
            updateBackendState(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonBypass &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            toggleBypass(*app);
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
                kButtonHardwarePanel &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            launchBackendHardwarePanel(
                *app);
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
                kButtonSavePreset &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            savePresetAs(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonListen &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            toggleListen(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonPublishPreset &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            publishWorkingPreset(*app);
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
                kButtonAddBand &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            addBand(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonRemoveBand &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            removeBand(*app);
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

    case WM_MEASUREITEM:
        if (app)
        {
            auto* measure =
                reinterpret_cast<MEASUREITEMSTRUCT*>(
                    lParam);

            if (measure &&
                measure->CtlType ==
                    ODT_COMBOBOX &&
                isEditorComboId(
                    measure->CtlID))
            {
                HWND combo =
                    GetDlgItem(
                        window,
                        static_cast<int>(
                            measure->CtlID));

                const UINT dpi =
                    combo
                        ? GetDpiForWindow(
                              combo)
                        : GetDpiForWindow(
                              window);

                measure->itemHeight =
                    static_cast<UINT>(
                        MulDiv(
                            21,
                            dpi != 0
                                ? static_cast<int>(dpi)
                                : 96,
                            96));

                return TRUE;
            }
        }
        break;

    case WM_DRAWITEM:
        if (app)
        {
            const auto* draw =
                reinterpret_cast<DRAWITEMSTRUCT*>(
                    lParam);

            if (draw &&
                draw->CtlType ==
                    ODT_COMBOBOX &&
                isEditorComboId(
                    draw->CtlID))
            {
                drawEditorComboItem(
                    *app,
                    *draw);
                return TRUE;
            }
        }
        break;

    case WM_NOTIFY:
        if (app)
        {
            const auto* header =
                reinterpret_cast<NMHDR*>(
                    lParam);

            if (header &&
                header->code ==
                    NM_CUSTOMDRAW &&
                header->hwndFrom ==
                    app->filterList)
            {
                auto* draw =
                    reinterpret_cast<NMLVCUSTOMDRAW*>(
                        lParam);

                if (draw->nmcd.dwDrawStage ==
                    CDDS_PREPAINT)
                {
                    return
                        CDRF_NOTIFYITEMDRAW;
                }

                if (draw->nmcd.dwDrawStage ==
                    CDDS_ITEMPREPAINT)
                {
                    const int item =
                        static_cast<int>(
                            draw->nmcd.dwItemSpec);

                    const bool selected =
                        (ListView_GetItemState(
                             app->filterList,
                             item,
                             LVIS_SELECTED) &
                         LVIS_SELECTED) != 0;

                    if (selected)
                    {
                        // The themed list-view otherwise paints its native
                        // focused selection (Windows accent blue) over clrTextBk.
                        // Suppress that state so the editor's monochrome palette
                        // is the only selection renderer in focused/inactive states.
                        draw->nmcd.uItemState &=
                            ~static_cast<UINT>(
                                CDIS_SELECTED |
                                CDIS_FOCUS);

                        const SelectionColors selection =
                            editorSelectionColors(
                                *app);

                        draw->clrText =
                            selection.text;

                        draw->clrTextBk =
                            selection.background;
                    }
                    else if (app->darkMode)
                    {
                        const DarkThemeColors colors =
                            darkThemeColors();

                        draw->clrText =
                            colors.text;

                        draw->clrTextBk =
                            colors.input;
                    }
                    else
                    {
                        draw->clrText =
                            GetSysColor(
                                COLOR_WINDOWTEXT);

                        draw->clrTextBk =
                            GetSysColor(
                                COLOR_WINDOW);
                    }

                    return
                        CDRF_NEWFONT;
                }
            }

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

    case WM_CLOSE:
        if (app &&
            app->listenEnabled)
        {
            toggleListen(*app);

            if (app->listenEnabled)
            {
                MessageBoxW(
                    window,
                    L"Committed playback could not be restored. The panel will remain open so Listen is not falsely abandoned.",
                    kWindowTitle,
                    MB_OK | MB_ICONERROR);
                return 0;
            }
        }

        DestroyWindow(window);
        return 0;

    case WM_DESTROY:
        if (app)
        {
            KillTimer(
                window,
                kPreviewPublishTimerId);
            KillTimer(
                window,
                kBypassPollTimerId);
            KillTimer(
                window,
                kRuntimeUiPollTimerId);
            KillTimer(
                window,
                kBackendPanelForegroundTimerId);

            if (app->listenEnabled)
            {
                InlineEqPreviewClient::State restored;
                const auto restoreResult =
                    InlineEqPreviewClient::restoreCommitted(
                        restored);

                if (restoreResult ==
                    InlineEqPreviewClient::RequestResult::Success)
                {
                    app->previewState =
                        std::move(restored);
                    app->listenEnabled =
                        false;
                }
            }

            releaseListenOwner(*app);

            if (!app->stagingPresetPath.empty())
            {
                DeleteFileW(
                    app->stagingPresetPath.c_str());
            }

            if (app->gainTextFormat)
            {
                app->gainTextFormat->Release();
                app->gainTextFormat = nullptr;
            }

            if (app->frequencyTextFormat)
            {
                app->frequencyTextFormat->Release();
                app->frequencyTextFormat = nullptr;
            }

            if (app->dwriteFactory)
            {
                app->dwriteFactory->Release();
                app->dwriteFactory = nullptr;
            }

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

            deleteBrush(
                app->themeBackgroundBrush);
            deleteBrush(
                app->themeSurfaceBrush);
            deleteBrush(
                app->themeInputBrush);
            deleteBrush(
                app->themeButtonBrush);
            deleteBrush(
                app->themeButtonHotBrush);
            deleteBrush(
                app->themeButtonPressedBrush);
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
            IDC_ARROW);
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
            instance,
            MAKEINTRESOURCEW(
                IDI_INLINEEQ_APP_ICON));

    if (!windowClass.hIcon)
    {
        windowClass.hIcon =
            LoadIconW(
                nullptr,
                IDI_APPLICATION);
    }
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

    if (FAILED(
            DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED,
                __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(
                    &app.dwriteFactory))))
    {
        app.d2dFactory->Release();
        app.d2dFactory = nullptr;
        return 5;
    }

    if (FAILED(
            app.dwriteFactory->CreateTextFormat(
                L"Segoe UI",
                nullptr,
                DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                11.0f,
                L"",
                &app.frequencyTextFormat)) ||
        FAILED(
            app.dwriteFactory->CreateTextFormat(
                L"Segoe UI",
                nullptr,
                DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                11.0f,
                L"",
                &app.gainTextFormat)))
    {
        if (app.gainTextFormat)
            app.gainTextFormat->Release();
        if (app.frequencyTextFormat)
            app.frequencyTextFormat->Release();
        app.dwriteFactory->Release();
        app.d2dFactory->Release();
        app.gainTextFormat = nullptr;
        app.frequencyTextFormat = nullptr;
        app.dwriteFactory = nullptr;
        app.d2dFactory = nullptr;
        return 6;
    }

    app.frequencyTextFormat->SetTextAlignment(
        DWRITE_TEXT_ALIGNMENT_CENTER);
    app.frequencyTextFormat->SetParagraphAlignment(
        DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    app.frequencyTextFormat->SetWordWrapping(
        DWRITE_WORD_WRAPPING_NO_WRAP);

    app.gainTextFormat->SetTextAlignment(
        DWRITE_TEXT_ALIGNMENT_TRAILING);
    app.gainTextFormat->SetParagraphAlignment(
        DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    app.gainTextFormat->SetWordWrapping(
        DWRITE_WORD_WRAPPING_NO_WRAP);

    const DWORD windowStyle =
        WS_OVERLAPPEDWINDOW;

    const UINT initialDpi =
        GetDpiForSystem();

    RECT initialClient{
        0,
        0,
        dipToPx(
            kInitialClientWidthDip,
            initialDpi),
        dipToPx(
            kInitialClientHeightDip,
            initialDpi)
    };

    AdjustWindowRectExForDpi(
        &initialClient,
        windowStyle,
        FALSE,
        0,
        initialDpi);

    HWND window =
        CreateWindowExW(
            0,
            kWindowClass,
            kWindowTitle,
            windowStyle,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            initialClient.right -
                initialClient.left,
            initialClient.bottom -
                initialClient.top,
            nullptr,
            nullptr,
            instance,
            &app);

    if (!window)
    {
        app.gainTextFormat->Release();
        app.frequencyTextFormat->Release();
        app.dwriteFactory->Release();
        app.d2dFactory->Release();
        app.gainTextFormat = nullptr;
        app.frequencyTextFormat = nullptr;
        app.dwriteFactory = nullptr;
        app.d2dFactory = nullptr;
        return 7;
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
