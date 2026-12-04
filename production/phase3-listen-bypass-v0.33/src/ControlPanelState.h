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

struct HardwarePanelEvaluation
{
    bool launchEnabled = false;
    std::wstring message;
};

Evaluation evaluate(const Inputs& inputs);

HardwarePanelEvaluation evaluateHardwarePanel(
    bool hasSelectedBackend,
    RuntimeAvailability runtimeAvailability);
} // namespace InlineEqControlPanelState
