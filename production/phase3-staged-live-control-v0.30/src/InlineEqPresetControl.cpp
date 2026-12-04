#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

#include "LivePresetClient.h"

namespace
{
std::wstring fullPath(const wchar_t* input)
{
    if (!input || !*input)
        return {};

    const DWORD required =
        GetFullPathNameW(input, 0, nullptr, nullptr);
    if (required == 0)
        return {};

    std::vector<wchar_t> buffer(
        static_cast<std::size_t>(required) + 1u);

    const DWORD written =
        GetFullPathNameW(
            input,
            static_cast<DWORD>(buffer.size()),
            buffer.data(),
            nullptr);

    if (written == 0 ||
        written >= buffer.size())
    {
        return {};
    }

    return std::wstring(
        buffer.data(),
        written);
}

int finishRequest(
    InlineEqLivePresetClient::RequestResult result,
    const InlineEqLivePresetClient::Response& response)
{
    if (response.serverResponded)
    {
        std::wprintf(
            L"%ls\n"
            L"generation=%llu\n"
            L"sourceFnv1a64=%016llX\n"
            L"preampDb=%.6f\n",
            response.message.c_str(),
            static_cast<unsigned long long>(
                response.generation),
            static_cast<unsigned long long>(
                response.sourceFnv1a64),
            response.preampDb);
    }

    if (result !=
            InlineEqLivePresetClient::RequestResult::Success &&
        !response.error.empty())
    {
        std::fwprintf(
            stderr,
            L"%ls\n",
            response.error.c_str());
    }

    return static_cast<int>(
        result);
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    using namespace InlineEqLivePresetClient;

    if (argc == 2 &&
        _wcsicmp(
            argv[1],
            L"status") == 0)
    {
        Response response;
        return finishRequest(
            status(response),
            response);
    }

    if (argc == 3 &&
        _wcsicmp(
            argv[1],
            L"load") == 0)
    {
        const std::wstring path =
            fullPath(
                argv[2]);

        if (path.empty())
        {
            std::fwprintf(
                stderr,
                L"Could not resolve preset path.\n");
            return 2;
        }

        Response response;
        return finishRequest(
            loadPreset(
                path,
                response),
            response);
    }

    std::fwprintf(
        stderr,
        L"Usage:\n"
        L"  InlineEqPresetControl.exe status\n"
        L"  InlineEqPresetControl.exe load <preset.json>\n");

    return 2;
}
