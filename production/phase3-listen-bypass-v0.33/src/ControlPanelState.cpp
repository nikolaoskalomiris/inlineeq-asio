#include "ControlPanelState.h"

namespace InlineEqControlPanelState
{
Evaluation evaluate(const Inputs& inputs)
{
    Evaluation result;

    if (inputs.selectedClsid.empty())
    {
        result.message = L"No backend is selected.";
        return result;
    }

    result.applyEnabled =
        inputs.selectedClsid != inputs.configuredClsid;

    if (inputs.runtimeAvailability ==
        RuntimeAvailability::Available)
    {
        result.restartRequired =
            !inputs.configuredClsid.empty() &&
            !inputs.runtimeClsid.empty() &&
            inputs.configuredClsid != inputs.runtimeClsid;
    }

    if (result.applyEnabled)
    {
        if (inputs.runtimeAvailability ==
            RuntimeAvailability::Available)
        {
            if (!inputs.runtimeClsid.empty() &&
                inputs.selectedClsid == inputs.runtimeClsid)
            {
                result.message =
                    L"Unsaved backend selection. The active backend already "
                    L"matches this selection.";
            }
            else
            {
                result.message =
                    L"Unsaved backend selection. Applying it will require "
                    L"restarting the audio host.";
            }
        }
        else if (inputs.runtimeAvailability ==
                 RuntimeAvailability::Unavailable)
        {
            result.message =
                L"Unsaved backend selection. It will apply on the next "
                L"audio host start.";
        }
        else
        {
            result.message =
                L"Unsaved backend selection. Runtime state is unknown; "
                L"restart the audio host after applying.";
        }

        return result;
    }

    if (inputs.runtimeAvailability ==
        RuntimeAvailability::Available)
    {
        if (result.restartRequired)
        {
            result.message =
                L"RESTART REQUIRED - saved backend differs from the active "
                L"backend.";
        }
        else
        {
            result.message =
                L"Active backend matches saved configuration.";
        }
    }
    else if (inputs.runtimeAvailability ==
             RuntimeAvailability::Unavailable)
    {
        result.message =
            L"No allocated InlineEQ stream. Saved backend will apply on "
            L"next start.";
    }
    else
    {
        result.message =
            L"Saved backend is set, but runtime state is unavailable.";
    }

    return result;
}

HardwarePanelEvaluation evaluateHardwarePanel(
    bool hasSelectedBackend,
    RuntimeAvailability runtimeAvailability)
{
    HardwarePanelEvaluation result;

    if (!hasSelectedBackend)
    {
        result.message =
            L"Hardware panel: select an installed ASIO device.";
        return result;
    }

    if (runtimeAvailability ==
        RuntimeAvailability::Available)
    {
        result.message =
            L"Hardware panel: close the allocated InlineEQ stream first.";
        return result;
    }

    if (runtimeAvailability ==
        RuntimeAvailability::Error)
    {
        result.message =
            L"Hardware panel: runtime state is unknown, so launch is blocked.";
        return result;
    }

    result.launchEnabled = true;
    result.message =
        L"Hardware panel: ready for the selected ASIO device.";
    return result;
}
} // namespace InlineEqControlPanelState
