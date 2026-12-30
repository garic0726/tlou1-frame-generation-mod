// AMD's frame generation for a picture that somebody else has upscaled (DLSS here). For cards that cannot make frames with DLSS: RTX 20 and 30.
// Stands alone: it knows neither the game nor NVIDIA, only AMD's library and Direct3D 12. Whoever uses it has AMD's swap chain already and
//   1. calls prepare() once a frame, on the list that upscales, where depth and motion can be read (it disturbs what is set on the list),
//   2. calls show() with the picture without the HUD right before it presents that frame, on the same thread; the next frame may be prepared already,
//   3. calls close() when the card is idle, before the swap chain goes or gets another size. The next prepare() opens it again.
#pragma once
#include <windows.h>
#include <string.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "ffx.h"
namespace amd_frames {
struct Library { // of AMD's: ffx_api
    uint32_t (*create)(void**, ffx::Header*, const void*); uint32_t (*destroy)(void**, const void*); uint32_t (*configure)(void**, const ffx::Header*); uint32_t (*dispatch)(void**, const ffx::Header*);
};
struct Camera { // of a frame. Motion: from where a point is to where it was; times motion_scale it is in widths and heights of the picture
    ffx::Pair jitter, motion_scale; float nearest, farthest, fov_up; bool depth_inverted, reset;
};
static Library library;
static void* context; static void* chain;                 // of the frames made in between; AMD's swap chain
static uint64_t prepared = ~0ull; static uint64_t ready[8]; // the last frame prepared; the last eight, each plus one, in the place of its number
static LONGLONG last_at; static ffx::Size drawn;
static uint32_t trouble;                                  // AMD's last refusal
static bool beside = true;                                // the picture in between is made while the card draws the next frame already; else before that
static bool refused;                                      // it could not be opened: not tried again before the next close()
static uint32_t format(DXGI_FORMAT f) { // in AMD's words; 0 unknown
    switch (f) {
    case DXGI_FORMAT_R16G16B16A16_TYPELESS: case DXGI_FORMAT_R16G16B16A16_FLOAT: return 4;
    case DXGI_FORMAT_R32G32_FLOAT: return 6;
    case DXGI_FORMAT_R8G8B8A8_UNORM: return 10;
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return 12;
    case DXGI_FORMAT_B8G8R8A8_UNORM: return 14;
    case DXGI_FORMAT_R11G11B10_FLOAT: return 16;
    case DXGI_FORMAT_R10G10B10A2_TYPELESS: case DXGI_FORMAT_R10G10B10A2_UNORM: return 17;
    case DXGI_FORMAT_R16G16_TYPELESS: case DXGI_FORMAT_R16G16_FLOAT: return 18;
    case DXGI_FORMAT_R16_TYPELESS: case DXGI_FORMAT_R16_UNORM: case DXGI_FORMAT_D16_UNORM: return 23;
    case DXGI_FORMAT_R32_TYPELESS: case DXGI_FORMAT_R32_FLOAT: case DXGI_FORMAT_D32_FLOAT: case DXGI_FORMAT_R32G8X24_TYPELESS: case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: case DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS: return 28;
    default: return 0;
    }
}
static ffx::Resource texture(ID3D12Resource* r) { // it can be read by any shader
    ffx::Resource x = {};
    x.state = 4;
    if (!r) return x;
    const D3D12_RESOURCE_DESC d = r->GetDesc();
    x.native = r; x.type = 2; x.format = format(d.Format); x.w = (uint32_t)d.Width; x.h = d.Height; x.depth = x.mips = 1;
    const bool stencil = d.Format == DXGI_FORMAT_D32_FLOAT_S8X24_UINT || d.Format == DXGI_FORMAT_R32G8X24_TYPELESS;
    x.usage = (d.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL ? stencil ? 4 | 32 : 4 : 0) | (d.Flags & D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS ? 2 : 0); // without 32 for a depth with a stencil the card is lost
    return x;
}
// AMD's object is not made for two threads. While one thread presents a frame, and AMD makes the picture in between there, the other may already prepare the next:
// they take turns.
static SRWLOCK turn = SRWLOCK_INIT;
struct Turn { Turn() { AcquireSRWLockExclusive(&turn); } ~Turn() { ReleaseSRWLockExclusive(&turn); } };
static uint32_t generate(const void* d, void*) { Turn t; return context ? library.dispatch(&context, (const ffx::Header*)d) : 1; } // AMD's swap chain asks for a frame in between
static bool there() { return context != nullptr; }
static bool open(ID3D12Device* device, void* swap_chain, const Camera& c, bool hdr) {
    if (context) return true;
    if (refused || !library.create || !device || !swap_chain) return false;
    DXGI_SWAP_CHAIN_DESC1 is = {};
    refused = true;
    if (FAILED(((IDXGISwapChain4*)swap_chain)->GetDesc1(&is)) || !format(is.Format)) return false;
    struct { uint64_t type; void* next; ID3D12Device* device; } backend = {2, nullptr, device};
    ffx::CreateFrameGen g = {};
    g.head = {0x20001, (ffx::Header*)&backend};
    g.flags = 1 | (c.depth_inverted ? 8 : 0) | (hdr ? 32 : 0); // 1: beside the drawing, as the game does
    g.display = g.render = {is.Width, is.Height};              // drawn as large as shown at most: another quality needs nothing new
    g.format = format(is.Format);
    trouble = library.create(&context, &g.head, nullptr);
    if (trouble) { context = nullptr; return false; }
    chain = swap_chain; memset(ready, 0, sizeof ready); prepared = ~0ull; last_at = 0; refused = false;
    return true;
}
static bool prepare(ID3D12GraphicsCommandList* list, uint64_t frame, ID3D12Resource* depth, ID3D12Resource* motion, ffx::Size size, const Camera& c) {
    if (!context || !depth || !motion || !size.w || !size.h) return false;
    LARGE_INTEGER now, second;
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&second);
    ffx::Prepare p = {};
    p.head.type = 0x20004; p.frame = frame; p.list = list; p.render = drawn = size;
    p.jitter = c.jitter; p.motion_scale = {c.motion_scale.x * size.w, c.motion_scale.y * size.h}; // AMD wants points
    p.delta = last_at ? (float)((now.QuadPart - last_at) * 1000. / second.QuadPart) : 16.7f;
    p.reset = c.reset || prepared + 1 != frame;
    p.nearest = c.nearest; p.farthest = c.farthest; p.fov = c.fov_up; // meters per unit: 0, as the game itself says to FSR
    p.depth = texture(depth); p.motion = texture(motion);
    last_at = now.QuadPart;
    { Turn t; trouble = library.dispatch(&context, &p.head); }
    if (trouble) return false;
    prepared = frame; ready[frame % 8] = frame + 1;
    return true;
}
static bool show(uint64_t frame, ID3D12Resource* clean, ffx::Rect part, bool wanted) { // wanted: with one in between. -> whether there will be one
    if (!context) return false;
    ffx::Configure c = {};
    const bool on = wanted && clean && ready[frame % 8] == frame + 1;
    c.head.type = 0x20002; c.swapchain = chain; c.generate_callback = on ? (void*)generate : nullptr;
    c.enabled = on; c.async = on && beside; c.hudless = texture(on ? clean : nullptr); c.rect = part; c.frame = frame;
    { Turn t; trouble = library.configure(&context, &c.head); }
    return on && !trouble;
}
static void close(void** swap_chains_context) { // the card is idle
    refused = false;
    if (!context) return;
    show(prepared + 1, nullptr, {}, false);
    if (swap_chains_context && *swap_chains_context) { ffx::Header wait = {0x30007, nullptr}; library.dispatch(swap_chains_context, &wait); } // until AMD's thread has presented all it has
    Turn t;
    library.destroy(&context, nullptr);
    context = nullptr; chain = nullptr; prepared = ~0ull;
}
}
