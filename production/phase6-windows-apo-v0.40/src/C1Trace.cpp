// Diagnostic executable only. One transient, real-time ETW session. No ETL,
// no kernel providers, and no interaction with another controller's session.
#include "C1Observation.h"
#include <evntrace.h>
#include <evntcons.h>
#include <cstdio>
#include <cstring>
#include <thread>

using namespace InlineEqApo::C1;

bool CheckC1Counters(IClassFactory*, REFCLSID, UINT64);
bool LiveChrome(IClassFactory*, REFCLSID, DWORD, const wchar_t*, Record&);

namespace
{
struct Result
{
    explicit Result(DWORD target) : pid(target) {}
    DWORD pid;
    std::atomic<unsigned> released{0};
    unsigned records = 0, ended = 0, discoveries = 0, snapshots = 0;
    Record totals[3]{}; // Bounded self-test comparison only; print all observations.
};

void WINAPI Consume(EVENT_RECORD* event)
{
    auto& result = *static_cast<Result*>(event->UserContext);
    const auto& h = event->EventHeader;
    const auto id = h.EventDescriptor.Id;
    if (h.ProviderId != ProviderId || h.ProcessId != result.pid || h.EventDescriptor.Version != EventVersion ||
        id < 1 || id > 6 || event->UserDataLength != sizeof(Record) || !event->UserData) return;
    Record data{};
    std::memcpy(&data, event->UserData, sizeof(data));
    const auto stage = static_cast<Stage>(id - 1);
    const char* names[] = {"created", "initialized", "locked", "unlocked", "released", "snapshot"};
    wchar_t instance[40]{}, endpoint[40]{}, mode[40]{};
    StringFromGUID2(data.instance, instance, ARRAYSIZE(instance));
    StringFromGUID2(data.endpoint, endpoint, ARRAYSIZE(endpoint));
    StringFromGUID2(data.mode, mode, ARRAYSIZE(mode));
    std::printf("C1 pid=%lu stage=%s instance=%ls generation=%u endpoint=%ls mode=%ls v=%u discovery=%u locked=%u "
                "tag=%u bits=%u/%u ch=%u mask=%x hz=%u calls=%llu valid=%llu silent=%llu",
                h.ProcessId, names[id-1], instance, data.generation,
                data.endpoint == GUID_NULL ? L"unknown" : endpoint, data.mode == GUID_NULL ? L"unknown" : mode,
                data.initVersion, data.discoveryOnly, data.locked, data.tag, data.validBits, data.containerBits,
                data.channels, data.mask, data.rate, data.calls, data.validFrames, data.silentFrames);
#ifdef INLINEEQ_APO_C2_JBL
    wchar_t child[40]{}, metadata[40]{};
    StringFromGUID2(data.childClass, child, ARRAYSIZE(child));
    StringFromGUID2(data.childMetadata, metadata, ARRAYSIZE(metadata));
    std::printf(" child=%ls metadata=%ls latency100ns=%lld childCalls=%llu childFrames=%llu childErrors=%llu",
        child, metadata, data.childLatency, data.childCalls, data.childFrames, data.childErrors);
#endif
    if (data.tag == WAVE_FORMAT_IEEE_FLOAT && data.containerBits == 32)
        std::printf(" signalBlocks=%llu\n", data.signalBlocks);
    else std::puts(" signalBlocks=n/a");
    ++result.records;
    if (stage == Stage::Released) ++result.released;
    if (stage == Stage::Snapshot) ++result.snapshots;
    if (stage == Stage::Initialized && data.discoveryOnly) ++result.discoveries;
    if (stage == Stage::Unlocked)
    {
        if (result.ended < ARRAYSIZE(result.totals)) result.totals[result.ended] = data;
        ++result.ended;
    }
}

bool CounterMatch(const Result& r)
{
    const auto& first = r.totals[0];
    const auto& second = r.totals[1];
    const auto& silent = r.totals[2];
    return r.discoveries == 1 && r.snapshots >= 3 && r.ended == 3 && first.instance != GUID_NULL &&
        first.instance == second.instance && first.instance != silent.instance &&
        first.generation == 1 && first.calls == 3 && first.validFrames == 17 && first.silentFrames == 9 &&
        first.signalBlocks == 1 && !second.signalBlocks && !silent.signalBlocks &&
        second.generation == 2 && second.calls == 2 && second.validFrames == 10 && !second.silentFrames &&
        silent.generation == 1 && silent.calls == 1 && !silent.validFrames && silent.silentFrames == 32;
}
}

// A null factory means watch a separately identified PID, never load a test DLL.
int RunC1(IClassFactory* factory, REFCLSID clsid, DWORD pid, const wchar_t* endpoint)
{
    struct Session { EVENT_TRACE_PROPERTIES props; wchar_t name[96]; } session{};
    auto& p = session.props;
    p.Wnode.BufferSize = sizeof(session);
    p.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    p.Wnode.ClientContext = 1;
    p.LoggerNameOffset = offsetof(Session, name);
    p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
    p.BufferSize = 16;
    p.MinimumBuffers = 4;
    p.MaximumBuffers = 16;
    p.FlushTimer = 1;
    wchar_t name[96]{};
    swprintf_s(name, L"InlineEQ-C1-%lu-%llu", GetCurrentProcessId(), GetTickCount64());
    TRACEHANDLE sessionHandle = 0;
    ULONG status = StartTraceW(&sessionHandle, name, &p);
    if (status != ERROR_SUCCESS)
    {
        std::printf("C1_START_ERROR=%lu\n", status);
        return 1;
    }
    Result result{factory ? GetCurrentProcessId() : pid};
    EVENT_TRACE_LOGFILEW log{};
    log.LoggerName = name;
    log.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    log.EventRecordCallback = Consume;
    log.Context = &result;
    TRACEHANDLE reader = OpenTraceW(&log);
    bool ok = false;
    Record expected{};
    std::thread consumer;
    ULONG readStatus = ERROR_INVALID_HANDLE;
    if (reader == INVALID_PROCESSTRACE_HANDLE) status = GetLastError();
    else
    {
        status = EnableTraceEx2(sessionHandle, &ProviderId, EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                                4, 1, 0, 2000, nullptr);
        if (status == ERROR_SUCCESS)
        {
            try
            {
                consumer = std::thread([&] { readStatus = ProcessTrace(&reader, 1, nullptr, nullptr); });
                if (factory)
                {
                    ok = endpoint ? LiveChrome(factory, clsid, pid, endpoint, expected) :
                        CheckC1Counters(factory, clsid, sessionHandle);
                    // A tiny synthetic case may finish before ProcessTrace enters
                    // the session. Drain before STOP, not after losing the handle.
                    Session flush{};
                    flush.props.Wnode.BufferSize = sizeof(flush);
                    flush.props.LoggerNameOffset = offsetof(Session, name);
                    const auto flushStatus = ControlTraceW(sessionHandle, nullptr, &flush.props, EVENT_TRACE_CONTROL_FLUSH);
                    const unsigned required = endpoint ? 1u : 3u;
                    for (int i = 0; i < 200 && result.released.load() < required; ++i) Sleep(10);
                    std::printf("C1_DRAIN host_ok=%u flush=%lu released=%u required=%u\n",
                                unsigned(ok), flushStatus, result.released.load(), required);
                    if (result.released.load() < required || flushStatus != ERROR_SUCCESS) ok = false;
                }
                else
                {
                    ok = true;
                    for (int i = 0; i < 5; ++i)
                    {
                        Sleep(600);
                        status = EnableTraceEx2(sessionHandle, &ProviderId, EVENT_CONTROL_CODE_CAPTURE_STATE,
                                                4, 1, 0, 1000, nullptr);
                        if (status != ERROR_SUCCESS) { ok = false; break; }
                    }
                }
            }
            catch (...) { ok = false; }
        }
    }
    const auto stop = ControlTraceW(sessionHandle, nullptr, &p, EVENT_TRACE_CONTROL_STOP);
    if (stop != ERROR_SUCCESS)
    {
        std::printf("C1_STOP_ERROR=%lu session=%ls\n", stop, name);
        if (reader != INVALID_PROCESSTRACE_HANDLE) CloseTrace(reader);
    }
    if (consumer.joinable()) consumer.join();
    if (stop == ERROR_SUCCESS && reader != INVALID_PROCESSTRACE_HANDLE) CloseTrace(reader);
    std::printf("C1_OBSERVER pid=%lu events=%u control=%lu read=%lu stop=%lu lost=%lu realtime_lost=%lu\n",
                result.pid, result.records, status, readStatus, stop, p.EventsLost, p.RealTimeBuffersLost);
    if (!ok || status || readStatus || stop || p.EventsLost || p.RealTimeBuffersLost || !result.records)
    {
        std::puts("C1_RESULT=INCONCLUSIVE");
        return 1;
    }
    if (!factory)
    {
        std::puts("C1_EVENTS_OBSERVED (inspect per-instance deltas; no automatic stream attribution)");
        return 0;
    }
    const auto& observed = result.totals[0];
    const bool match = endpoint ? result.ended == 1 && observed.instance != GUID_NULL &&
        observed.generation == 1 && !observed.discoveryOnly && observed.calls == expected.calls &&
        observed.validFrames == expected.validFrames && observed.silentFrames == expected.silentFrames &&
        observed.signalBlocks == expected.signalBlocks && observed.channels == expected.channels &&
        observed.rate == expected.rate : CounterMatch(result);
    std::printf("%s=%s\n", endpoint ? "LIVE_HOST_COUNTERS" : "C1_ISOLATION", match ? "PASS" : "FAIL");
    return match ? 0 : 1;
}
