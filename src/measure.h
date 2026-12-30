// How long it takes from the beginning of a frame until its picture is there. Only written down; nothing waits for it.
// `lag`: the whole way, by Reflex' own reports up to the end of the card's work, and from there the wait for the screen: with frames in between the real
// picture has to let the generated ones go first, which takes their share of the time between two frames. That last part is reckoned, not seen.
// `done`: up to the card's end of the game's own work, by a fence on the game's queue. The same for DLSS and FSR, no Reflex needed. The way from there to the screen
// is not seen here and not guessed: tools/latency.py reckons it from what the test program measured by the pixels.
#pragma once
#include <algorithm>
namespace lag {
static double tick; // milliseconds of one count of the clock
static LONGLONG clock_now() { LARGE_INTEGER x; QueryPerformanceCounter(&x); return x.QuadPart; }

// ---- NVIDIA's panel. It sends a message as if a key had been pressed, and wants to hear which frame took it up; without
// an answer it shows 0. The messages come to a thread of ours, the answer is given where the game begins a frame.
static volatile LONG pinged, pings, answers, answered_ever;
static DWORD ear;
static UINT ping_message;
static DWORD WINAPI listen(void* ready) {
    MSG m;
    PeekMessageW(&m, nullptr, WM_USER, WM_USER, PM_NOREMOVE); // makes the queue
    SetEvent((HANDLE)ready);
    while (GetMessageW(&m, nullptr, 0, 0) > 0) if (m.message == ping_message) { InterlockedExchange(&pinged, 1); InterlockedIncrement(&pings); }
    return 0;
}
static bool open_ear(UINT message) {
    if (ear) return true;
    ping_message = message;
    const HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr), h = ready ? CreateThread(nullptr, 0, listen, ready, 0, &ear) : nullptr;
    if (h) { WaitForSingleObject(ready, 2000); CloseHandle(h); }
    if (ready) CloseHandle(ready);
    return h != nullptr;
}

// ---- the whole way
enum Kind { GENERATED, ALONE, OTHER, KINDS }; // with frames in between; DLSS without them; anything else
struct Begun { uint32_t n; LONGLONG at; float slept; };
struct Sums { double reflex, queue, card, to_present, slept; int reports, presents; };
struct Result { double total, queue, slept, card; };
static SRWLOCK turn = SRWLOCK_INIT;
struct Hold { Hold() { AcquireSRWLockExclusive(&turn); } ~Hold() { ReleaseSRWLockExclusive(&turn); } };
static Begun begun[64];
static struct { uint32_t n; Kind kind; bool known; } kinds_of[256]; // by the frame's number, which Reflex has too
static Sums sums[KINDS];
static double interval_ms; static int intervals, unknown;
static volatile LONG made_each = 1; // generated frames for each real one
static LONGLONG presented_last;
static uint64_t reflex_last;
static Result last_result[KINDS]; // for the test
static volatile double whole;      // ms from the card's beginning of a frame to its end, by Reflex, the pictures in between with it: the newest frame known
static void frame_begins(uint32_t n, LONGLONG before) { // before: when Reflex was asked whether to wait
    const LONGLONG now = clock_now();
    Hold h;
    begun[n % 64] = {n, now, (float)((now - before) * tick)};
}
static void handed(uint32_t n, Kind kind) { // before the game's present
    const LONGLONG now = clock_now();
    Hold h;
    if (kind == GENERATED && presented_last && (now - presented_last) * tick < 200) { interval_ms += (now - presented_last) * tick; intervals++; }
    presented_last = kind == GENERATED ? now : 0;
    kinds_of[n % 256] = {n, kind, true};
    const Begun& b = begun[n % 64];
    if (b.n == n && b.at) { Sums& s = sums[kind]; s.to_present += (now - b.at) * tick; s.slept += b.slept; s.presents++; }
}
static void reports(const sl::ReflexState& s) {
    if (!s.latencyReportAvailable) return;
    Hold h;
    uint64_t newest = reflex_last;
    for (auto& r : s.frameReport) {
        if (r.frameID <= reflex_last || !r.simStartTime || r.gpuRenderEndTime <= r.simStartTime || r.gpuRenderEndTime - r.simStartTime > 1000000) continue;
        newest = max(newest, r.frameID);
        const auto& k = kinds_of[r.frameID % 256];
        if (!k.known || k.n != r.frameID) { unknown++; continue; }
        Sums& x = sums[k.kind];
        x.reflex += (r.gpuRenderEndTime - r.simStartTime) / 1000.; x.reports++;
        // how long the finished orders lay before the card began them: what Reflex is there to shorten
        if (r.osRenderQueueStartTime && r.gpuRenderStartTime > r.osRenderQueueStartTime) x.queue += (r.gpuRenderStartTime - r.osRenderQueueStartTime) / 1000.;
        x.card += (r.gpuRenderEndTime - r.gpuRenderStartTime) / 1000.;
        if (r.frameID == newest) whole = (r.gpuRenderEndTime - r.gpuRenderStartTime) / 1000.;
    }
    reflex_last = newest;
}
static void forget() { Hold h; presented_last = 0; }
static void report() { // every ten seconds
    Sums s[KINDS]; double iv; int un;
    { Hold h; memcpy(s, sums, sizeof s); memset(sums, 0, sizeof sums); iv = intervals ? interval_ms / intervals : 0; interval_ms = intervals = 0; un = unknown; unknown = 0; }
    static const char* const names[] = {"generating", "alone", "other"};
    for (int k = 0; k < KINDS; k++) {
        const Sums& x = s[k];
        if (x.reports < 20) continue;
        const double reflex = x.reflex / x.reports, wait = k == GENERATED ? iv * made_each / (made_each + 1) : 0, per = x.presents ? 1. / x.presents : 0;
        last_result[k] = {reflex + wait, x.queue / x.reports, x.slept * per, x.card / x.reports};
        Line l;
        l.add("\"k\":\"lag\",\"kind\":\"%s\",\"total_ms\":%.1f,\"reflex_ms\":%.1f,\"wait_ms\":%.1f,\"reflex_frames\":%d,\"to_present\":%.1f,\"queue_ms\":%.2f,\"reflex_held_ms\":%.2f,\"card_ms\":%.1f", names[k], reflex + wait, reflex, wait, x.reports,
              x.to_present * per, x.queue / x.reports, x.slept * per, x.card / x.reports);
        write(l);
    }
    const LONG p = InterlockedExchange(&pings, 0), a = InterlockedExchange(&answers, 0);
    if (!p && !un) return;
    Line l;
    l.add("\"k\":\"lag_check\",\"reflex_unknown\":%d,\"pings\":%ld,\"answers\":%ld", un, p, a);
    write(l);
}
}
namespace done {
static ID3D12CommandQueue* queue; // the game's; it keeps it alive
static ID3D12Fence* fence;
static HANDLE event_;
static UINT64 value;
struct Handed { UINT64 value; LONGLONG begun; int by; bool made; double handed; };
static Handed ring[64];
static volatile LONG in, out;
static HANDLE more;
static volatile ULONGLONG dlss_at, fsr_at, fsr_made_at; // when each was last at work
enum By { DLSS, FSR, NONE, BYS };
struct Heap { float done[2048], gap[2048]; int n, gaps; };
static Heap heaps[BYS][2];
static SRWLOCK turn = SRWLOCK_INIT;
static LONGLONG last_at; static int last_kind = -1;
static float last_done[BYS][2];
static volatile double finished_at;      // when the card was last through with a frame's orders
static volatile double work;             // ms the card needed for the last frame's orders, without waiting for them or for the frame before
static volatile bool by_amd, synced; // whose swap chain, and V-Sync, at the last frame
static DWORD WINAPI wait(void*) {
    for (;;) {
        WaitForSingleObject(more, INFINITE);
        while (out != in) {
            const Handed h = ring[out % 64];
            if (fence->GetCompletedValue() < h.value) { fence->SetEventOnCompletion(h.value, event_); WaitForSingleObject(event_, 1000); }
            { const double at = pace::now(); static double before; work = at - max(before, h.handed); before = at; finished_at = at; }
            const double ms = (lag::clock_now() - h.begun) * lag::tick;
            AcquireSRWLockExclusive(&turn);
            Heap& p = heaps[h.by][h.made];
            if (ms > 0 && ms < 1000 && p.n < 2048) p.done[p.n++] = (float)ms;
            ReleaseSRWLockExclusive(&turn);
            InterlockedIncrement(&out);
        }
    }
}
static void use(ID3D12CommandQueue* q) { // at the making of a swap chain, when nothing is presented
    if (!q || q == queue) return;
    ID3D12Device* d = nullptr;
    if (!fence) {
        if (FAILED(q->GetDevice(IID_PPV_ARGS(&d)))) return;
        const HRESULT hr = d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
        d->Release();
        if (FAILED(hr)) { fence = nullptr; return; }
        event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr); more = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (HANDLE h = CreateThread(nullptr, 0, wait, nullptr, 0, nullptr)) { SetThreadPriority(h, THREAD_PRIORITY_HIGHEST); CloseHandle(h); }
    }
    queue = q;
}
static void handed(uint32_t n, bool ours_made) { // the game has given all orders of frame n to the card and presents it next
    if (!queue || !fence) return;
    LONGLONG begun = 0;
    { lag::Hold h; const lag::Begun& b = lag::begun[n % 64]; if (b.n == n) begun = b.at; }
    const ULONGLONG now = GetTickCount64();
    const int by = now - dlss_at < 200 ? DLSS : now - fsr_at < 200 ? FSR : NONE;
    const bool made = by == FSR ? now - fsr_made_at < 200 : ours_made;
    const LONGLONG at = lag::clock_now();
    const int kind = by * 2 + made;
    if (last_kind == kind && last_at) {
        const double gap = (at - last_at) * lag::tick;
        AcquireSRWLockExclusive(&turn);
        Heap& p = heaps[by][made];
        if (gap < 1000 && p.gaps < 2048) p.gap[p.gaps++] = (float)gap;
        ReleaseSRWLockExclusive(&turn);
    }
    last_kind = kind; last_at = at;
    if (!begun || in - out >= 60 || FAILED(queue->Signal(fence, value + 1))) return;
    ring[in % 64] = {++value, begun, by, made, pace::now()};
    InterlockedIncrement(&in);
    SetEvent(more);
}
static void report() {
    static Heap h;
    static const char* names[] = {"dlss", "fsr", "none"};
    for (int by = 0; by < BYS; by++) for (int made = 0; made < 2; made++) {
        AcquireSRWLockExclusive(&turn);
        h = heaps[by][made]; heaps[by][made].n = heaps[by][made].gaps = 0;
        ReleaseSRWLockExclusive(&turn);
        if (h.n < 20 || h.gaps < 20) continue;
        std::sort(h.done, h.done + h.n); std::sort(h.gap, h.gap + h.gaps);
        double d = 0, g = 0, slow = 0;
        for (int i = 0; i < h.n; i++) d += h.done[i];
        for (int i = 0; i < h.gaps; i++) g += h.gap[i];
        const int k = max(1, h.gaps / 100);
        for (int i = h.gaps - k; i < h.gaps; i++) slow += h.gap[i];
        d /= h.n; g /= h.gaps; slow /= k;
        last_done[by][made] = (float)d;
        Line l;
        l.add("\"k\":\"done\",\"by\":\"%s\",\"generating\":%d,\"frames\":%d,\"fps\":%.1f,\"slowest_1_percent_fps\":%.1f,\"done_ms\":%.1f,\"done_worst20th\":%.1f,\"display\":\"%s\",\"vsync\":%d", names[by], made, h.n, 1000 / g, 1000 / slow, d, h.done[h.n * 19 / 20], by_amd ? "amd" : "other", (int)synced);
        write(l);
    }
}
}
