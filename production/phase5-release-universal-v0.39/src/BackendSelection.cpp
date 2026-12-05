#include "BackendSelection.h"

#include "BackendCatalog.h"

#include <utility>

namespace InlineEqBackend
{
bool resolveConfiguredBackend(
    REFCLSID proxyClsid,
    BackendSelection& selection,
    std::string& error)
{
    InlineEqBackendCatalog::BackendConfiguration configuration;
    InlineEqBackendCatalog::BackendDescriptor backend;

    if (!InlineEqBackendCatalog::resolveConfiguredBackend(
            proxyClsid,
            configuration,
            backend,
            error))
    {
        return false;
    }

    BackendSelection candidate;
    candidate.clsid = backend.clsid;
    candidate.configuredName =
        std::move(configuration.configuredName);
    candidate.registryKey =
        std::move(backend.registryKey);
    candidate.description =
        std::move(backend.description);

    selection = std::move(candidate);
    error.clear();
    return true;
}
} // namespace InlineEqBackend
