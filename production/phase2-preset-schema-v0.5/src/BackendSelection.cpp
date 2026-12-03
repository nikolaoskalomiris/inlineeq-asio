#include "BackendSelection.h"

#include <objbase.h>
#include <utility>

namespace
{
constexpr wchar_t kConfigKey[] = L"Software\\InlineEQ ASIO";
constexpr wchar_t kBackendClsidValue[] = L"BackendCLSID";
constexpr wchar_t kBackendNameValue[] = L"BackendName";

bool queryString(HKEY key, const wchar_t* valueName, std::wstring& value)
{
    DWORD type = 0;
    DWORD bytes = 0;
    LONG rc = RegQueryValueExW(key, valueName, nullptr, &type, nullptr, &bytes);
    if (rc != ERROR_SUCCESS || type != REG_SZ || bytes < sizeof(wchar_t))
        return false;

    std::wstring buffer(bytes / sizeof(wchar_t), L'\0');
    rc = RegQueryValueExW(
        key, valueName, nullptr, &type,
        reinterpret_cast<BYTE*>(buffer.data()), &bytes);
    if (rc != ERROR_SUCCESS)
        return false;

    while (!buffer.empty() && buffer.back() == L'\0')
        buffer.pop_back();

    value = buffer;
    return !value.empty();
}

bool readConfiguredSelection(
    CLSID& clsid,
    std::wstring& configuredName,
    std::string& error)
{
    HKEY key = nullptr;
    const LONG rc = RegOpenKeyExW(
        HKEY_CURRENT_USER, kConfigKey, 0,
        KEY_READ | KEY_WOW64_64KEY, &key);

    if (rc != ERROR_SUCCESS)
    {
        error = "InlineEQ backend is not configured";
        return false;
    }

    std::wstring clsidText;
    const bool hasClsid = queryString(key, kBackendClsidValue, clsidText);
    const bool hasName = queryString(key, kBackendNameValue, configuredName);
    RegCloseKey(key);

    if (!hasClsid || !hasName)
    {
        error = "InlineEQ backend configuration is incomplete";
        return false;
    }

    if (CLSIDFromString(clsidText.c_str(), &clsid) != S_OK)
    {
        error = "InlineEQ BackendCLSID is invalid";
        return false;
    }

    return true;
}
} // namespace

namespace InlineEqBackend
{
bool resolveConfiguredBackend(
    REFCLSID proxyClsid,
    BackendSelection& selection,
    std::string& error)
{
    BackendSelection candidate;
    if (!readConfiguredSelection(
            candidate.clsid, candidate.configuredName, error))
    {
        return false;
    }

    if (IsEqualCLSID(candidate.clsid, proxyClsid))
    {
        error = "InlineEQ cannot use itself as the ASIO backend";
        return false;
    }

    HKEY asioRoot = nullptr;
    const LONG openRc = RegOpenKeyExW(
        HKEY_LOCAL_MACHINE, L"SOFTWARE\\ASIO", 0,
        KEY_READ | KEY_WOW64_64KEY, &asioRoot);

    if (openRc != ERROR_SUCCESS)
    {
        error = "HKLM\\SOFTWARE\\ASIO could not be opened";
        return false;
    }

    bool found = false;
    DWORD index = 0;

    for (;;)
    {
        wchar_t keyName[256]{};
        DWORD keyChars =
            static_cast<DWORD>(sizeof(keyName) / sizeof(keyName[0]));

        const LONG enumRc = RegEnumKeyExW(
            asioRoot, index++, keyName, &keyChars,
            nullptr, nullptr, nullptr, nullptr);

        if (enumRc == ERROR_NO_MORE_ITEMS)
            break;
        if (enumRc != ERROR_SUCCESS)
            continue;

        HKEY sub = nullptr;
        if (RegOpenKeyExW(
                asioRoot, keyName, 0,
                KEY_READ | KEY_WOW64_64KEY, &sub) != ERROR_SUCCESS)
        {
            continue;
        }

        std::wstring clsidText;
        std::wstring description;
        const bool hasClsid = queryString(sub, L"CLSID", clsidText);
        queryString(sub, L"Description", description);
        RegCloseKey(sub);

        if (!hasClsid)
            continue;

        CLSID installed{};
        if (CLSIDFromString(clsidText.c_str(), &installed) != S_OK)
            continue;

        if (!IsEqualCLSID(installed, candidate.clsid))
            continue;

        candidate.registryKey = keyName;
        candidate.description = description;
        found = true;
        break;
    }

    RegCloseKey(asioRoot);

    if (!found)
    {
        error = "Configured ASIO backend CLSID is not installed";
        return false;
    }

    selection = std::move(candidate);
    error.clear();
    return true;
}
} // namespace InlineEqBackend
