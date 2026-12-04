#include "BackendInstanceGuard.h"

namespace InlineEqBackendInstanceGuard
{
Guard::~Guard()
{
    release();
}

bool Guard::tryAcquire(
    std::string& error)
{
    if (owned_)
    {
        error.clear();
        return true;
    }

    HANDLE mutex =
        CreateMutexW(
            nullptr,
            FALSE,
            kMutexName);

    if (!mutex)
    {
        error =
            "InlineEQ backend ownership mutex could not be created";
        return false;
    }

    const DWORD wait =
        WaitForSingleObject(
            mutex,
            0);

    if (wait == WAIT_OBJECT_0 ||
        wait == WAIT_ABANDONED)
    {
        mutex_ = mutex;
        owned_ = true;
        error.clear();
        return true;
    }

    CloseHandle(
        mutex);

    if (wait == WAIT_TIMEOUT)
    {
        error =
            "Another InlineEQ backend instance or hardware control panel is active";
    }
    else
    {
        error =
            "InlineEQ backend ownership mutex wait failed";
    }

    return false;
}

void Guard::release()
{
    if (!mutex_)
        return;

    if (owned_)
    {
        ReleaseMutex(
            mutex_);
    }

    CloseHandle(
        mutex_);

    mutex_ = nullptr;
    owned_ = false;
}
} // namespace InlineEqBackendInstanceGuard
