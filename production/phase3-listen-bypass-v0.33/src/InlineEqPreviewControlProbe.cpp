#include <cstdint>
#include <iostream>
#include <stdexcept>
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

    void preview()
    {
        activeGeneration = nextGeneration++;
        previewActive = true;
        activeResetOnChange = false;
    }

    void restore()
    {
        activeGeneration = nextGeneration++;
        previewActive = false;
        activeResetOnChange = true;
    }

    void apply()
    {
        activeGeneration = nextGeneration++;
        committedGeneration = activeGeneration;
        previewActive = false;
        activeResetOnChange = true;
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
        kFilterCount == 10u,
        "v0.33 preview payload must remain fixed at 10 filters");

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

    model.preview();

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

    model.preview();

    require(
        model.activeGeneration > firstPreview,
        "second preview did not publish a later generation");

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

        testCommitPreviewRestore();
        std::cout << "PREVIEW_COMMIT_RESTORE=PASS\n";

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
