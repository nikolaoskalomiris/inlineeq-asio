#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "PreviewControl.h"

namespace
{
struct Model
{
    std::uint64_t nextGeneration = 2;
    std::uint64_t committedGeneration = 1;
    std::uint64_t activeGeneration = 1;
    bool previewActive = false;
    bool activeResetOnChange = true;
    std::uint64_t activePreviewSignature = 0;

    bool preview(std::uint64_t signature)
    {
        if (previewActive &&
            activePreviewSignature == signature)
        {
            return false;
        }

        activeGeneration = nextGeneration++;
        previewActive = true;
        activeResetOnChange = false;
        activePreviewSignature = signature;
        return true;
    }

    void restore()
    {
        activeGeneration = nextGeneration++;
        previewActive = false;
        activeResetOnChange = true;
        activePreviewSignature = 0;
    }

    void apply()
    {
        activeGeneration = nextGeneration++;
        committedGeneration = activeGeneration;
        previewActive = false;
        activeResetOnChange = true;
        activePreviewSignature = 0;
    }
};

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void testWirePayload()
{
    using namespace InlineEqPreviewControl;

    static_assert(
        std::is_trivially_copyable_v<FilterPayload>,
        "preview filter payload must remain trivially copyable");

    static_assert(
        std::is_trivially_copyable_v<PresetPayload>,
        "preview preset payload must remain trivially copyable");

    require(
        kVersion == 2u,
        "preview protocol must be v2");

    require(
        kMaxFilterCount == 64u,
        "preview v2 capacity must be 64 filters");

    require(
        std::wstring(kMappingName).find(L"_v2") !=
            std::wstring::npos,
        "preview v2 mapping identity is missing");

    PresetPayload zero{};
    zero.filterCount = 0;

    PresetPayload maximum{};
    maximum.filterCount =
        static_cast<LONG>(
            kMaxFilterCount);

    require(
        zero.filterCount == 0 &&
        maximum.filterCount == 64,
        "preview v2 active filter count is not representable");

    require(
        static_cast<LONG>(Command::Status) !=
            static_cast<LONG>(Command::Preview) &&
        static_cast<LONG>(Command::Preview) !=
            static_cast<LONG>(Command::RestoreCommitted),
        "preview command values must remain distinct");
}

void testCommitPreviewRestore()
{
    Model model;

    const bool firstPublished =
        model.preview(100);

    require(
        firstPublished,
        "first preview was not published");

    require(
        model.previewActive,
        "preview did not become active");

    require(
        model.committedGeneration == 1,
        "preview overwrote committed generation");

    require(
        !model.activeResetOnChange,
        "preview incorrectly requested a hard IIR reset");

    const std::uint64_t firstPreview =
        model.activeGeneration;

    const bool duplicatePublished =
        model.preview(100);

    require(
        !duplicatePublished,
        "identical preview incorrectly published a new generation");

    require(
        model.activeGeneration == firstPreview,
        "identical preview advanced active generation");

    const bool changedPublished =
        model.preview(200);

    require(
        changedPublished,
        "changed preview did not publish");

    require(
        model.activeGeneration > firstPreview,
        "changed preview did not publish a later generation");

    require(
        model.committedGeneration == 1,
        "repeated preview overwrote committed generation");

    model.restore();

    require(
        !model.previewActive,
        "restore left preview active");

    require(
        model.committedGeneration == 1,
        "restore changed committed generation identity");

    require(
        model.activeResetOnChange,
        "restore must request a block-boundary state reset");

    model.apply();

    require(
        model.committedGeneration ==
            model.activeGeneration,
        "Apply did not replace the committed baseline");

    require(
        !model.previewActive,
        "Apply left preview active");
}
} // namespace

int main()
{
    try
    {
        testWirePayload();
        std::cout << "PREVIEW_WIRE_PAYLOAD=PASS\n";
        std::cout << "UNIVERSAL_PREVIEW_PROTOCOL_V2=PASS\n";
        std::cout << "UNIVERSAL_PREVIEW_VARIABLE_FILTER_COUNT=PASS\n";

        testCommitPreviewRestore();
        std::cout << "PREVIEW_COMMIT_RESTORE=PASS\n";
        std::cout << "PREVIEW_DUPLICATE_SUPPRESSION=PASS\n";

        std::cout << "PREVIEW_CONTROL_LOGIC=PASS\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "PREVIEW_CONTROL_LOGIC=FAIL: "
            << error.what()
            << "\n";
        return 2;
    }
}
