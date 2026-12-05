#pragma once

#include <string>

namespace InlineEqControlPanelState
{
enum class RuntimeAvailability
{
    Available,
    Unavailable,
    Error
};

struct Inputs
{
    std::wstring configuredClsid;
    std::wstring selectedClsid;
    std::wstring runtimeClsid;
    RuntimeAvailability runtimeAvailability =
        RuntimeAvailability::Unavailable;
};

struct Evaluation
{
    bool applyEnabled = false;
    bool restartRequired = false;
    std::wstring message;
};

enum class HardwarePanelRoute
{
    Disabled,
    LiveBackend,
    StandaloneHelper
};

struct HardwarePanelInputs
{
    bool hasSelectedBackend = false;
    std::wstring selectedClsid;
    bool liveControlAvailable = false;
    std::wstring liveBackendClsid;
    RuntimeAvailability runtimeAvailability =
        RuntimeAvailability::Unavailable;
};

struct HardwarePanelEvaluation
{
    bool launchEnabled = false;
    HardwarePanelRoute route =
        HardwarePanelRoute::Disabled;
    std::wstring message;
};

Evaluation evaluate(const Inputs& inputs);

HardwarePanelEvaluation evaluateHardwarePanel(
    const HardwarePanelInputs& inputs);

std::wstring formatSampleRateKhz(
    double sampleRateHz);
} // namespace InlineEqControlPanelState
