// NVIDIA's NGX must not be called from two threads at once. The upscaling runs on whatever thread of the game draws, frame generation on threads of
// Streamline's, at the same time. Both look the functions up in _nvngx.dll; here they get ones that take turns.
#pragma once
#include "split.h"
namespace ngx {
typedef uint64_t v;
typedef v (*Fn)(v, v, v, v, v, v, v, v);
using split::turn; // the same thread may enter again
static volatile LONG calls, waited;
enum { MOST = 40 };
static Fn real[MOST];
static char names[MOST][64];
static int count;
static void (*look)(const char* name, v a, v b, v c, v d); // sees the call before NVIDIA does
template <int I> static v ours(v a, v b, v c, v d, v e, v f, v g, v h) {
    InterlockedIncrement(&calls);
    if (!TryEnterCriticalSection(&turn)) { InterlockedIncrement(&waited); EnterCriticalSection(&turn); }
    v r = 0;
    // a table that is two goes on as the one that is meant
    if (split::Two* t = split::ours(a)) { if (strstr(names[I], "Destroy")) real[I]((v)t->up, b, c, d, e, f, g, h), a = (v)t->rest; else a = (v)t->now(); }
    if (split::Two* t = split::ours(b)) b = (v)t->now();
    if (split::Two* t = split::ours(c)) c = (v)t->now();
    if (split::Two* t = split::ours(d)) d = (v)t->now();
    if (look) look(names[I], a, b, c, d);
    __try {
        r = real[I](a, b, c, d, e, f, g, h);
        if (split::wanted && r == table::FOUND && a && !strcmp(names[I], "NVSDK_NGX_D3D12_GetCapabilityParameters")) {
            table::Table* second = nullptr;
            if (real[I]((v)&second, b, c, d, e, f, g, h) == table::FOUND && second) *(table::Table**)a = split::pair(second, *(table::Table**)a);
        }
    } __finally { LeaveCriticalSection(&turn); }
    return r;
}
template <int... I> static Fn pick(int i, std::integer_sequence<int, I...>) { static const Fn all[] = {ours<I>...}; return all[i]; }
static decltype(&GetProcAddress) real_find;
static FARPROC WINAPI find(HMODULE m, LPCSTR name) {
    FARPROC p = real_find(m, name);
    if (!p || (size_t)name < 65536 || strncmp(name, "NVSDK_NGX_D3D12_", 16)) return p;
    DWORD error = GetLastError();
    char path[MAX_PATH] = {};
    GetModuleFileNameA(m, path, MAX_PATH - 1);
    const char* file = strrchr(path, '\\');
    if (!_stricmp(file ? file + 1 : path, "_nvngx.dll")) {
        static SRWLOCK lock = SRWLOCK_INIT;
        AcquireSRWLockExclusive(&lock);
        int i = 0;
        while (i < count && real[i] != (Fn)p) i++;
        if (i == count && count < MOST) { real[i] = (Fn)p; strncpy_s(names[i], name, _TRUNCATE); count++; }
        if (i < count) p = (FARPROC)pick(i, std::make_integer_sequence<int, MOST>());
        ReleaseSRWLockExclusive(&lock);
    }
    SetLastError(error);
    return p;
}
}
