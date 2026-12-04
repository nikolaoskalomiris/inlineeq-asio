#include "ControlPanelState.h"

#include <cstdio>

namespace
{
bool expect(
    const char* name,
    const InlineEqControlPanelState::Evaluation& value,
    bool applyEnabled,
    bool restartRequired,
    const wchar_t* message)
{
    if (value.applyEnabled != applyEnabled ||
        value.restartRequired != restartRequired ||
        value.message != message)
    {
        std::fprintf(stderr, "%s failed\n", name);
        return false;
    }
    return true;
}

bool expectHardware(
    const char* name,
    const InlineEqControlPanelState::HardwarePanelEvaluation& value,
    bool launchEnabled,
    const wchar_t* message)
{
    if (value.launchEnabled != launchEnabled ||
        value.message != message)
    {
        std::fprintf(stderr, "%s failed\n", name);
        return false;
    }
    return true;
}
} // namespace

int main()
{
    using namespace InlineEqControlPanelState;

    bool ok = true;

    ok &= expect(
        "active-match",
        evaluate({
            L"{A}", L"{A}", L"{A}",
            RuntimeAvailability::Available}),
        false,
        false,
        L"Active backend matches saved configuration.");

    ok &= expect(
        "dirty-active-different",
        evaluate({
            L"{A}", L"{B}", L"{A}",
            RuntimeAvailability::Available}),
        true,
        false,
        L"Unsaved backend selection. Applying it will require restarting "
        L"the audio host.");

    ok &= expect(
        "dirty-selected-already-active",
        evaluate({
            L"{A}", L"{B}", L"{B}",
            RuntimeAvailability::Available}),
        true,
        true,
        L"Unsaved backend selection. The active backend already matches "
        L"this selection.");

    ok &= expect(
        "restart-required",
        evaluate({
            L"{B}", L"{B}", L"{A}",
            RuntimeAvailability::Available}),
        false,
        true,
        L"RESTART REQUIRED - saved backend differs from the active backend.");

    ok &= expect(
        "no-stream",
        evaluate({
            L"{B}", L"{B}", L"",
            RuntimeAvailability::Unavailable}),
        false,
        false,
        L"No allocated InlineEQ stream. Saved backend will apply on "
        L"next start.");

    ok &= expect(
        "dirty-no-stream",
        evaluate({
            L"{A}", L"{B}", L"",
            RuntimeAvailability::Unavailable}),
        true,
        false,
        L"Unsaved backend selection. It will apply on the next audio host "
        L"start.");

    ok &= expect(
        "runtime-error",
        evaluate({
            L"{A}", L"{A}", L"",
            RuntimeAvailability::Error}),
        false,
        false,
        L"Saved backend is set, but runtime state is unavailable.");

    ok &= expect(
        "no-selection",
        evaluate({
            L"{A}", L"", L"{A}",
            RuntimeAvailability::Available}),
        false,
        false,
        L"No backend is selected.");

    ok &= expectHardware(
        "hardware-ready",
        evaluateHardwarePanel(
            true,
            RuntimeAvailability::Unavailable),
        true,
        L"Hardware panel: ready for the selected ASIO device.");

    ok &= expectHardware(
        "hardware-allocated",
        evaluateHardwarePanel(
            true,
            RuntimeAvailability::Available),
        false,
        L"Hardware panel: close the allocated InlineEQ stream first.");

    ok &= expectHardware(
        "hardware-runtime-error",
        evaluateHardwarePanel(
            true,
            RuntimeAvailability::Error),
        false,
        L"Hardware panel: runtime state is unknown, so launch is blocked.");

    ok &= expectHardware(
        "hardware-no-selection",
        evaluateHardwarePanel(
            false,
            RuntimeAvailability::Unavailable),
        false,
        L"Hardware panel: select an installed ASIO device.");

    if (!ok)
        return 1;

    std::printf("CONTROL_PANEL_STATE_TESTS=PASS\n");
    std::printf("HARDWARE_PANEL_POLICY_TESTS=PASS\n");
    return 0;
}
