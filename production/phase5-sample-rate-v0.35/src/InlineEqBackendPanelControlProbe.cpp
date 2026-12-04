#include "BackendPanelClient.h"
#include "BackendPanelControl.h"

#include <cstdio>
#include <cwchar>

#include <windows.h>

namespace
{
constexpr wchar_t kProbeWindowClass[] =
    L"InlineEQBackendPanelControlProbeWindow";

constexpr wchar_t kBackendClsid[] =
    L"{CB7F9FFD-A33B-48B2-8BC0-437D94F37142}";

struct WorkerResult
{
    InlineEqBackendPanelClient::RequestResult
        statusResult =
            InlineEqBackendPanelClient::RequestResult::SystemError;
    InlineEqBackendPanelClient::RequestResult
        openResult =
            InlineEqBackendPanelClient::RequestResult::SystemError;
    InlineEqBackendPanelClient::RequestResult
        mismatchResult =
            InlineEqBackendPanelClient::RequestResult::SystemError;
};

LRESULT CALLBACK probeWindowProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* create =
            reinterpret_cast<CREATESTRUCTW*>(
                lParam);

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(
                create->lpCreateParams));
    }

    auto* control =
        reinterpret_cast<
            InlineEqBackendPanelControl::ControlBlock*>(
                GetWindowLongPtrW(
                    window,
                    GWLP_USERDATA));

    if (control &&
        message ==
            InlineEqBackendPanelControl::messageId())
    {
        const LONG sequence =
            static_cast<LONG>(
                wParam);

        InterlockedExchange(
            &control->inProgress,
            1);
        InterlockedExchange(
            &control->result,
            static_cast<LONG>(
                InlineEqBackendPanelControl::Result::Accepted));
        InterlockedExchange(
            &control->acceptedSequence,
            sequence);

        HANDLE accepted =
            OpenEventW(
                EVENT_MODIFY_STATE,
                FALSE,
                InlineEqBackendPanelControl::kAcceptedEventName);

        if (accepted)
        {
            SetEvent(
                accepted);
            CloseHandle(
                accepted);
        }

        InterlockedExchange(
            &control->asioResult,
            0);
        InterlockedExchange(
            &control->result,
            static_cast<LONG>(
                InlineEqBackendPanelControl::Result::Completed));
        InterlockedExchange(
            &control->completedSequence,
            sequence);
        InterlockedExchange(
            &control->inProgress,
            0);

        return 0;
    }

    return DefWindowProcW(
        window,
        message,
        wParam,
        lParam);
}

DWORD WINAPI clientWorker(
    void* contextValue)
{
    auto* result =
        static_cast<WorkerResult*>(
            contextValue);

    InlineEqBackendPanelClient::State state;

    result->statusResult =
        InlineEqBackendPanelClient::status(
            state);

    if (result->statusResult !=
            InlineEqBackendPanelClient::RequestResult::Success ||
        _wcsicmp(
            state.backendClsid.c_str(),
            kBackendClsid) != 0)
    {
        return 1;
    }

    result->openResult =
        InlineEqBackendPanelClient::open(
            kBackendClsid,
            state);

    result->mismatchResult =
        InlineEqBackendPanelClient::open(
            L"{00000000-0000-0000-0000-000000000001}",
            state);

    return 0;
}
} // namespace

int main()
{
    using namespace InlineEqBackendPanelControl;

    HANDLE mapping =
        CreateFileMappingW(
            INVALID_HANDLE_VALUE,
            nullptr,
            PAGE_READWRITE,
            0,
            static_cast<DWORD>(
                sizeof(ControlBlock)),
            kMappingName);

    if (!mapping ||
        GetLastError() ==
            ERROR_ALREADY_EXISTS)
    {
        if (mapping)
            CloseHandle(mapping);
        return 1;
    }

    auto* control =
        static_cast<ControlBlock*>(
            MapViewOfFile(
                mapping,
                FILE_MAP_ALL_ACCESS,
                0,
                0,
                sizeof(ControlBlock)));

    if (!control)
    {
        CloseHandle(mapping);
        return 2;
    }

    ZeroMemory(
        control,
        sizeof(ControlBlock));
    control->magic =
        kMagic;
    control->version =
        kVersion;

    wcsncpy_s(
        control->backendClsid,
        kClsidChars,
        kBackendClsid,
        _TRUNCATE);

    HANDLE accepted =
        CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            kAcceptedEventName);
    HANDLE completed =
        CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            kCompletedEventName);

    if (!accepted ||
        !completed)
    {
        if (accepted)
            CloseHandle(accepted);
        if (completed)
            CloseHandle(completed);
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 3;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize =
        sizeof(windowClass);
    windowClass.lpfnWndProc =
        probeWindowProc;
    windowClass.hInstance =
        GetModuleHandleW(nullptr);
    windowClass.lpszClassName =
        kProbeWindowClass;

    if (!RegisterClassExW(
            &windowClass) &&
        GetLastError() !=
            ERROR_CLASS_ALREADY_EXISTS)
    {
        CloseHandle(completed);
        CloseHandle(accepted);
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 4;
    }

    HWND dispatcher =
        CreateWindowExW(
            0,
            kProbeWindowClass,
            L"",
            0,
            0,
            0,
            0,
            0,
            HWND_MESSAGE,
            nullptr,
            GetModuleHandleW(nullptr),
            control);

    if (!dispatcher)
    {
        CloseHandle(completed);
        CloseHandle(accepted);
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 5;
    }

    control->dispatcherHwnd =
        static_cast<std::uint64_t>(
            reinterpret_cast<std::uintptr_t>(
                dispatcher));
    control->dispatcherThreadId =
        GetCurrentThreadId();

    WorkerResult workerResult;

    HANDLE worker =
        CreateThread(
            nullptr,
            0,
            clientWorker,
            &workerResult,
            0,
            nullptr);

    if (!worker)
    {
        DestroyWindow(dispatcher);
        CloseHandle(completed);
        CloseHandle(accepted);
        UnmapViewOfFile(control);
        CloseHandle(mapping);
        return 6;
    }

    const ULONGLONG deadline =
        GetTickCount64() +
        5000;

    while (WaitForSingleObject(
               worker,
               0) ==
           WAIT_TIMEOUT)
    {
        if (GetTickCount64() >
            deadline)
        {
            TerminateThread(
                worker,
                1);
            CloseHandle(worker);
            DestroyWindow(dispatcher);
            CloseHandle(completed);
            CloseHandle(accepted);
            UnmapViewOfFile(control);
            CloseHandle(mapping);
            return 7;
        }

        MSG message{};
        while (PeekMessageW(
            &message,
            nullptr,
            0,
            0,
            PM_REMOVE))
        {
            TranslateMessage(
                &message);
            DispatchMessageW(
                &message);
        }

        MsgWaitForMultipleObjectsEx(
            0,
            nullptr,
            10,
            QS_ALLINPUT,
            MWMO_INPUTAVAILABLE);
    }

    DWORD workerExit = 1;
    GetExitCodeThread(
        worker,
        &workerExit);
    CloseHandle(
        worker);

    const bool ok =
        workerExit == 0 &&
        workerResult.statusResult ==
            InlineEqBackendPanelClient::RequestResult::Success &&
        workerResult.openResult ==
            InlineEqBackendPanelClient::RequestResult::Success &&
        workerResult.mismatchResult ==
            InlineEqBackendPanelClient::RequestResult::BackendMismatch &&
        InterlockedCompareExchange(
            &control->acceptedSequence,
            0,
            0) == 1 &&
        InterlockedCompareExchange(
            &control->completedSequence,
            0,
            0) == 1;

    DestroyWindow(
        dispatcher);
    CloseHandle(
        completed);
    CloseHandle(
        accepted);
    UnmapViewOfFile(
        control);
    CloseHandle(
        mapping);

    if (!ok)
        return 8;

    std::printf(
        "BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS\n");
    return 0;
}
