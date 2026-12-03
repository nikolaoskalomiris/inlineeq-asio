#include <windows.h>
#include <commctrl.h>

#include <algorithm>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

#include "BackendCatalog.h"
#include "ControlPanelState.h"
#include "RuntimeStatusClient.h"

namespace
{
constexpr CLSID kInlineEqProxyClsid = {
    0x2cf1e84c, 0x3ac5, 0x4a4d,
    {0x9b, 0x9f, 0x7c, 0x39, 0xda, 0x21, 0xe8, 0x01}
};

constexpr wchar_t kWindowClass[] =
    L"InlineEqControlPanelWindow";
constexpr wchar_t kWindowTitle[] =
    L"InlineEQ ASIO Control Panel";

constexpr int kComboBackend = 1001;
constexpr int kButtonApply = 1002;
constexpr int kButtonRefresh = 1003;

struct App
{
    HWND window = nullptr;
    HWND backendCombo = nullptr;
    HWND applyButton = nullptr;
    HWND refreshButton = nullptr;
    HWND configuredText = nullptr;
    HWND runtimeText = nullptr;
    HWND stateText = nullptr;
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

    InlineEqControlPanelState::Evaluation evaluation;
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
    SendMessageW(
        control,
        WM_SETFONT,
        reinterpret_cast<WPARAM>(font),
        TRUE);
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

        std::wstring text = L"Runtime backend: ";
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

void updateState(App& app)
{
    InlineEqControlPanelState::Inputs inputs;
    inputs.configuredClsid = configuredClsid(app);
    inputs.selectedClsid = selectedClsid(app);
    inputs.runtimeClsid = app.runtimeClsid;
    inputs.runtimeAvailability =
        app.runtimeAvailability;

    app.evaluation =
        InlineEqControlPanelState::evaluate(inputs);

    EnableWindow(
        app.applyButton,
        app.evaluation.applyEnabled ? TRUE : FALSE);

    SetWindowTextW(
        app.stateText,
        app.evaluation.message.c_str());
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

    if (configuredIndex >= 0)
    {
        SendMessageW(
            app.backendCombo,
            CB_SETCURSEL,
            static_cast<WPARAM>(configuredIndex),
            0);
    }
    else
    {
        SendMessageW(
            app.backendCombo,
            CB_SETCURSEL,
            static_cast<WPARAM>(-1),
            0);
    }
}

bool reloadAll(App& app, bool showErrors)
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
    updateState(app);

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

    reloadAll(app, true);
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
    HINSTANCE instance)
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
        nullptr);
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

    App* app = appFrom(window);

    switch (message)
    {
    case WM_CREATE:
    {
        if (!app)
            return -1;

        app->window = window;

        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);

        if (SystemParametersInfoW(
                SPI_GETNONCLIENTMETRICS,
                sizeof(metrics),
                &metrics,
                0))
        {
            app->font = CreateFontIndirectW(
                &metrics.lfMessageFont);

            LOGFONTW titleLogFont =
                metrics.lfMessageFont;
            titleLogFont.lfHeight =
                static_cast<LONG>(
                    titleLogFont.lfHeight * 1.45);
            titleLogFont.lfWeight = FW_SEMIBOLD;

            app->titleFont =
                CreateFontIndirectW(
                    &titleLogFont);
        }

        HINSTANCE instance =
            reinterpret_cast<HINSTANCE>(
                GetWindowLongPtrW(
                    window,
                    GWLP_HINSTANCE));

        HWND title = createControl(
            0, L"STATIC", L"InlineEQ ASIO",
            WS_CHILD | WS_VISIBLE,
            24, 20, 580, 30,
            window, nullptr, instance);

        HWND backendLabel = createControl(
            0, L"STATIC", L"Audio backend",
            WS_CHILD | WS_VISIBLE,
            24, 64, 200, 22,
            window, nullptr, instance);

        app->backendCombo = createControl(
            0, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                CBS_DROPDOWNLIST | WS_VSCROLL,
            24, 86, 398, 300,
            window,
            reinterpret_cast<HMENU>(
                static_cast<INT_PTR>(
                    kComboBackend)),
            instance);

        app->applyButton = createControl(
            0, L"BUTTON", L"Apply",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                BS_PUSHBUTTON,
            438, 84, 76, 28,
            window,
            reinterpret_cast<HMENU>(
                static_cast<INT_PTR>(
                    kButtonApply)),
            instance);

        app->refreshButton = createControl(
            0, L"BUTTON", L"Refresh",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                BS_PUSHBUTTON,
            524, 84, 82, 28,
            window,
            reinterpret_cast<HMENU>(
                static_cast<INT_PTR>(
                    kButtonRefresh)),
            instance);

        app->configuredText = createControl(
            0, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE,
            24, 132, 582, 24,
            window, nullptr, instance);

        app->runtimeText = createControl(
            0, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE,
            24, 162, 582, 42,
            window, nullptr, instance);

        app->stateText = createControl(
            0, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE,
            24, 208, 582, 44,
            window, nullptr, instance);

        HWND note = createControl(
            0, L"STATIC",
            L"Backend changes never retarget an allocated stream. "
            L"They apply on the next backend initialization.",
            WS_CHILD | WS_VISIBLE,
            24, 268, 582, 38,
            window, nullptr, instance);

        for (HWND control : {
                 title,
                 backendLabel,
                 app->backendCombo,
                 app->applyButton,
                 app->refreshButton,
                 app->configuredText,
                 app->runtimeText,
                 app->stateText,
                 note})
        {
            if (control)
            {
                setControlFont(
                    control,
                    control == title &&
                            app->titleFont
                        ? app->titleFont
                        : app->font);
            }
        }

        reloadAll(*app, false);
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
            updateState(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonApply &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            applyBackend(*app);
            return 0;
        }

        if (LOWORD(wParam) ==
                kButtonRefresh &&
            HIWORD(wParam) ==
                BN_CLICKED)
        {
            reloadAll(*app, true);
            return 0;
        }
        break;

    case WM_DESTROY:
        if (app)
        {
            if (app->font)
            {
                DeleteObject(app->font);
                app->font = nullptr;
            }

            if (app->titleFont)
            {
                DeleteObject(app->titleFont);
                app->titleFont = nullptr;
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
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style =
        CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = windowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor =
        LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon =
        LoadIconW(nullptr, IDI_APPLICATION);
    windowClass.hbrBackground =
        reinterpret_cast<HBRUSH>(
            COLOR_WINDOW + 1);
    windowClass.lpszClassName =
        kWindowClass;
    windowClass.hIconSm =
        windowClass.hIcon;

    if (!RegisterClassExW(&windowClass))
        return 2;

    App app;

    HWND window = CreateWindowExW(
        0,
        kWindowClass,
        kWindowTitle,
        WS_OVERLAPPED |
            WS_CAPTION |
            WS_SYSMENU |
            WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        650,
        355,
        nullptr,
        nullptr,
        instance,
        &app);

    if (!window)
        return 3;

    ShowWindow(window, showCommand);
    UpdateWindow(window);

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
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    return static_cast<int>(
        message.wParam);
}
