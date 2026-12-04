#include "BackendPanelLifetime.h"

namespace
{
struct VisibleWindowScan
{
    DWORD processId = 0;
    HWND excludedWindow = nullptr;
    bool found = false;
};

BOOL CALLBACK scanVisibleProcessWindow(
    HWND window,
    LPARAM contextValue)
{
    auto* context =
        reinterpret_cast<VisibleWindowScan*>(
            contextValue);

    if (!context ||
        window == context->excludedWindow ||
        !IsWindowVisible(window))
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
        context->found = true;
        return FALSE;
    }

    return TRUE;
}

bool hasVisibleVendorWindow(
    HWND ownerWindow)
{
    VisibleWindowScan context;
    context.processId =
        GetCurrentProcessId();
    context.excludedWindow =
        ownerWindow;

    EnumWindows(
        scanVisibleProcessWindow,
        reinterpret_cast<LPARAM>(
            &context));

    return context.found;
}

bool pumpPendingMessages()
{
    MSG message{};

    while (PeekMessageW(
        &message,
        nullptr,
        0,
        0,
        PM_REMOVE))
    {
        if (message.message ==
            WM_QUIT)
        {
            return false;
        }

        TranslateMessage(
            &message);
        DispatchMessageW(
            &message);
    }

    return true;
}
} // namespace

namespace InlineEqBackendPanelLifetime
{
bool waitForPanelWindows(
    HWND ownerWindow,
    DWORD initialGraceMs)
{
    const ULONGLONG start =
        GetTickCount64();

    bool observedPanel = false;

    for (;;)
    {
        if (!pumpPendingMessages())
            return observedPanel;

        const bool visible =
            hasVisibleVendorWindow(
                ownerWindow);

        if (visible)
            observedPanel = true;

        if (observedPanel &&
            !visible)
        {
            return true;
        }

        if (!observedPanel &&
            GetTickCount64() - start >=
                initialGraceMs)
        {
            return false;
        }

        MsgWaitForMultipleObjectsEx(
            0,
            nullptr,
            25,
            QS_ALLINPUT,
            MWMO_INPUTAVAILABLE);
    }
}
} // namespace InlineEqBackendPanelLifetime
