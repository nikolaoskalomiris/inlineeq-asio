#include <iostream>
#include <string>

#include "PreviewClient.h"

int wmain()
{
    InlineEqPreviewClient::State state;
    const auto result =
        InlineEqPreviewClient::status(state);

    if (result !=
        InlineEqPreviewClient::RequestResult::Success)
    {
        std::wcerr
            << L"previewStatusResult="
            << static_cast<int>(result)
            << L"\n";

        if (!state.error.empty())
        {
            std::wcerr
                << L"previewStatusError="
                << state.error
                << L"\n";
        }

        return static_cast<int>(result);
    }

    std::wcout
        << L"previewActive="
        << (state.previewActive ? 1 : 0)
        << L"\n";

    std::wcout
        << L"previewActiveGeneration="
        << state.activeGeneration
        << L"\n";

    std::wcout
        << L"previewCommittedGeneration="
        << state.committedGeneration
        << L"\n";

    std::wcout
        << L"previewSignature=";

    std::wcout
        << std::hex
        << std::uppercase
        << state.previewSignature
        << std::dec
        << L"\n";

    if (!state.message.empty())
    {
        std::wcout
            << L"previewMessage="
            << state.message
            << L"\n";
    }

    return 0;
}
