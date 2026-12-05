#include "PresetPersistence.h"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace
{
void require(
    bool condition,
    const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

std::wstring environmentValue(
    const wchar_t* name)
{
    const DWORD required =
        GetEnvironmentVariableW(
            name,
            nullptr,
            0);

    if (required == 0)
        return {};

    std::wstring value(
        required,
        L'\0');

    const DWORD copied =
        GetEnvironmentVariableW(
            name,
            value.data(),
            required);

    if (copied == 0 ||
        copied >= required)
    {
        return {};
    }

    value.resize(copied);
    return value;
}

InlineEqPreset::PresetDefinition neutral()
{
    InlineEqPreset::PresetDefinition preset;
    preset.schema =
        InlineEqPreset::kSchemaVersion;
    preset.name =
        "Persistence neutral";
    preset.description =
        "Persistence probe neutral preset";
    preset.channels = {0, 1};
    preset.preampDb = 0.0;
    return preset;
}
} // namespace

int main()
{
    const std::wstring oldLocalAppData =
        environmentValue(
            L"LOCALAPPDATA");

    wchar_t tempRoot[MAX_PATH]{};
    const DWORD tempLength =
        GetTempPathW(
            MAX_PATH,
            tempRoot);

    if (tempLength == 0 ||
        tempLength >= MAX_PATH)
    {
        std::fprintf(
            stderr,
            "could not resolve temporary directory\n");
        return 2;
    }

    const std::filesystem::path sandbox =
        std::filesystem::path(tempRoot) /
        (
            L"InlineEqPresetPersistenceProbe-" +
            std::to_wstring(
                GetCurrentProcessId()));

    std::error_code cleanupError;
    std::filesystem::remove_all(
        sandbox,
        cleanupError);

    if (!std::filesystem::create_directories(
            sandbox))
    {
        std::fprintf(
            stderr,
            "could not create persistence sandbox\n");
        return 3;
    }

    const auto restore =
        [&]()
        {
            if (oldLocalAppData.empty())
            {
                SetEnvironmentVariableW(
                    L"LOCALAPPDATA",
                    nullptr);
            }
            else
            {
                SetEnvironmentVariableW(
                    L"LOCALAPPDATA",
                    oldLocalAppData.c_str());
            }

            std::error_code ignored;
            std::filesystem::remove_all(
                sandbox,
                ignored);
        };

    try
    {
        require(
            SetEnvironmentVariableW(
                L"LOCALAPPDATA",
                sandbox.c_str()) != FALSE,
            "could not redirect LOCALAPPDATA");

        const auto source =
            neutral();

        std::wstring savedPath;
        std::string error;

        require(
            InlineEqPresetPersistence::saveCurrentPreset(
                source,
                savedPath,
                error),
            "saveCurrentPreset failed");

        require(
            std::filesystem::exists(
                savedPath),
            "current preset file was not created");

        InlineEqPreset::PresetDefinition loaded;
        std::wstring loadedPath;

        require(
            InlineEqPresetPersistence::loadCurrentPreset(
                loaded,
                loadedPath,
                error) ==
                InlineEqPresetPersistence::LoadResult::Loaded,
            "loadCurrentPreset did not return Loaded");

        require(
            loadedPath == savedPath,
            "loaded/saved current-preset paths differ");

        require(
            loaded.filters.empty() &&
            loaded.preampDb == 0.0 &&
            loaded.channels[0] == 0 &&
            loaded.channels[1] == 1,
            "loaded neutral preset semantics differ");

        {
            std::ofstream corrupt(
                std::filesystem::path(
                    savedPath),
                std::ios::binary |
                    std::ios::trunc);

            require(
                static_cast<bool>(
                    corrupt),
                "could not corrupt probe current preset");

            corrupt <<
                "{ invalid json";
        }

        require(
            InlineEqPresetPersistence::loadCurrentPreset(
                loaded,
                loadedPath,
                error) ==
                InlineEqPresetPersistence::LoadResult::Invalid,
            "corrupt current preset did not fail as Invalid");

        std::filesystem::remove(
            savedPath);

        require(
            InlineEqPresetPersistence::loadCurrentPreset(
                loaded,
                loadedPath,
                error) ==
                InlineEqPresetPersistence::LoadResult::NotFound,
            "missing current preset did not return NotFound");

        restore();

        std::printf(
            "UNIVERSAL_PERSISTENCE_SAVE_LOAD=PASS\n");
        std::printf(
            "UNIVERSAL_PERSISTENCE_CORRUPT_FAIL_CLOSED=PASS\n");
        std::printf(
            "UNIVERSAL_PERSISTENCE_MISSING=PASS\n");
        std::printf(
            "UNIVERSAL_COMMITTED_PRESET_PERSISTENCE=PASS\n");
        return 0;
    }
    catch (const std::exception& exception)
    {
        restore();

        std::fprintf(
            stderr,
            "UNIVERSAL_COMMITTED_PRESET_PERSISTENCE=FAIL: %s\n",
            exception.what());
        return 4;
    }
}
