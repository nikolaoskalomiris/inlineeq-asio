#pragma once

#include <string>
#include <windows.h>

namespace InlineEqBackendInstanceGuard
{
inline constexpr wchar_t kMutexName[] =
    L"Local\\InlineEQBackendInstanceOwner_v1";

class Guard
{
public:
    Guard() = default;
    ~Guard();

    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;

    bool tryAcquire(std::string& error);
    void release();

    bool owns() const noexcept
    {
        return owned_;
    }

private:
    HANDLE mutex_ = nullptr;
    bool owned_ = false;
};
} // namespace InlineEqBackendInstanceGuard
