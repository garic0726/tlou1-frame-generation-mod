// DLSS Frame Generation for The Last of Us Part I.
// This library takes the place of amd_fidelityfx_dx12.dll, which the game loads when it starts; AMD's own lies beside it under another name and does all of
// AMD's work. From here the rest begins. What is where:
//   place, log, ability, guard   where our files lie; the record; what this computer can do and why not; a start that did not get far
//   streamline (api), turns, split   NVIDIA's library: starting it, and keeping its threads apart
//   parts/       what knows neither the game nor the rest of this module, for use elsewhere too: AMD's frame generation after any upscaling, when a frame should begin
//   frames, hud, display (relay)   what is known of each frame; the HUD's opacity; who shows the pictures, presenting, Reflex, the swap chain
//   upscale, keep   the game's words for the old Streamline put into the new one's; the command list as it was before
//   choices, menu, texts   the game's settings menu
//   game   where the game's program is led to all this
//   measure   frames and latency for the record
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <math.h>
#include <psapi.h>
#include <share.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include "layouts.h"
#include "place.h"
#include "log.h"
#include "ability.h"
#include "guard.h"

static bool replace(void** slot, void* with, void** old) { // one entry of a table
    DWORD was;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &was)) return false;
    *old = *slot;
    MemoryBarrier();
    InterlockedExchangePointer(slot, with);
    VirtualProtect(slot, sizeof *slot, was, &was);
    return true;
}
static bool replace_import(HMODULE module, const char* name, void* with, void** old) { // a function that a program or library has from another one
    char* base = (char*)module;
    auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); d->Name; d++) {
        if (!d->OriginalFirstThunk) continue;
        auto* names = (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk);
        auto* slots = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++)
            if (!IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) && !strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name, name)) return replace((void**)&slots->u1.Function, with, old);
    }
    return false;
}

#include "turns.h"
#include "parts/pace.h"
#include "parts/reflex_link.h"
#include "parts/reflex_sync.h"
#include "parts/amd_frames.h"
#include "streamline.h"
#include "measure.h"
#include "frames.h"
#include "hud.h"
#include "choices.h"
#include "keep.h"
#include "parts/card_state.h"
#include "display.h"
#ifdef TESTING
#include "record.h"
#endif
#include "upscale.h"
#include "texts.h"
#include "game.h"

// ---- AMD's library: every call goes on to it. Seen on the way: its swap chain (display.h), and that its upscaling and its frame generation are at work.
extern "C" {
uint32_t ffxCreateContext(void**, ffx::Header*, const void*);
uint32_t ffxDispatch(void**, const ffx::Header*);
uint32_t ffxConfigure(void**, const ffx::Header*);
uint32_t ffxDestroyContext(void**, const void*);
}
static void note(const char* what, uint64_t type, uint32_t result) {
    Line l;
    l.add("\"k\":\"amd\",\"what\":\"%s\",\"type\":\"%llx\",\"result\":%u", what, type, result);
    if (first(l.text)) write(l);
}
extern "C" uint32_t our_CreateContext(void** c, ffx::Header* d, const void* m) {
    const bool swap_chain = d && d->type == 0x30006;
    void* copy[8]; // { type, next, chain, window, desc, full screen, factory, queue }
    ffx::Header* give = d;
    if (swap_chain) safely([&] { memcpy(copy, d, sizeof copy); copy[6] = display::factory_for_amd((IDXGIFactory*)copy[6]); give = (ffx::Header*)copy; });
    const uint32_t r = ffxCreateContext(c, give, m);
    note("create", d ? d->type : 0, r);
    if (swap_chain && !r) safely([=] { display::amd_has_it(((ID3D12CommandQueue**)d)[7], *((IDXGISwapChain4***)d)[2], c); });
    return r;
}
extern "C" uint32_t our_Dispatch(void** c, const ffx::Header* d) {
    const uint64_t type = d ? d->type : 0;
    if (type == 0x10001) done::fsr_at = GetTickCount64();
    if (type == 0x20003) done::fsr_made_at = GetTickCount64();
    const uint32_t r = ffxDispatch(c, d);
    if (!r && type == 0x20003) relay::one_more();
    if (r) note("refused", type, r);
    return r;
}

// ---- the game looks up the functions of its Streamline by name: it gets ours, if ours runs (upscale.h)
static decltype(&GetProcAddress) real_lookup;
static FARPROC WINAPI on_lookup(HMODULE module, LPCSTR name) {
    FARPROC p = real_lookup(module, name);
    if (!p || (size_t)name < 65536 || !((name[0] == 's' && name[1] == 'l') || !strcmp(name, "D3D12CreateDevice") || !strncmp(name, "CreateDXGIFactory", 17))) return p;
    const DWORD error = GetLastError();
    char path[MAX_PATH] = {};
    GetModuleFileNameA(module, path, MAX_PATH - 1);
    const char* file = strrchr(path, '\\');
    if (!_stricmp(file ? file + 1 : path, "sl.interposer.dll")) {
        if (upscale::ours()) {
            if (name[0] != 's') p = upscale::plain(name, p, real_lookup);
            else if (upscale::Any w = upscale::word(name)) p = (FARPROC)w;
        }
#ifdef TESTING
        else p = rec::original(name, p);
#endif
    }
    SetLastError(error);
    return p;
}
// The game ends its program while frames are still being made. Then Windows stops all threads and lets every library clean up, and NVIDIA's hangs or
// crashes in that. The game's own clean-up (its saves too) is over when it calls this, so end here and now.
static decltype(&ExitProcess) real_exit;
static void WINAPI on_exit_process(UINT code) {
    guard::over();
    if (streamline::started) { tell("the game ends", code); TerminateProcess(GetCurrentProcess(), code); }
    real_exit(code);
}
// Writes the first errors of the program down, where they happen and who called, and lets them go on.
static LONG CALLBACK on_error(EXCEPTION_POINTERS* e) {
    const DWORD code = e->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_STACK_OVERFLOW && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_BREAKPOINT && code != 0xc0000374 && code != 0xc0000409 && code != EXCEPTION_INT_DIVIDE_BY_ZERO) return EXCEPTION_CONTINUE_SEARCH;
    static volatile LONG times, busy;
    if (times >= 12 || InterlockedExchange(&busy, 1)) return EXCEPTION_CONTINUE_SEARCH;
    InterlockedIncrement(&times);
    static Line l; // not on a stack that may be full
    l.n = 0;
    const auto info = [&](DWORD i) { return e->ExceptionRecord->NumberParameters > i ? (unsigned long long)e->ExceptionRecord->ExceptionInformation[i] : 0; };
    l.add("\"k\":\"error\",\"code\":\"%lx\",\"ngx_busy\":%d,\"info\":\"%llx %llx\",\"at\":[", code, ngx::turn.OwningThread != nullptr, info(0), info(1));
    static void* at[24];
    at[0] = e->ExceptionRecord->ExceptionAddress;
    const USHORT n = code == EXCEPTION_STACK_OVERFLOW ? 0 : RtlCaptureStackBackTrace(0, 23, at + 1, nullptr);
    for (int i = 0; i <= n; i++) {
        HMODULE m = nullptr;
        static char path[MAX_PATH];
        path[0] = 0;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at[i], &m)) GetModuleFileNameA(m, path, MAX_PATH - 1);
        const char* f = strrchr(path, '\\');
        l.add("%s\"%s+%llx\"", i ? "," : "", f ? f + 1 : "?", (unsigned long long)at[i] - (unsigned long long)m);
    }
    l.add("]");
    write(l);
    busy = 0;
    return EXCEPTION_CONTINUE_SEARCH;
}
// Another version of the game: it runs as if nothing of ours were there, and its player should know why there is no DLSS frame generation. Said once for each.
static DWORD WINAPI another_version(void* time) {
    char now[16], told[16];
    sprintf_s(now, "%lu", (DWORD)(size_t)time);
    place::word(L"told.txt", told, sizeof told);
    if (!strcmp(now, told)) return 0;
    place::keep(L"told.txt", now);
    const LANGID l = GetUserDefaultUILanguage();
    const bool chinese = PRIMARYLANGID(l) == LANG_CHINESE, simple = SUBLANGID(l) == SUBLANG_CHINESE_SIMPLIFIED || SUBLANGID(l) == SUBLANG_CHINESE_SINGAPORE;
    MessageBoxW(nullptr,
        !chinese ? L"The add-on for DLSS Frame Generation knows version 1.1.5 of the game only, and this is another one. It has turned itself off: the game runs as it does without the add-on.\n\nThis message appears once for each version."
        : simple ? L"DLSS 帧生成附加程序只认得 1.1.5 版的游戏，而这是另一个版本，所以它已自行停用：游戏会像没有安装附加程序时一样运行。\n\n每个版本只会提示一次。"
                 : L"DLSS 影格生成附加程式只認得 1.1.5 版的遊戲，而這是另一個版本，所以它已自行停用：遊戲會像沒有安裝附加程式時一樣執行。\n\n每個版本只會提示一次。",
        L"The Last of Us Part I - DLSS Frame Generation", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
    return 0;
}
static DWORD WINAPI every_ten_seconds(void*) { say::tidy(); for (;;) { Sleep(10000); safely(display::report); } }
static void run(LPTHREAD_START_ROUTINE f, void* with = nullptr) { if (const HANDLE h = CreateThread(nullptr, 0, f, with, 0, nullptr)) CloseHandle(h); }
BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    InitializeCriticalSection(&ngx::turn);
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    lag::tick = 1000. / f.QuadPart;
    place::find(self);
    amd_frames::library = {our_CreateContext, ffxDestroyContext, ffxConfigure, our_Dispatch};
    say::open();
    AddVectoredExceptionHandler(0, on_error);
    char* const program = (char*)GetModuleHandleW(nullptr);
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH - 1);
    const char *slash = strrchr(exe, '\\'), *file = slash ? slash + 1 : exe, *led = game::lead(program);
    const bool known = !strcmp(led, "on"), looking = replace_import((HMODULE)program, "GetProcAddress", (void*)on_lookup, (void**)&real_lookup), leaving = replace_import((HMODULE)program, "ExitProcess", (void*)on_exit_process, (void**)&real_exit);
    Line l;
    l.add("\"k\":\"start\",\"build\":\"%s\",\"exe\":\"%s\",\"version\":%lu,\"led\":\"%s\",\"lookups\":%d,\"exit\":%d", BUILD, file, game::version(program), led, looking, leaving);
    write(l);
#ifdef TESTING
    ngx::look = rec::look;
    run(rec::key);
#else
    if (!known) { ability::none(ability::VERSION); if (!_strnicmp(file, "tlou-i", 6)) run(another_version, (void*)(size_t)game::version(program)); }
#endif
    run(every_ten_seconds);
    return TRUE;
}
#ifdef TESTING
#include "doors.h"
#endif
