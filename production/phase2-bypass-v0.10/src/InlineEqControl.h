#pragma once
#include <windows.h>
#include <cstdint>

namespace YamahaInlineEqControl
{
    constexpr wchar_t kMappingName[] = L"Local\\YamahaA1InlineEQControl_v1";
    constexpr std::uint32_t kMagic = 0x51454159u; // "YAEQ"
    constexpr std::uint32_t kVersion = 1u;

    struct alignas(64) ControlBlock
    {
        std::uint32_t magic;
        std::uint32_t version;
        volatile LONG enabled;
        volatile LONG appliedEnabled;
    };

    static_assert(
        sizeof(ControlBlock) == 64,
        "InlineEQ bypass control v1 ABI must remain one 64-byte cache line");
}
