#include "BackendInstanceGuard.h"

#include <cstdio>
#include <string>
#include <windows.h>

namespace
{
struct WorkerResult
{
    bool acquired = false;
    std::string error;
};

DWORD WINAPI contentionWorker(
    void* context)
{
    auto* result =
        static_cast<WorkerResult*>(
            context);

    InlineEqBackendInstanceGuard::Guard guard;
    result->acquired =
        guard.tryAcquire(
            result->error);

    if (result->acquired)
        guard.release();

    return 0;
}
} // namespace

int main()
{
    InlineEqBackendInstanceGuard::Guard first;
    std::string error;

    if (!first.tryAcquire(error))
    {
        std::fprintf(
            stderr,
            "first acquire failed: %s\n",
            error.c_str());
        return 1;
    }

    WorkerResult workerResult;
    HANDLE thread =
        CreateThread(
            nullptr,
            0,
            contentionWorker,
            &workerResult,
            0,
            nullptr);

    if (!thread)
    {
        std::fprintf(
            stderr,
            "worker thread creation failed\n");
        return 2;
    }

    WaitForSingleObject(
        thread,
        INFINITE);
    CloseHandle(
        thread);

    if (workerResult.acquired)
    {
        std::fprintf(
            stderr,
            "second thread unexpectedly acquired the owned backend mutex\n");
        return 3;
    }

    first.release();

    InlineEqBackendInstanceGuard::Guard second;
    if (!second.tryAcquire(error))
    {
        std::fprintf(
            stderr,
            "reacquire after release failed: %s\n",
            error.c_str());
        return 4;
    }

    second.release();

    std::printf(
        "BACKEND_INSTANCE_GUARD_TESTS=PASS\n");
    return 0;
}
