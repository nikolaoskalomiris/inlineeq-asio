#pragma once

#include <string>
#include <vector>
#include <windows.h>

namespace InlineEqBackendCatalog
{
struct BackendDescriptor
{
    CLSID clsid{};
    std::wstring clsidText;
    std::wstring registryKey;
    std::wstring description;
};

struct BackendConfiguration
{
    CLSID clsid{};
    std::wstring clsidText;
    std::wstring configuredName;
};

std::wstring formatClsid(REFCLSID clsid);

bool enumerateInstalledBackends(
    REFCLSID excludedClsid,
    std::vector<BackendDescriptor>& backends,
    std::string& error);

bool readConfiguration(
    BackendConfiguration& configuration,
    std::string& error);

bool writeConfiguration(
    REFCLSID proxyClsid,
    const BackendDescriptor& backend,
    std::string& error);

bool selectConfiguredBackend(
    REFCLSID proxyClsid,
    const BackendConfiguration& configuration,
    const std::vector<BackendDescriptor>& backends,
    BackendDescriptor& backend,
    std::string& error);

bool resolveConfiguredBackend(
    REFCLSID proxyClsid,
    BackendConfiguration& configuration,
    BackendDescriptor& backend,
    std::string& error);
} // namespace InlineEqBackendCatalog
