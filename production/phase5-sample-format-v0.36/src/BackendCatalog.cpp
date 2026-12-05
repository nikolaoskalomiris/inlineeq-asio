#include "BackendCatalog.h"

#include <objbase.h>
#include <utility>

namespace
{
constexpr wchar_t kAsioRoot[] = L"SOFTWARE\\ASIO";
constexpr wchar_t kConfigKey[] = L"Software\\InlineEQ ASIO";
constexpr wchar_t kBackendClsidValue[] = L"BackendCLSID";
constexpr wchar_t kBackendNameValue[] = L"BackendName";

bool queryString(
    HKEY key,
    const wchar_t* valueName,
    std::wstring& value)
{
    DWORD type = 0;
    DWORD bytes = 0;
    LONG rc = RegQueryValueExW(
        key,
        valueName,
        nullptr,
        &type,
        nullptr,
        &bytes);

    if (rc != ERROR_SUCCESS ||
        type != REG_SZ ||
        bytes < sizeof(wchar_t))
    {
        return false;
    }

    std::wstring buffer(
        bytes / sizeof(wchar_t),
        L'\0');

    rc = RegQueryValueExW(
        key,
        valueName,
        nullptr,
        &type,
        reinterpret_cast<BYTE*>(buffer.data()),
        &bytes);

    if (rc != ERROR_SUCCESS)
        return false;

    while (!buffer.empty() &&
           buffer.back() == L'\0')
    {
        buffer.pop_back();
    }

    value = std::move(buffer);
    return !value.empty();
}

bool parseClsid(
    const std::wstring& text,
    CLSID& clsid)
{
    return CLSIDFromString(
        const_cast<wchar_t*>(text.c_str()),
        &clsid) == S_OK;
}

bool setStringValue(
    HKEY key,
    const wchar_t* valueName,
    const std::wstring& value)
{
    const DWORD bytes =
        static_cast<DWORD>(
            (value.size() + 1) * sizeof(wchar_t));

    return RegSetValueExW(
               key,
               valueName,
               0,
               REG_SZ,
               reinterpret_cast<const BYTE*>(value.c_str()),
               bytes) == ERROR_SUCCESS;
}
} // namespace

namespace InlineEqBackendCatalog
{
std::wstring formatClsid(REFCLSID clsid)
{
    wchar_t text[64]{};
    const int count =
        StringFromGUID2(
            clsid,
            text,
            static_cast<int>(
                sizeof(text) / sizeof(text[0])));

    return count > 1
        ? std::wstring(text)
        : std::wstring{};
}

bool enumerateInstalledBackends(
    REFCLSID excludedClsid,
    std::vector<BackendDescriptor>& backends,
    std::string& error)
{
    backends.clear();

    HKEY asioRoot = nullptr;
    const LONG openRc = RegOpenKeyExW(
        HKEY_LOCAL_MACHINE,
        kAsioRoot,
        0,
        KEY_READ | KEY_WOW64_64KEY,
        &asioRoot);

    if (openRc != ERROR_SUCCESS)
    {
        error = "HKLM\\SOFTWARE\\ASIO could not be opened";
        return false;
    }

    DWORD index = 0;
    for (;;)
    {
        wchar_t keyName[256]{};
        DWORD keyChars =
            static_cast<DWORD>(
                sizeof(keyName) /
                sizeof(keyName[0]));

        const LONG enumRc = RegEnumKeyExW(
            asioRoot,
            index++,
            keyName,
            &keyChars,
            nullptr,
            nullptr,
            nullptr,
            nullptr);

        if (enumRc == ERROR_NO_MORE_ITEMS)
            break;

        if (enumRc != ERROR_SUCCESS)
            continue;

        HKEY sub = nullptr;
        if (RegOpenKeyExW(
                asioRoot,
                keyName,
                0,
                KEY_READ | KEY_WOW64_64KEY,
                &sub) != ERROR_SUCCESS)
        {
            continue;
        }

        std::wstring clsidText;
        std::wstring description;
        const bool hasClsid =
            queryString(
                sub,
                L"CLSID",
                clsidText);

        queryString(
            sub,
            L"Description",
            description);

        RegCloseKey(sub);

        if (!hasClsid)
            continue;

        CLSID installed{};
        if (!parseClsid(clsidText, installed))
            continue;

        if (IsEqualCLSID(
                installed,
                excludedClsid))
        {
            continue;
        }

        BackendDescriptor descriptor;
        descriptor.clsid = installed;
        descriptor.clsidText =
            formatClsid(installed);
        descriptor.registryKey = keyName;
        descriptor.description =
            std::move(description);

        backends.push_back(
            std::move(descriptor));
    }

    RegCloseKey(asioRoot);
    error.clear();
    return true;
}

bool readConfiguration(
    BackendConfiguration& configuration,
    std::string& error)
{
    HKEY key = nullptr;
    const LONG rc = RegOpenKeyExW(
        HKEY_CURRENT_USER,
        kConfigKey,
        0,
        KEY_READ | KEY_WOW64_64KEY,
        &key);

    if (rc != ERROR_SUCCESS)
    {
        error = "InlineEQ backend is not configured";
        return false;
    }

    std::wstring clsidText;
    std::wstring configuredName;

    const bool hasClsid =
        queryString(
            key,
            kBackendClsidValue,
            clsidText);

    const bool hasName =
        queryString(
            key,
            kBackendNameValue,
            configuredName);

    RegCloseKey(key);

    if (!hasClsid || !hasName)
    {
        error =
            "InlineEQ backend configuration is incomplete";
        return false;
    }

    CLSID clsid{};
    if (!parseClsid(clsidText, clsid))
    {
        error = "InlineEQ BackendCLSID is invalid";
        return false;
    }

    configuration = BackendConfiguration{};
    configuration.clsid = clsid;
    configuration.clsidText =
        formatClsid(clsid);
    configuration.configuredName =
        std::move(configuredName);

    error.clear();
    return true;
}

bool writeConfiguration(
    REFCLSID proxyClsid,
    const BackendDescriptor& backend,
    std::string& error)
{
    if (IsEqualCLSID(
            backend.clsid,
            proxyClsid))
    {
        error =
            "InlineEQ cannot use itself as the ASIO backend";
        return false;
    }

    if (backend.registryKey.empty())
    {
        error =
            "ASIO backend registry key is empty";
        return false;
    }

    std::vector<BackendDescriptor> installed;
    if (!enumerateInstalledBackends(
            proxyClsid,
            installed,
            error))
    {
        return false;
    }

    const BackendDescriptor* verified = nullptr;
    for (const BackendDescriptor& candidate :
         installed)
    {
        if (IsEqualCLSID(
                candidate.clsid,
                backend.clsid) &&
            candidate.registryKey ==
                backend.registryKey)
        {
            verified = &candidate;
            break;
        }
    }

    if (!verified)
    {
        error =
            "Selected ASIO backend is not installed";
        return false;
    }

    const std::wstring clsidText =
        verified->clsidText.empty()
            ? formatClsid(verified->clsid)
            : verified->clsidText;

    if (clsidText.empty())
    {
        error =
            "ASIO backend CLSID could not be formatted";
        return false;
    }

    HKEY key = nullptr;
    DWORD disposition = 0;
    const LONG createRc = RegCreateKeyExW(
        HKEY_CURRENT_USER,
        kConfigKey,
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE | KEY_WOW64_64KEY,
        nullptr,
        &key,
        &disposition);

    if (createRc != ERROR_SUCCESS)
    {
        error =
            "InlineEQ backend configuration could not be opened for writing";
        return false;
    }

    const bool clsidOk =
        setStringValue(
            key,
            kBackendClsidValue,
            clsidText);

    const bool nameOk =
        setStringValue(
            key,
            kBackendNameValue,
            verified->registryKey);

    RegCloseKey(key);

    if (!clsidOk || !nameOk)
    {
        error =
            "InlineEQ backend configuration could not be written";
        return false;
    }

    error.clear();
    return true;
}

bool selectConfiguredBackend(
    REFCLSID proxyClsid,
    const BackendConfiguration& configuration,
    const std::vector<BackendDescriptor>& backends,
    BackendDescriptor& backend,
    std::string& error)
{
    if (IsEqualCLSID(
            configuration.clsid,
            proxyClsid))
    {
        error =
            "InlineEQ cannot use itself as the ASIO backend";
        return false;
    }

    for (const BackendDescriptor& candidate :
         backends)
    {
        if (IsEqualCLSID(
                candidate.clsid,
                configuration.clsid))
        {
            backend = candidate;
            error.clear();
            return true;
        }
    }

    error =
        "Configured ASIO backend CLSID is not installed";
    return false;
}

bool resolveConfiguredBackend(
    REFCLSID proxyClsid,
    BackendConfiguration& configuration,
    BackendDescriptor& backend,
    std::string& error)
{
    if (!readConfiguration(
            configuration,
            error))
    {
        return false;
    }

    std::vector<BackendDescriptor> backends;
    if (!enumerateInstalledBackends(
            proxyClsid,
            backends,
            error))
    {
        return false;
    }

    return selectConfiguredBackend(
        proxyClsid,
        configuration,
        backends,
        backend,
        error);
}
} // namespace InlineEqBackendCatalog
