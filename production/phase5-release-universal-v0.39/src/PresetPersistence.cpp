#include "PresetPersistence.h"

#include <windows.h>

#include <utility>

namespace
{
bool localAppDataPath(
    std::wstring& path,
    std::string& error)
{
    const DWORD required =
        GetEnvironmentVariableW(
            L"LOCALAPPDATA",
            nullptr,
            0);

    if (required == 0)
    {
        error = "LOCALAPPDATA is unavailable";
        return false;
    }

    std::wstring value(
        required,
        L'\0');

    const DWORD copied =
        GetEnvironmentVariableW(
            L"LOCALAPPDATA",
            value.data(),
            required);

    if (copied == 0 ||
        copied >= required)
    {
        error = "LOCALAPPDATA could not be resolved";
        return false;
    }

    value.resize(copied);
    path = std::move(value);
    error.clear();
    return true;
}

bool ensureDirectory(
    const std::wstring& path,
    std::string& error)
{
    const DWORD attributes =
        GetFileAttributesW(
            path.c_str());

    if (attributes !=
        INVALID_FILE_ATTRIBUTES)
    {
        if ((attributes &
             FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            return true;
        }

        error =
            "InlineEQ user-state path exists but is not a directory";
        return false;
    }

    if (CreateDirectoryW(
            path.c_str(),
            nullptr))
    {
        return true;
    }

    if (GetLastError() ==
        ERROR_ALREADY_EXISTS)
    {
        return true;
    }

    error =
        "InlineEQ user-state directory could not be created";
    return false;
}
} // namespace

namespace InlineEqPresetPersistence
{
bool currentPresetPath(
    std::wstring& path,
    std::string& error)
{
    std::wstring localAppData;

    if (!localAppDataPath(
            localAppData,
            error))
    {
        return false;
    }

    path =
        localAppData +
        L"\\InlineEQ\\CurrentPreset.json";

    error.clear();
    return true;
}

LoadResult loadCurrentPreset(
    InlineEqPreset::PresetDefinition& preset,
    std::wstring& path,
    std::string& error)
{
    preset =
        InlineEqPreset::PresetDefinition{};

    if (!currentPresetPath(
            path,
            error))
    {
        return LoadResult::Invalid;
    }

    const DWORD attributes =
        GetFileAttributesW(
            path.c_str());

    if (attributes ==
        INVALID_FILE_ATTRIBUTES)
    {
        const DWORD code =
            GetLastError();

        if (code ==
                ERROR_FILE_NOT_FOUND ||
            code ==
                ERROR_PATH_NOT_FOUND)
        {
            error.clear();
            return LoadResult::NotFound;
        }

        error =
            "InlineEQ current preset could not be inspected";
        return LoadResult::Invalid;
    }

    if ((attributes &
         FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
        error =
            "InlineEQ current preset path is a directory";
        return LoadResult::Invalid;
    }

    if (!InlineEqPreset::loadPresetFile(
            path,
            preset,
            error))
    {
        return LoadResult::Invalid;
    }

    error.clear();
    return LoadResult::Loaded;
}

bool saveCurrentPreset(
    const InlineEqPreset::PresetDefinition& preset,
    std::wstring& path,
    std::string& error)
{
    std::wstring localAppData;

    if (!localAppDataPath(
            localAppData,
            error))
    {
        return false;
    }

    const std::wstring root =
        localAppData +
        L"\\InlineEQ";

    if (!ensureDirectory(
            root,
            error))
    {
        return false;
    }

    path =
        root +
        L"\\CurrentPreset.json";

    return InlineEqPreset::savePresetFile(
        path,
        preset,
        error);
}
} // namespace InlineEqPresetPersistence
