#include "BackendCatalog.h"
#include "EqApoText.h"
#include "HeadroomAnalysis.h"
#include "PresetLoader.h"

#include <objbase.h>

#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

namespace
{
bool parseGuid(
    const wchar_t* text,
    CLSID& clsid)
{
    return CLSIDFromString(
               const_cast<wchar_t*>(text),
               &clsid) == S_OK;
}

int runSelfTest()
{
    CLSID proxy{};
    CLSID backendA{};
    CLSID backendB{};

    if (!parseGuid(
            L"{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}",
            proxy) ||
        !parseGuid(
            L"{CB7F9FFD-A33B-48B2-8BC0-437D94F37142}",
            backendA) ||
        !parseGuid(
            L"{11111111-2222-3333-4444-555555555555}",
            backendB))
    {
        std::fprintf(stderr, "GUID parse setup failed\n");
        return 10;
    }

    InlineEqBackendCatalog::BackendDescriptor a;
    a.clsid = backendA;
    a.clsidText =
        InlineEqBackendCatalog::formatClsid(backendA);
    a.registryKey =
        L"Yamaha Steinberg USB ASIO";
    a.description =
        L"Yamaha Steinberg USB ASIO";

    InlineEqBackendCatalog::BackendDescriptor b;
    b.clsid = backendB;
    b.clsidText =
        InlineEqBackendCatalog::formatClsid(backendB);
    b.registryKey = L"Synthetic B";
    b.description = L"Synthetic backend B";

    std::vector<InlineEqBackendCatalog::BackendDescriptor>
        catalog{a, b};

    InlineEqBackendCatalog::BackendConfiguration config;
    config.clsid = backendA;
    config.clsidText =
        InlineEqBackendCatalog::formatClsid(backendA);
    config.configuredName =
        L"Yamaha Steinberg USB ASIO";

    InlineEqBackendCatalog::BackendDescriptor selected;
    std::string error;

    if (!InlineEqBackendCatalog::selectConfiguredBackend(
            proxy,
            config,
            catalog,
            selected,
            error) ||
        selected.registryKey !=
            L"Yamaha Steinberg USB ASIO")
    {
        std::fprintf(stderr, "backend selection self-test failed\n");
        return 11;
    }

    config.clsid = proxy;
    if (InlineEqBackendCatalog::selectConfiguredBackend(
            proxy,
            config,
            catalog,
            selected,
            error))
    {
        std::fprintf(stderr, "self-backend rejection failed\n");
        return 12;
    }

    config.clsid = CLSID{};
    if (InlineEqBackendCatalog::selectConfiguredBackend(
            proxy,
            config,
            catalog,
            selected,
            error))
    {
        std::fprintf(stderr, "missing-backend rejection failed\n");
        return 13;
    }

    InlineEqPreset::PresetDefinition preset;
    preset.schema =
        InlineEqPreset::kSchemaVersion;
    preset.name = "Service \"self-test\"";
    preset.description =
        "Control-services synthetic preset\nwith escape coverage";
    preset.channels = {0, 1};
    preset.preampDb = -3.0;
    preset.filters.push_back(
        {
            InlineEqPreset::FilterType::Peaking,
            1000.0,
            3.0,
            1.0
        });

    if (!InlineEqPreset::validatePresetDefinition(
            preset,
            error))
    {
        std::fprintf(stderr, "preset service validation failed: %s\n", error.c_str());
        return 14;
    }


    wchar_t tempDirectory[MAX_PATH]{};
    wchar_t tempFile[MAX_PATH]{};

    if (!GetTempPathW(
            static_cast<DWORD>(
                _countof(tempDirectory)),
            tempDirectory) ||
        !GetTempFileNameW(
            tempDirectory,
            L"IEQ",
            0,
            tempFile))
    {
        std::fprintf(stderr, "preset writer temp-path setup failed\n");
        return 15;
    }

    DeleteFileW(tempFile);

    if (!InlineEqPreset::savePresetFile(
            tempFile,
            preset,
            error))
    {
        std::fprintf(stderr, "preset writer failed: %s\n", error.c_str());
        return 16;
    }

    InlineEqPreset::PresetDefinition savedPreset;
    const bool savedLoaded =
        InlineEqPreset::loadPresetFile(
            tempFile,
            savedPreset,
            error);

    DeleteFileW(tempFile);

    if (!savedLoaded ||
        savedPreset.schema != preset.schema ||
        savedPreset.name != preset.name ||
        savedPreset.description != preset.description ||
        savedPreset.channels != preset.channels ||
        savedPreset.preampDb != preset.preampDb ||
        savedPreset.filters.size() != preset.filters.size() ||
        savedPreset.filters[0].type != preset.filters[0].type ||
        savedPreset.filters[0].frequencyHz != preset.filters[0].frequencyHz ||
        savedPreset.filters[0].gainDb != preset.filters[0].gainDb ||
        savedPreset.filters[0].q != preset.filters[0].q)
    {
        std::fprintf(stderr, "preset writer round-trip failed: %s\n", error.c_str());
        return 17;
    }

    std::printf("PRESET_JSON_WRITE_TESTS=PASS\n");

    InlineEqHeadroom::AnalysisResult headroom;
    if (!InlineEqHeadroom::analyzePreset(
            preset,
            96000.0,
            headroom,
            error))
    {
        std::fprintf(stderr, "headroom service failed: %s\n", error.c_str());
        return 18;
    }

    std::string eqapo;
    if (!InlineEqEqApo::exportText(
            preset,
            eqapo,
            error))
    {
        std::fprintf(stderr, "EQAPO service export failed: %s\n", error.c_str());
        return 19;
    }

    InlineEqEqApo::ImportContext context;
    context.name = preset.name;
    context.description = preset.description;
    context.channels = preset.channels;

    InlineEqPreset::PresetDefinition roundTrip;
    if (!InlineEqEqApo::importText(
            eqapo,
            context,
            roundTrip,
            error))
    {
        std::fprintf(stderr, "EQAPO service import failed: %s\n", error.c_str());
        return 20;
    }

    if (roundTrip.filters.size() != 1 ||
        roundTrip.preampDb != preset.preampDb ||
        roundTrip.channels != preset.channels)
    {
        std::fprintf(stderr, "service round-trip mismatch\n");
        return 21;
    }

    std::printf("CONTROL_SERVICES_TESTS=PASS\n");
    return 0;
}

int listInstalled()
{
    CLSID proxy{};
    if (!parseGuid(
            L"{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}",
            proxy))
    {
        return 20;
    }

    std::vector<InlineEqBackendCatalog::BackendDescriptor>
        catalog;
    std::string error;

    if (!InlineEqBackendCatalog::enumerateInstalledBackends(
            proxy,
            catalog,
            error))
    {
        std::fprintf(
            stderr,
            "backend catalog failed: %s\n",
            error.c_str());
        return 21;
    }

    for (const auto& backend : catalog)
    {
        std::wprintf(
            L"key=%ls\tdescription=%ls\tclsid=%ls\n",
            backend.registryKey.c_str(),
            backend.description.c_str(),
            backend.clsidText.c_str());
    }

    return 0;
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc == 1)
        return runSelfTest();

    if (argc == 2 &&
        _wcsicmp(argv[1], L"--list") == 0)
    {
        return listInstalled();
    }

    std::fwprintf(
        stderr,
        L"Usage: InlineEqControlServicesProbe.exe [--list]\n");
    return 2;
}
