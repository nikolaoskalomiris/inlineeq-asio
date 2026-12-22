// One temporary real-time session, no file and no audio-engine PID. Only the
// private test executable registers this provider. Never stop another session.
#include "C2PairTrace.h"
#include "C2WmRoles.h"
#include <evntrace.h>
#include <evntcons.h>
#include <cstdio>
#include <thread>

namespace InlineEqApo::PairTrace
{
GUID RunId{};
namespace
{
struct Reader
{
    DWORD pid = GetCurrentProcessId();
    Batch batch{};
    std::atomic<unsigned> received{0};
};

void WINAPI Consume(EVENT_RECORD* event)
{
    auto& reader = *static_cast<Reader*>(event->UserContext);
    const auto& h = event->EventHeader;
    if (h.ProviderId != Provider || h.ProcessId != reader.pid) return;
    reader.batch.Receive(h.ProcessId, h.EventDescriptor.Version, h.EventDescriptor.Id,
                         event->UserData, event->UserDataLength);
    reader.received.fetch_add(1, std::memory_order_relaxed);
}

struct Session
{
    EVENT_TRACE_PROPERTIES props{};
    wchar_t name[96]{};
    Session()
    {
        props.Wnode.BufferSize = sizeof(Session);
        props.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
        props.Wnode.ClientContext = 1;
        props.LoggerNameOffset = offsetof(Session, name);
    }
};
} // namespace

bool Collect(Scenario scenario, void* context)
{
    GUID run{};
    if (!scenario || RunId != GUID_NULL || CoCreateGuid(&run) != S_OK || run == GUID_NULL) return false;
    Reader reader;
    const Plan expected{reader.pid,HostPlan,WmPair::Pre,WmPair::Post};
    Session session;
    auto& p = session.props;
    p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
    p.BufferSize = 32;
    p.MinimumBuffers = 4;
    p.MaximumBuffers = 16;
    p.FlushTimer = 1;
    wchar_t name[96]{};
    swprintf_s(name, L"InlineEQ-Pair-%lu-%llu",reader.pid,GetTickCount64());
    TRACEHANDLE handle = 0;
    ULONG status = StartTraceW(&handle,name,&p);
    if (status != ERROR_SUCCESS)
    {
        std::printf("PAIR_TRACE_START_ERROR=%lu\n",status);
        return false;
    }
    EVENT_TRACE_LOGFILEW log{};
    log.LoggerName = name;
    log.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    log.EventRecordCallback = Consume;
    log.Context = &reader;
    TRACEHANDLE source = OpenTraceW(&log);
    ULONG read = ERROR_INVALID_HANDLE, flush = ERROR_INVALID_HANDLE;
    bool processed = false;
    std::thread consumer;
    if (source == INVALID_PROCESSTRACE_HANDLE) status = GetLastError();
    else
    {
        status = EnableTraceEx2(handle,&Provider,EVENT_CONTROL_CODE_ENABLE_PROVIDER,4,1,0,2000,nullptr);
        if (status == ERROR_SUCCESS)
        {
            try
            {
                consumer = std::thread([&] { read = ProcessTrace(&source,1,nullptr,nullptr); });
                // No live wrapper references may escape this scope. Stop only
                // after the final Release event and a bounded reader drain.
                RunId = run;
                processed = scenario(context);
                Session drain;
                flush = ControlTraceW(handle,nullptr,&drain.props,EVENT_TRACE_CONTROL_FLUSH);
                for (unsigned i = 0; processed && !flush && i < 200 &&
                     reader.received.load(std::memory_order_relaxed) < reader.batch.events.size(); ++i) Sleep(10);
            }
            catch (...) { processed = false; }
            RunId = {};
        }
    }
    const auto stop = ControlTraceW(handle,nullptr,&p,EVENT_TRACE_CONTROL_STOP);
    if (stop && source != INVALID_PROCESSTRACE_HANDLE) CloseTrace(source);
    if (consumer.joinable()) consumer.join();
    if (!stop && source != INVALID_PROCESSTRACE_HANDLE) CloseTrace(source);
    if (stop) std::printf("PAIR_STOP_ERROR=%lu session=%ls\n",stop,name);
    const auto lost = UINT64(p.EventsLost) + p.RealTimeBuffersLost + p.LogBuffersLost;
    const bool clean = !status && !read && !flush && !stop;
    std::printf("PAIR_OBSERVER host_pid=%lu version=%u events=%u control=%lu read=%lu flush=%lu stop=%lu lost=%llu\n",
        reader.pid,unsigned(Version),reader.received.load(),status,read,flush,stop,lost);
    const bool valid = processed && Verify(reader.batch,expected,run,clean,lost);
    std::puts(valid ? "PAIR_V4_HOST=PASS groups=10 snapshots=30 lifecycle=15" : "PAIR_V4_HOST=INCONCLUSIVE");
    return valid;
}
} // namespace InlineEqApo::PairTrace
