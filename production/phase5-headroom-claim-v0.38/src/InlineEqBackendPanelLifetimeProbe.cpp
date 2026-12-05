#include "BackendPanelLifetime.h"

#include <cstdio>
#include <windows.h>

namespace
{
struct CloseContext
{
    HWND window = nullptr;
};

DWORD WINAPI closeWindowWorker(
    void* contextValue)
{
    auto* context =
        static_cast<CloseContext*>(
            contextValue);

    Sleep(100);

    if (context &&
        context->window)
    {
        PostMessageW(
            context->window,
            WM_CLOSE,
            0,
            0);
    }

    return 0;
}
} // namespace

int main()
{
    HWND owner =
        CreateWindowExW(
            WS_EX_TOOLWINDOW,
            L"STATIC",
            L"InlineEQ lifetime probe owner",
            WS_OVERLAPPED,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            1,
            1,
            nullptr,
            nullptr,
            GetModuleHandleW(nullptr),
            nullptr);

    if (!owner)
        return 1;

    if (InlineEqBackendPanelLifetime::waitForPanelWindows(
            owner,
            0))
    {
        DestroyWindow(owner);
        return 2;
    }

    HWND panel =
        CreateWindowExW(
            0,
            L"STATIC",
            L"InlineEQ synthetic modeless vendor panel",
            WS_OVERLAPPEDWINDOW |
                WS_VISIBLE,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            240,
            120,
            owner,
            nullptr,
            GetModuleHandleW(nullptr),
            nullptr);

    if (!panel)
    {
        DestroyWindow(owner);
        return 3;
    }

    CloseContext context;
    context.window = panel;

    HANDLE worker =
        CreateThread(
            nullptr,
            0,
            closeWindowWorker,
            &context,
            0,
            nullptr);

    if (!worker)
    {
        DestroyWindow(panel);
        DestroyWindow(owner);
        return 4;
    }

    const bool observed =
        InlineEqBackendPanelLifetime::waitForPanelWindows(
            owner,
            0);

    WaitForSingleObject(
        worker,
        INFINITE);
    CloseHandle(
        worker);

    const bool panelClosed =
        !IsWindow(panel);

    if (IsWindow(panel))
        DestroyWindow(panel);

    DestroyWindow(owner);

    if (!observed ||
        !panelClosed)
    {
        return 5;
    }

    std::printf(
        "BACKEND_PANEL_LIFETIME_TESTS=PASS\n");
    return 0;
}
