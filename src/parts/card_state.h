// What NVIDIA's own management library (nvml.dll, part of every driver) says of the card: clock, heat, power and why it is held down. Reads only, a few times a second, on a thread of
// its own, for the record: without the clock nobody can tell a card that is at its end from one that the driver has let doze.
#pragma once
#include <windows.h>
namespace card_state {
static volatile LONGLONG asks_since, asked_at; static volatile LONG asked_us; // the question that is being asked now, or 0; when the last answer came, on the computer's clock; how long it took. For the record of long frames: does asking hold up the card?
static volatile LONG memory_clock, state = -1; // MHz; 0 is the state of most power, 15 of least
static volatile LONG clock, heat, power, reasons; // MHz, degrees, W, NVML's bits (1 idle, 4 power limit, 0x20 and 0x40 heat); 0: not known
static DWORD WINAPI watch(void*) {
    const HMODULE l = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!l) return 0;
    void* card = nullptr;
    const auto init = (int (*)())GetProcAddress(l, "nvmlInit_v2"); const auto get = (int (*)(unsigned, void**))GetProcAddress(l, "nvmlDeviceGetHandleByIndex_v2");
    const auto clocks = (int (*)(void*, int, unsigned*))GetProcAddress(l, "nvmlDeviceGetClockInfo"), temperature = (int (*)(void*, int, unsigned*))GetProcAddress(l, "nvmlDeviceGetTemperature");
    const auto watts = (int (*)(void*, unsigned*))GetProcAddress(l, "nvmlDeviceGetPowerUsage"); const auto why = (int (*)(void*, unsigned long long*))GetProcAddress(l, "nvmlDeviceGetCurrentClocksThrottleReasons");
    const auto level = (int (*)(void*, int*))GetProcAddress(l, "nvmlDeviceGetPerformanceState");
    if (!init || !get || !clocks || init() || get(0, &card)) return 0;
    for (;; Sleep(200)) {
        unsigned x = 0; unsigned long long r = 0; LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); asks_since = a.QuadPart;
        clock = clocks(card, 0, &x) ? 0 : (LONG)x;
        memory_clock = clocks(card, 2, &x) ? 0 : (LONG)x; { int p = -1; state = !level || level(card, &p) ? -1 : p; }
        heat = !temperature || temperature(card, 0, &x) ? 0 : (LONG)x;
        power = !watts || watts(card, &x) ? 0 : (LONG)(x / 1000);
        reasons = !why || why(card, &r) ? 0 : (LONG)r;
        QueryPerformanceCounter(&b); asked_us = (LONG)((b.QuadPart - a.QuadPart) * 1000000 / f.QuadPart); asked_at = b.QuadPart; asks_since = 0;
    }
}
static void start() { static volatile LONG once; if (InterlockedExchange(&once, 1)) return; if (const HANDLE h = CreateThread(nullptr, 0, watch, nullptr, 0, nullptr)) { SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(h); } }
}
