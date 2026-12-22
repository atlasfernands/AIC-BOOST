#pragma once
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
// Independent observer. Uses the public Direct3D 9/DXGI ETW providers. No
// callbacks inside another program. No files are written by this process.
namespace aic {
static constexpr wchar_t observerProperty[] = L"AICBoost.Present.Target.05";
static constexpr UINT frameMessage = WM_APP + 55;
static constexpr GUID dxgiId = {
    0xca11c036, 0x0102, 0x4a2d, {0xa6, 0xad, 0xf0, 0x3c, 0xfe, 0xd5, 0xd3, 0xc9}};
static constexpr GUID d3d9Id = {
    0x783aca0a, 0x790e, 0x4d7f, {0x84, 0x51, 0xaa, 0x85, 0x05, 0x11, 0xc6, 0xb9}};
struct EtwPackets {
    FrameBook book;
    double freq = 1;
    mutex gate;
    atomic<bool> lost{false};
    template <class T> static bool field(PEVENT_RECORD r, const wchar_t *name, T &v) {
        PROPERTY_DATA_DESCRIPTOR key{};
        key.PropertyName = reinterpret_cast<ULONGLONG>(name);
        key.ArrayIndex = ULONG_MAX;
        v = 0;
        return !TdhGetProperty(r, 0, nullptr, 1, &key, sizeof(T), reinterpret_cast<PBYTE>(&v));
    }
    static void WINAPI got(PEVENT_RECORD e) {
        auto *s = static_cast<EtwPackets *>(e->UserContext);
        auto &h = e->EventHeader;
        if (!s || h.ProcessId != s->book.pid)
            return;
        unsigned api = h.ProviderId == dxgiId ? 1 : h.ProviderId == d3d9Id ? 2 : 0;
        unsigned id = h.EventDescriptor.Id;
        if (!api || (api == 1 ? id != 42 && id != 43 : id != 1 && id != 2))
            return;
        U chain = 0;
        unsigned flags = 0;
        int result = 0;
        if (id == 42 || id == 1) {
            bool ok = field(e, api == 1 ? L"pIDXGISwapChain" : L"pSwapchain", chain);
            if (!ok || !field(e, L"Flags", flags)) {
                // Fixed form of the original manifest on Windows 10/11.
                if (h.EventDescriptor.Version != 0 || e->UserDataLength < 12 || !e->UserData)
                    return;
                memcpy(&chain, e->UserData, 8);
                memcpy(&flags, static_cast<BYTE *>(e->UserData) + 8, 4);
            }
        } else if (!field(e, L"Result", result)) {
            if (h.EventDescriptor.Version != 0 || e->UserDataLength < 4 || !e->UserData)
                return;
            memcpy(&result, e->UserData, 4);
        }
        try {
            lock_guard<mutex> lk(s->gate);
            s->book.event(h.ProcessId, api, id, h.ThreadId, chain, flags, result,
                          h.TimeStamp.QuadPart / s->freq);
        } catch (...) {
            s->lost = true;
        }
    }
};
static int observeFrames(DWORD parent, DWORD wanted) {
    if (!parent || wanted < 5 || wanted == parent || wanted == GetCurrentProcessId())
        return ERROR_INVALID_PARAMETER;
    auto w = FindWindowW(L"AIC_Boost_05", nullptr);
    DWORD owner = 0;
    if (!w || !GetWindowThreadProcessId(w, &owner) || owner != parent)
        return ERROR_INVALID_WINDOW_HANDLE;
    HANDLE boss = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parent);
    if (!boss)
        return ERROR_ACCESS_DENIED;
    struct Owned {
        HANDLE h;
        ~Owned() { CloseHandle(h); }
    } keep{boss};
    wchar_t a[32768]{}, b[32768]{};
    DWORD len = 32768;
    if (!QueryFullProcessImageNameW(boss, 0, a, &len) || !GetModuleFileNameW(nullptr, b, 32768) ||
        _wcsicmp(a, b) != 0)
        return ERROR_INVALID_NAME;
    auto active = [&]() {
        DWORD id = 0;
        return WaitForSingleObject(boss, 0) == WAIT_TIMEOUT && GetWindowThreadProcessId(w, &id) &&
               id == parent && reinterpret_cast<ULONG_PTR>(GetPropW(w, observerProperty)) == wanted;
    };
    if (!active())
        return ERROR_CANCELLED;
    auto send = [&](TraceStep phase, Rate r = {}, ULONG code = 0) {
        U data = U(phase) | (U(r.kind) << 8);
        if (phase == TraceStep::Live) {
            data |= U(llround(r.fps * 100)) << 12;
            data |= U(llround(min(5000., r.low) * 100)) << 36;
        } else
            data |= U(code) << 12;
        PostMessageW(w, frameMessage, wanted, LPARAM(data));
    };
    auto fail = [&](ULONG code) {
        send(code == ERROR_ACCESS_DENIED || code == ERROR_PRIVILEGE_NOT_HELD ? TraceStep::Permission
                                                                             : TraceStep::Error,
             {}, code);
        return int(code);
    };
    struct Props {
        EVENT_TRACE_PROPERTIES p;
        wchar_t label[256];
    } cfg{};
    auto name = L"AICBoost.Frames." + to_wstring(GetCurrentProcessId());
    cfg.p.Wnode.BufferSize = sizeof(cfg);
    cfg.p.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    cfg.p.Wnode.ClientContext = 1;
    cfg.p.BufferSize = 32;
    cfg.p.MinimumBuffers = 4;
    cfg.p.MaximumBuffers = 24;
    cfg.p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
    cfg.p.FlushTimer = 1;
    cfg.p.LoggerNameOffset = offsetof(Props, label);
    LARGE_INTEGER hz{};
    if (!QueryPerformanceFrequency(&hz) || !hz.QuadPart)
        return fail(ERROR_INVALID_DATA);
    EtwPackets s;
    s.book.pid = wanted;
    s.freq = double(hz.QuadPart);
    TRACEHANDLE session = 0;
    ULONG ec = StartTraceW(&session, name.c_str(), &cfg.p);
    if (ec)
        return fail(ec);
    struct SessionOwner {
        TRACEHANDLE h;
        EVENT_TRACE_PROPERTIES *p;
        ~SessionOwner() {
            if (h)
                ControlTraceW(h, nullptr, p, EVENT_TRACE_CONTROL_STOP);
        }
    } sessionGuard{session, &cfg.p};
    EVENT_TRACE_LOGFILEW log{};
    log.LoggerName = name.data();
    log.Context = &s;
    log.ProcessTraceMode =
        PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD | PROCESS_TRACE_MODE_RAW_TIMESTAMP;
    log.EventRecordCallback = EtwPackets::got;
    auto reader = OpenTraceW(&log);
    if (reader == INVALID_PROCESSTRACE_HANDLE)
        return fail(GetLastError());
    struct Consumer {
        TRACEHANDLE h;
        ~Consumer() {
            if (h != INVALID_PROCESSTRACE_HANDLE)
                CloseTrace(h);
        }
    } consumer{reader};
    EVENT_FILTER_DESCRIPTOR fd{};
    fd.Type = 0x80000004UL; // EVENT_FILTER_TYPE_PID
    fd.Size = sizeof(wanted);
    fd.Ptr = reinterpret_cast<ULONGLONG>(&wanted);
    ENABLE_TRACE_PARAMETERS par{};
    par.Version = ENABLE_TRACE_PARAMETERS_VERSION_2;
    par.EnableFilterDesc = &fd;
    par.FilterDescCount = 1;
    auto enable = [&](const GUID &provider) {
        return EnableTraceEx2(session, &provider, EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                              TRACE_LEVEL_INFORMATION, 2, 0, 1500, &par);
    };
    ULONG first = enable(dxgiId), second = enable(d3d9Id);
    if (first && second)
        return fail(first);
    atomic<bool> done{false};
    atomic<ULONG> rc{0};
    thread readThread;
    try {
        readThread = thread([&]() {
            rc = ProcessTrace(&reader, 1, nullptr, nullptr);
            done = true;
        });
    } catch (...) {
        return fail(ERROR_NOT_ENOUGH_MEMORY);
    }
    auto start = GetTickCount64(), last = start;
    ULONG oldLoss = 0;
    send(TraceStep::Ready);
    while (active() && !done) {
        if (WaitForSingleObject(boss, 400) != WAIT_TIMEOUT)
            break;
        if (!active())
            break;
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        // Detect missed buffers. On a gap invalidate the affected window.
        auto q = ControlTraceW(session, nullptr, &cfg.p, EVENT_TRACE_CONTROL_QUERY);
        ULONG dropped = q ? oldLoss : cfg.p.EventsLost + cfg.p.RealTimeBuffersLost;
        bool loss = dropped != oldLoss || s.lost.exchange(false);
        oldLoss = dropped;
        Rate rate;
        try {
            lock_guard<mutex> hold(s.gate);
            if (loss) {
                s.book.streams.clear();
                s.book.pending.clear();
            } else
                rate = s.book.read(now.QuadPart / s.freq);
        } catch (...) {
            loss = true;
        }
        if (rate.fps)
            last = GetTickCount64();
        send(loss                             ? TraceStep::Loss
             : rate.fps                       ? TraceStep::Live
             : GetTickCount64() - last > 4000 ? TraceStep::NoData
                                              : TraceStep::Ready,
             rate);
    }
    if (done && active())
        fail(rc ? rc.load() : ULONG(ERROR_INVALID_DATA));
    if (!ControlTraceW(session, nullptr, &cfg.p, EVENT_TRACE_CONTROL_STOP))
        sessionGuard.h = 0;
    CloseTrace(reader);
    consumer.h = INVALID_PROCESSTRACE_HANDLE;
    readThread.join();
    return 0;
}
static int framesMain(const wchar_t *args) {
    wistringstream input(args);
    wstring cmd, other;
    U parent = 0, pid = 0;
    if (!(input >> cmd >> parent >> pid) || cmd != L"--fps" || (input >> other) || parent > UINT32_MAX ||
        pid > UINT32_MAX)
        return ERROR_INVALID_PARAMETER;
    try {
        return observeFrames(DWORD(parent), DWORD(pid));
    } catch (...) {
        return ERROR_OUTOFMEMORY;
    }
}
} // namespace aic
