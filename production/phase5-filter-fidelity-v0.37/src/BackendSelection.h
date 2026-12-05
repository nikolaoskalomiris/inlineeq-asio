#pragma once

#include <string>
#include <windows.h>

namespace InlineEqBackend
{
struct BackendSelection
{
    CLSID clsid{};
    std::wstring configuredName;
    std::wstring registryKey;
    std::wstring description;
};

bool resolveConfiguredBackend(
    REFCLSID proxyClsid,
    BackendSelection& selection,
    std::string& error);
} // namespace InlineEqBackend
