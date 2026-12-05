#include "ControlPanelState.h"

#include <cmath>
#include <cwchar>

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
    const HardwarePanelInputs& inputs)
{
    HardwarePanelEvaluation result;

    if (!inputs.hasSelectedBackend ||
        inputs.selectedClsid.empty())
    {
        result.message =
            L"Hardware panel: select an installed ASIO device.";
        return result;
    }

    if (inputs.liveControlAvailable)
    {
        if (!inputs.liveBackendClsid.empty() &&
            _wcsicmp(
                inputs.selectedClsid.c_str(),
                inputs.liveBackendClsid.c_str()) != 0)
        {
            result.message =
                L"Hardware panel: select the active InlineEQ backend to open its live panel.";
            return result;
        }

        result.launchEnabled = true;
        result.route =
            HardwarePanelRoute::LiveBackend;
        result.message =
            L"Hardware panel: live access available.";
        return result;
    }

    if (inputs.runtimeAvailability ==
        RuntimeAvailability::Available)
    {
        result.message =
            L"Hardware panel: live backend control is unavailable for the allocated runtime.";
        return result;
    }

    if (inputs.runtimeAvailability ==
        RuntimeAvailability::Error)
    {
        result.message =
            L"Hardware panel: runtime state is unknown, so launch is blocked.";
        return result;
    }

    result.launchEnabled = true;
    result.route =
        HardwarePanelRoute::StandaloneHelper;
    result.message =
        L"Hardware panel: standalone access available.";
    return result;
}
std::wstring formatSampleRateKhz(
    double sampleRateHz)
{
    if (!std::isfinite(sampleRateHz) ||
        sampleRateHz <= 0.0)
    {
        return L"-";
    }

    const double valueKhz =
        sampleRateHz / 1000.0;

    wchar_t buffer[64]{};
    swprintf_s(
        buffer,
        L"%.3f",
        valueKhz);

    std::wstring value =
        buffer;

    while (!value.empty() &&
           value.back() == L'0')
    {
        value.pop_back();
    }

    if (!value.empty() &&
        value.back() == L'.')
    {
        value.pop_back();
    }

    value += L" kHz";
    return value;
}

} // namespace InlineEqControlPanelState
