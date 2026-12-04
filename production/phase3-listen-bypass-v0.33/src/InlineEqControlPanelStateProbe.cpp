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

bool expectSampleRate(
    const char* name,
    double sampleRateHz,
    const wchar_t* expected)
{
    const std::wstring actual =
        InlineEqControlPanelState::formatSampleRateKhz(
            sampleRateHz);

    if (actual != expected)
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
    InlineEqControlPanelState::HardwarePanelRoute route,
    const wchar_t* message)
{
    if (value.launchEnabled != launchEnabled ||
        value.route != route ||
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
        "hardware-live-ready",
        evaluateHardwarePanel({
            true,
            L"{A}",
            true,
            L"{A}",
            RuntimeAvailability::Available}),
        true,
        HardwarePanelRoute::LiveBackend,
        L"Hardware panel: live access available.");

    ok &= expectHardware(
        "hardware-live-selection-mismatch",
        evaluateHardwarePanel({
            true,
            L"{B}",
            true,
            L"{A}",
            RuntimeAvailability::Available}),
        false,
        HardwarePanelRoute::Disabled,
        L"Hardware panel: select the active InlineEQ backend to open its live panel.");

    ok &= expectHardware(
        "hardware-live-control-missing",
        evaluateHardwarePanel({
            true,
            L"{A}",
            false,
            L"",
            RuntimeAvailability::Available}),
        false,
        HardwarePanelRoute::Disabled,
        L"Hardware panel: live backend control is unavailable for the allocated runtime.");

    ok &= expectHardware(
        "hardware-standalone-ready",
        evaluateHardwarePanel({
            true,
            L"{A}",
            false,
            L"",
            RuntimeAvailability::Unavailable}),
        true,
        HardwarePanelRoute::StandaloneHelper,
        L"Hardware panel: standalone access available.");

    ok &= expectHardware(
        "hardware-runtime-error",
        evaluateHardwarePanel({
            true,
            L"{A}",
            false,
            L"",
            RuntimeAvailability::Error}),
        false,
        HardwarePanelRoute::Disabled,
        L"Hardware panel: runtime state is unknown, so launch is blocked.");

    ok &= expectHardware(
        "hardware-no-selection",
        evaluateHardwarePanel({
            false,
            L"",
            false,
            L"",
            RuntimeAvailability::Unavailable}),
        false,
        HardwarePanelRoute::Disabled,
        L"Hardware panel: select an installed ASIO device.");

    ok &= expectSampleRate(
        "sample-rate-44k1",
        44100.0,
        L"44.1 kHz");
    ok &= expectSampleRate(
        "sample-rate-48k",
        48000.0,
        L"48 kHz");
    ok &= expectSampleRate(
        "sample-rate-88k2",
        88200.0,
        L"88.2 kHz");
    ok &= expectSampleRate(
        "sample-rate-96k",
        96000.0,
        L"96 kHz");
    ok &= expectSampleRate(
        "sample-rate-176k4",
        176400.0,
        L"176.4 kHz");
    ok &= expectSampleRate(
        "sample-rate-192k",
        192000.0,
        L"192 kHz");

    if (!ok)
        return 1;

    std::printf("CONTROL_PANEL_STATE_TESTS=PASS\n");
    std::printf("HARDWARE_PANEL_POLICY_TESTS=PASS\n");
    std::printf("SAMPLE_RATE_PRESENTATION_TESTS=PASS\n");
    return 0;
}
