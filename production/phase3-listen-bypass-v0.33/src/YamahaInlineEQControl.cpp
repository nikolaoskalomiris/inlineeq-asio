#include <cstdio>
#include <cwchar>

#include "BypassClient.h"

int wmain(int argc, wchar_t** argv)
{
    using namespace InlineEqBypassClient;

    if (argc != 2)
    {
        std::fwprintf(
            stderr,
            L"Usage: YamahaInlineEQControl.exe on|off|toggle|status\n");
        return 2;
    }

    const wchar_t* command =
        argv[1];

    State state;
    Result result =
        Result::Success;

    if (_wcsicmp(command, L"on") == 0)
    {
        result =
            setEnabled(
                true,
                state);
    }
    else if (_wcsicmp(command, L"off") == 0)
    {
        result =
            setEnabled(
                false,
                state);
    }
    else if (_wcsicmp(command, L"toggle") == 0)
    {
        result =
            toggle(
                state);
    }
    else if (_wcsicmp(command, L"status") == 0)
    {
        result =
            status(
                state);
    }
    else
    {
        std::fwprintf(
            stderr,
            L"Unknown command: %ls\n",
            command);
        return 2;
    }

    if (result != Result::Success)
    {
        std::fwprintf(
            stderr,
            L"%ls\n",
            state.error.c_str());
        return static_cast<int>(
            result);
    }

    std::wprintf(
        L"InlineEQ requested: %ls\n"
        L"InlineEQ callback-applied: %ls\n",
        state.requestedEnabled
            ? L"ON"
            : L"OFF",
        state.appliedEnabled
            ? L"ON"
            : L"OFF");

    return 0;
}
