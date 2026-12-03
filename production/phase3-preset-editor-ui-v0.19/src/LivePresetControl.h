#pragma once

#include <windows.h>
#include <cstddef>
#include <cstdint>

namespace InlineEqLivePresetControl
{
constexpr wchar_t kMappingName[] =
    L"Local\\InlineEQLivePresetControl_v1";
constexpr wchar_t kRequestEventName[] =
    L"Local\\InlineEQLivePresetRequest_v1";
constexpr wchar_t kResponseEventName[] =
    L"Local\\InlineEQLivePresetResponse_v1";
constexpr wchar_t kServerMutexName[] =
    L"Local\\InlineEQLivePresetServer_v1";
constexpr wchar_t kClientMutexName[] =
    L"Local\\InlineEQLivePresetClient_v1";

constexpr std::uint32_t kMagic = 0x43504549u; // "IEPC"
constexpr std::uint32_t kVersion = 1u;
constexpr std::size_t kPathChars = 1024;
constexpr std::size_t kMessageChars = 1024;
constexpr DWORD kClientTimeoutMs = 10000;

enum class Command : LONG
{
    None = 0,
    Status = 1,
    LoadPreset = 2
};

enum class Result : LONG
{
    None = 0,
    Success = 1,
    Failure = 2
};

struct alignas(64) ControlBlock
{
    std::uint32_t magic;
    std::uint32_t version;
    volatile LONG requestSequence;
    volatile LONG responseSequence;
    volatile LONG command;
    volatile LONG result;
    wchar_t requestPath[kPathChars];
    wchar_t responseMessage[kMessageChars];
    std::uint64_t generation;
    std::uint64_t sourceFnv1a64;
    double preampDb;
};
} // namespace InlineEqLivePresetControl
