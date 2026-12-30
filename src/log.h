// The record of a session: framegen\logs\probe-<date>-<time>-<process>.jsonl, one JSON object a line. It says what this computer can do, every change of the
// display and of a choice, ten seconds of frames and latency in a line, and faults. Nothing of the user is in it.
#pragma once
namespace say {
static FILE* file;
static SRWLOCK turn = SRWLOCK_INIT;
static ULONGLONG start;
}
struct Line {
    char text[6000];
    int n = 0;
    void add(const char* format, ...) {
        va_list a;
        va_start(a, format);
        const int room = (int)sizeof text - n, k = _vsnprintf_s(text + n, room, _TRUNCATE, format, a);
        n = k < 0 ? (int)strlen(text) : n + k;
        va_end(a);
    }
    void number(float f) { if (isfinite(f)) add("%.9g", f); else add(isnan(f) ? "NaN" : f > 0 ? "Infinity" : "-Infinity"); }
};
static void write(const Line& l) {
    if (!say::file) return;
    AcquireSRWLockExclusive(&say::turn);
    fprintf(say::file, "{\"t\":%llu,\"thread\":%lu,%s}\n", GetTickCount64() - say::start, GetCurrentThreadId(), l.text);
    fflush(say::file);
    ReleaseSRWLockExclusive(&say::turn);
}
// Reading the game's structures must never bring the game down.
template <class F> static void safely(F f) {
    __try { f(); } __except (EXCEPTION_EXECUTE_HANDLER) {
        static volatile LONG times;
        if (InterlockedIncrement(&times) < 20) { Line l; l.add("\"k\":\"unreadable\",\"code\":%lu", GetExceptionCode()); write(l); }
    }
}
static bool first(const char* text) { // true the first time this text is seen
    static SRWLOCK lock = SRWLOCK_INIT;
    static uint64_t seen[2048];
    static int count;
    uint64_t h = 14695981039346656037ull;
    for (; *text; text++) h = (h ^ (unsigned char)*text) * 1099511628211ull;
    AcquireSRWLockExclusive(&lock);
    bool fresh = count < 2048;
    for (int i = 0; i < count && fresh; i++) fresh = seen[i] != h;
    if (fresh) seen[count++] = h;
    ReleaseSRWLockExclusive(&lock);
    return fresh;
}
static void tell(const char* what, long long a = 0, long long b = 0) {
    Line l;
    l.add("\"k\":\"framegen\",\"what\":\"%s\",\"a\":%lld,\"b\":%lld", what, a, b);
    write(l);
}
namespace say {
static void open() {
    start = GetTickCount64();
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[80];
    swprintf_s(name, L"logs\\probe-%04d%02d%02d-%02d%02d%02d-%lu.jsonl", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, GetCurrentProcessId());
    file = _wfsopen(place::own(name), L"w", _SH_DENYWR);
}
static void tidy() { // the twenty newest stay; their names stand in the order of time
    static wchar_t names[400][64];
    int n = 0;
    WIN32_FIND_DATAW d;
    const HANDLE h = FindFirstFileW(place::own(L"logs\\probe-*.jsonl"), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do if (n < 400 && wcslen(d.cFileName) < 50) wcscpy_s(names[n++], d.cFileName); while (FindNextFileW(h, &d));
    FindClose(h);
    std::sort((std::array<wchar_t, 64>*)names, (std::array<wchar_t, 64>*)names + n, [](const std::array<wchar_t, 64>& a, const std::array<wchar_t, 64>& b) { return wcscmp(a.data(), b.data()) < 0; });
    for (int i = 0; i + 20 < n; i++) { wchar_t old[80]; swprintf_s(old, L"logs\\%s", names[i]); DeleteFileW(place::own(old)); }
}
}
