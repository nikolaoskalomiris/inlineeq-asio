#pragma once

#include <windows.h>

namespace InlineEqBackendPanelLifetime
{
// Keep the helper's STA/backend object alive for modeless vendor panels that
// return from IASIO::controlPanel() before their top-level window closes.
// Returns true if at least one visible vendor top-level window was observed.
bool waitForPanelWindows(
    HWND ownerWindow,
    DWORD initialGraceMs = 1000);
} // namespace InlineEqBackendPanelLifetime
