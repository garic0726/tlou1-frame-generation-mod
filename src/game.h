// Where the game's program is led to ours. Small changes in memory, only in tlou-i.exe 1.1.5 and only if every byte is as expected (NOTES, "The game's own
// code"); the file on the disk stays as it is. For any other version nothing is changed, and nothing of ours runs.
#pragma once
#include "menu.h"
namespace game {
using menu::base; using menu::u;
static const DWORD VERSION = 1750854625; // the time in the program's head
template <class T> static T& at(size_t where) { return *(T*)(base + where); }

// ---- the way of a frame
static void begin_frame(int64_t n) { safely([=] { display::begins(n); }); ((void (*)(int64_t))(base + 0x1ec6720))(n); }
static void* present_frame(int64_t n) { safely([=] { display::handed(n); }); return ((void* (*)(int64_t))(base + 0x1ec5fa4))(n); } // the next thing is Present
static BOOL WINAPI time_after(LARGE_INTEGER* t) { const BOOL r = at<BOOL(WINAPI*)(LARGE_INTEGER*)>(0x291f880)(t); safely(display::presented); return r; } // the game takes the time as soon as Present has returned
// The game's picture without the HUD is ready. With AMD's frame generation at work the call goes on to the game's own function, else to us: that one would
// stop the game without AMD's.
static bool amds_at_work() { return at<void*>(0x48b7218) && at<void*>(0x48b7230) && at<bool>(0x48b7239); }
typedef u (*Configure)(u, u, u, u, float);
static u without_hud(u wanted, u picture, u async, u frame, float shape) { // shape: width by height of the part of the screen that is not black
    if (!(display::mixed && display::owner == display::AMDS) && at<int>(0x365b74c) == 1 && amds_at_work()) return ((Configure)(base + 0x10e6fe0))(wanted, picture, async, frame, shape);
    safely([=] { frames::clean((ID3D12Resource*)picture, (uint32_t)frame, (wanted & 255) != 0, shape); });
    return 0;
}

// ---- which swap chain. The game describes the one it wants as {width, height, format, kind (1 its own, 2 AMD's), HDR}, before the first one and then once a
// frame, and compares it with the one it has.
struct Wanted { int w, h, format, kind; bool hdr; };
static volatile uint64_t* picture_needed; // the game draws the picture without the HUD if this is not 0; its own condition is AMD's frame generation
static void say_needed() { *picture_needed = at<uint64_t>(0x48b7218) | (display::owner == display::NVIDIAS || (display::owner == display::AMDS && display::mixed)); }
static int kind(int upscaler, int frame_generation) { // upscaler: 0 none, 1 FSR 3, 2 DLSS, or FSR 4 on a card of AMD's, 3 without scaling
    int k = ((int (*)(int, int))(base + 0x10dc8c0))(upscaler, frame_generation);
    safely([&] {
        const bool fsr4 = upscaler == 2 && ((bool (*)())(base + 0x10e9ab0))();
        display::decide(k == 1 && upscaler == 2 && !fsr4 && frame_generation == 1 && menu::dlss_there(), upscaler == 1 || fsr4);
        if (display::mixed) k = 2; // the game makes AMD's swap chain itself, and lets it go again
        say_needed();
    });
    return k;
}
static bool same(const Wanted* now, const Wanted* wanted) {
    if (!((bool (*)(const Wanted*, const Wanted*))(base + 0x1eed22c))(now, wanted)) return false;
    display::size(wanted->w, wanted->h);
    display::hdr = wanted->hdr;
    return !display::must_change();
}
// A thread of the game's does something for each frame the card has finished, and with frame generation on it asks the swap chain how many pictures it has shown
// (0x10db090, for the counter of frames a second). The game does not wait for it before it lets the swap chain go. It notes the last frame it has done.
static void wait_for_the_counter() {
    const int64_t* frame = at<const int64_t*>(0x6439de0);
    for (int i = 0; frame && i < 50 && at<volatile int64_t>(0x5fd9ad8) < *frame - 1; i++) Sleep(1);
}
static u change(const Wanted* wanted) { // all frames are done, the card is idle
    safely(wait_for_the_counter);
    if (display::must_go()) {
        at<int>(0x48b7294) = 0; // what it has is of no kind now, so it is let go
        // The counter of frames a second remembers how many pictures the swap chain had presented, and forgets it only when the kind is another one than at its
        // last frame (0x10db1b5). A new swap chain of the same kind begins with 1 again: 1 - 2000 pictures is four thousand million without a sign, each was
        // counted, and the game stood without a picture for ten seconds (seen in it on 28 December 2026).
        at<int>(0x6905f20) = 0;
    }
    display::before_change();
    const u r = ((u (*)(const Wanted*))(base + 0x1ed9328))(wanted);
    safely(say_needed);
    return r;
}

// ---- leading it there
static char* near_pages(char* image) { // two, within reach of the program's calls: one for jumps, one for numbers
    auto* nt = (IMAGE_NT_HEADERS*)(image + ((IMAGE_DOS_HEADER*)image)->e_lfanew);
    char* after = (char*)(((size_t)image + nt->OptionalHeader.SizeOfImage + 0xffff) & ~(size_t)0xffff);
    for (size_t step = 0; step < 0x60000000; step += 0x10000)
        if (void* p = VirtualAlloc(after + step, 8192, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return (char*)p;
    return nullptr;
}
static bool poke(char* to, const void* bytes, size_t n) {
    DWORD was;
    if (!VirtualProtect(to, n, PAGE_EXECUTE_READWRITE, &was)) return false;
    memcpy(to, bytes, n);
    VirtualProtect(to, n, was, &was);
    FlushInstructionCache(GetCurrentProcess(), to, n);
    return true;
}
static DWORD version(char* image) { return ((IMAGE_NT_HEADERS*)(image + ((IMAGE_DOS_HEADER*)image)->e_lfanew))->FileHeader.TimeDateStamp; }
// Says what happened; anything but "on" means that nothing was changed.
static const char* lead(char* image) {
    auto* nt = (IMAGE_NT_HEADERS*)(image + ((IMAGE_DOS_HEADER*)image)->e_lfanew);
    if (version(image) != VERSION || nt->OptionalHeader.SizeOfImage < 0x8069650) return "another program or version";
    // Calls of the game's own functions: another function is called.
    struct Call { size_t from, to; void* ours; };
    static const Call calls[] = {
        {0x11c4435, 0x1ec6720, (void*)begin_frame}, {0x11ce130, 0x1ec6720, (void*)begin_frame}, {0x21930c8, 0x1ec5fa4, (void*)present_frame}, {0x110f904, 0x10e6fe0, (void*)without_hud},
        {0x1ee42b9, 0x10dc8c0, (void*)kind}, {0x1eeeb92, 0x10dc8c0, (void*)kind}, {0x1eeebe6, 0x1eed22c, (void*)same}, {0x1ef1f57, 0x1eed22c, (void*)same}, {0x1ef1fcf, 0x1ed9328, (void*)change},
        {0x48eb79, 0x48e750, (void*)menu::look_up}, {0x1be789b, 0x23f5638, (void*)menu::make_sources}, {0x1c7bb6f, 0x1c7a804, (void*)menu::page_of}};
    // Calls of Windows' functions: the bytes there, and the ones instead with the place of the distance to ours. The arguments stay where they are.
    struct Code { size_t where; unsigned char n, was[12], now[12], distance; void* ours; };
    static const Code codes[] = {
        {0x1ee885f, 12, {0x48, 0x8b, 0x01, 0x48, 0x83, 0x64, 0x24, 0x20, 0x00, 0xff, 0x50, 0x78}, {0x48, 0x83, 0x64, 0x24, 0x20, 0x00, 0xe8, 0, 0, 0, 0, 0x90}, 7, (void*)display::create}, // factory->CreateSwapChainForHwnd
        {0x1ee88e2, 6, {0xff, 0x90, 0xf8, 0x00, 0x00, 0x00}, {0xe8, 0, 0, 0, 0, 0x90}, 1, (void*)display::waiting_pictures},                                                           // chain->SetMaximumFrameLatency
        {0x219310a, 6, {0xff, 0x15, 0x70, 0xc7, 0x78, 0x00}, {0xe8, 0, 0, 0, 0, 0x90}, 1, (void*)time_after}};                                                                   // QueryPerformanceCounter
    // What the class of the menu's rows is asked, in the class's table.
    struct Slot { size_t where, was; void* ours; };
    static const Slot slots[] = {{0x2e83b28, 0x23fed5c, (void*)menu::value_text}, {0x2e83b38, 0x2408218, (void*)menu::selected}, {0x2e83b88, 0x23fb058, (void*)menu::usable}, {0x2e83ba8, 0x23fa68c, (void*)menu::describe},
        {0x2e83bb0, 0x23faae8, (void*)menu::reason}, {0x2e83bc0, 0x2403fdc, (void*)menu::range}, {0x2e83bc8, 0x2405944, (void*)menu::read_value}, {0x2e83bd8, 0x23f4ac4, (void*)menu::store}, {0x2e83be0, 0x2402df4, (void*)menu::differs}};
    // cmp qword ptr [AMD's frame generation], 0: the picture without the HUD is drawn if it is there. It looks at a number of ours instead.
    static const unsigned char condition[] = {0x48, 0x83, 0x3d, 0x5c, 0x96, 0x7a, 0x03, 0x00, 0x0f, 0x84};
    char* const needed = image + 0x110dbb4;
    const auto is_call = [&](const Call& c) { char* p = image + c.from; return (unsigned char)*p == 0xe8 && p + 5 + *(int*)(p + 1) == image + c.to; };
    bool as_expected = !memcmp(needed, condition, sizeof condition);
    for (const Call& c : calls) as_expected &= is_call(c);
    for (const Code& c : codes) as_expected &= !memcmp(image + c.where, c.was, c.n);
    for (const Slot& s : slots) as_expected &= *(char**)(image + s.where) == image + s.was;
    if (!as_expected) return "the code is not as expected";
    char* const pages = near_pages(image);
    if (!pages) return "no room near the program";
    int jumps = 0;
    const auto jump = [&](void* to) { // jmp [the next 8 bytes]
        char* p = pages + 16 * jumps++;
        static const unsigned char go[] = {0xff, 0x25, 0, 0, 0, 0};
        memcpy(p, go, 6); memcpy(p + 6, &to, 8);
        return p;
    };
    char *to_calls[_countof(calls)], *to_codes[_countof(codes)];
    for (int i = 0; i < _countof(calls); i++) to_calls[i] = jump(calls[i].ours);
    for (int i = 0; i < _countof(codes); i++) to_codes[i] = jump(codes[i].ours);
    DWORD was;
    if (!VirtualProtect(pages, 4096, PAGE_EXECUTE_READ, &was)) return "the new page cannot run";
    base = image;
    picture_needed = (volatile uint64_t*)(pages + 4096);
    display::own_settings = (const volatile unsigned char* const*)(image + 0x6433108);
    display::vsync = (const volatile unsigned char*)(image + 0x38dac54);
    bool all = true;
    const auto distance = [](char* to, char* next) { return (int)(to - next); };
    for (int i = 0; i < _countof(calls); i++) { char* p = image + calls[i].from; const int d = distance(to_calls[i], p + 5); all &= poke(p + 1, &d, 4); }
    for (int i = 0; i < _countof(codes); i++) {
        const Code& c = codes[i];
        unsigned char now[12];
        memcpy(now, c.now, 12);
        const int d = distance(to_codes[i], image + c.where + c.distance + 4);
        memcpy(now + c.distance, &d, 4);
        all &= poke(image + c.where, now, c.n);
    }
    for (const Slot& s : slots) all &= poke(image + s.where, &s.ours, 8);
    const int d = distance((char*)picture_needed, needed + 8);
    all &= poke(needed + 3, &d, 4);
    return all ? "on" : "only partly written";
}
}
