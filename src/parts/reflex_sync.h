// While NVIDIA's frame generation is at work the driver counts more than one picture for each frame, and spaces them. When its swap chain has gone nobody takes that back:
// Reflex' limit then holds a game at half the rate or less (test "syncswitch"). over() takes it back.
// The same function would tell the driver the time between two pictures and how long they queue. It keeps to what it is told to a hundredth of a millisecond, one frame later,
// and knows nothing better by itself; Reflex' own limit does just the same (NOTES), and that one NVIDIA describes for everybody. So no more than this is used here.
#pragma once
#include <windows.h>
#include <unknwn.h>
#include <stdint.h>
namespace reflex_sync {
struct Sync { uint32_t version, what, vblank; int32_t in_queue; uint32_t in_queue_wanted; uint8_t multiple, most, none[2]; uint32_t rate; uint8_t rest[20]; }; // NV_SET_REFLEX_SYNC_PARAMS_V1
static_assert(sizeof(Sync) == 48, "NVIDIA's structure");
static int over(IUnknown* device) { // 0: taken
    HMODULE m = GetModuleHandleW(L"nvapi64.dll");
    if (!m) m = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto find = m ? (void*(__cdecl*)(uint32_t))GetProcAddress(m, "nvapi_QueryInterface") : nullptr;
    const auto set = find ? (int(__cdecl*)(IUnknown*, Sync*))find(0xb9f6faff) : nullptr;
    if (!set || !device) return -1;
    Sync s = {};
    s.version = sizeof s | 1 << 16; s.what = 2; s.multiple = 1; // off, one picture for each frame
    return set(device, &s);
}
}
