#include "BypassClient.h"
#include "InlineEqControl.h"

#include <windows.h>

#include <cstdio>

namespace
{
bool expectState(
    const char* label,
    const InlineEqBypassClient::State& state,
    bool requested,
    bool applied)
{
    if (state.requestedEnabled != requested ||
        state.appliedEnabled != applied)
    {
        std::fprintf(
            stderr,
            "%s state mismatch: requested=%d applied=%d\n",
            label,
            state.requestedEnabled ? 1 : 0,
            state.appliedEnabled ? 1 : 0);
        return false;
    }

    return true;
}
} // namespace

int main()
{
    using namespace InlineEqBypassClient;
    using namespace YamahaInlineEqControl;

    HANDLE existing =
        OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            kMappingName);

    if (existing)
    {
        CloseHandle(existing);
        std::fprintf(
            stderr,
            "bypass mapping already exists; run this probe with the proxy stream closed\n");
        return 20;
    }

    HANDLE mapping =
        CreateFileMappingW(
            INVALID_HANDLE_VALUE,
            nullptr,
            PAGE_READWRITE,
            0,
            sizeof(ControlBlock),
            kMappingName);

    if (!mapping ||
        GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (mapping)
            CloseHandle(mapping);
        std::fprintf(
            stderr,
            "could not create isolated bypass mapping\n");
        return 21;
    }

    auto* control =
        static_cast<ControlBlock*>(
            MapViewOfFile(
                mapping,
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(ControlBlock)));

    if (!control)
    {
        CloseHandle(mapping);
        std::fprintf(
            stderr,
            "could not map isolated bypass block\n");
        return 22;
    }

    control->magic = kMagic;
    control->version = kVersion;
    InterlockedExchange(
        &control->enabled,
        1);
    InterlockedExchange(
        &control->appliedEnabled,
        1);

    State state;

    if (status(state) != Result::Success ||
        !expectState(
            "initial status",
            state,
            true,
            true))
    {
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 23;
    }

    if (setEnabled(false, state) != Result::Success ||
        !expectState(
            "request off before callback",
            state,
            false,
            true))
    {
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 24;
    }

    InterlockedExchange(
        &control->appliedEnabled,
        0);

    if (status(state) != Result::Success ||
        !expectState(
            "applied off",
            state,
            false,
            false))
    {
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 25;
    }

    if (toggle(state) != Result::Success ||
        !expectState(
            "toggle on before callback",
            state,
            true,
            false))
    {
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 26;
    }

    InterlockedExchange(
        &control->appliedEnabled,
        1);

    if (setEnabled(true, state) != Result::Success ||
        !expectState(
            "idempotent on",
            state,
            true,
            true))
    {
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 27;
    }

    control->version =
        kVersion + 1;

    if (status(state) != Result::ProtocolError ||
        static_cast<int>(Result::ProtocolError) != 5)
    {
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        std::fprintf(
            stderr,
            "protocol error class/exit code mismatch\n");
        return 28;
    }

    control->version =
        kVersion;

    UnmapViewOfFile(control);
    CloseHandle(mapping);

    if (status(state) != Result::Unavailable ||
        static_cast<int>(Result::Unavailable) != 3)
    {
        std::fprintf(
            stderr,
            "unavailable error class/exit code mismatch\n");
        return 29;
    }

    if (static_cast<int>(Result::MappingError) != 4)
    {
        std::fprintf(
            stderr,
            "mapping error exit code mismatch\n");
        return 30;
    }

    std::printf(
        "BYPASS_CLIENT_TESTS=PASS\n");
    return 0;
}
