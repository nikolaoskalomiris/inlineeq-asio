#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cwchar>
#include "InlineEqControl.h"

int wmain(int argc, wchar_t** argv)
{
    using namespace YamahaInlineEqControl;

    if (argc != 2)
    {
        std::fwprintf(stderr, L"Usage: YamahaInlineEQControl.exe on|off|toggle|status\n");
        return 2;
    }

    HANDLE mapping = OpenFileMappingW(
        FILE_MAP_ALL_ACCESS, FALSE, kMappingName);

    if (!mapping)
    {
        std::fwprintf(stderr,
            L"Inline EQ proxy control mapping is not available. Is the proxy running?\n");
        return 3;
    }

    auto* control = static_cast<ControlBlock*>(
        MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0,
                      sizeof(ControlBlock)));

    if (!control)
    {
        std::fwprintf(stderr, L"MapViewOfFile failed: %lu\n", GetLastError());
        CloseHandle(mapping);
        return 4;
    }

    if (control->magic != kMagic || control->version != kVersion)
    {
        std::fwprintf(stderr, L"Unexpected control block version.\n");
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 5;
    }

    const wchar_t* command = argv[1];

    if (_wcsicmp(command, L"on") == 0)
        InterlockedExchange(&control->enabled, 1);
    else if (_wcsicmp(command, L"off") == 0)
        InterlockedExchange(&control->enabled, 0);
    else if (_wcsicmp(command, L"toggle") == 0)
    {
        for (;;)
        {
            const LONG oldValue = InterlockedCompareExchange(
                &control->enabled, 0, 0);
            const LONG newValue = oldValue ? 0 : 1;

            if (InterlockedCompareExchange(
                    &control->enabled,
                    newValue,
                    oldValue) == oldValue)
            {
                break;
            }
        }
    }
    else if (_wcsicmp(command, L"status") != 0)
    {
        std::fwprintf(stderr, L"Unknown command: %ls\n", command);
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 2;
    }

    const LONG enabled = InterlockedCompareExchange(
        &control->enabled, 0, 0);
    const LONG appliedEnabled = InterlockedCompareExchange(
        &control->appliedEnabled, 0, 0);

    std::wprintf(
        L"InlineEQ requested: %ls\n"
        L"InlineEQ callback-applied: %ls\n",
        enabled ? L"ON" : L"OFF",
        appliedEnabled ? L"ON" : L"OFF");

    UnmapViewOfFile(control);
    CloseHandle(mapping);
    return 0;
}
