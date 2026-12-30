// The public structures of AMD's ffx_api (v1.1.4), as far as they are used here.
#pragma once
#include <stdint.h>
namespace ffx {
struct Header { uint64_t type; Header* next; };
struct Size { uint32_t w, h; };
struct Pair { float x, y; };
struct Rect { int32_t left, top, w, h; };
struct Resource { void* native; uint32_t type, format, w, h, depth, mips, flags, usage, state; };
struct CreateUpscale { Header head; uint32_t flags; Size render, output; void* message; };
struct CreateFrameGen { Header head; uint32_t flags; Size display, render; uint32_t format; };
struct Upscale {
    Header head; void* list; Resource color, depth, motion, exposure, reactive, transparency, output;
    Pair jitter, motion_scale; Size render, upscale; bool sharpen; float sharpness, delta, pre_exposure;
    bool reset; float nearest, farthest, fov, to_meters; uint32_t flags;
};
struct Prepare {
    Header head; uint64_t frame; uint32_t flags; void* list; Size render; Pair jitter, motion_scale;
    float delta; bool reset; float nearest, farthest, fov, to_meters; Resource depth, motion;
};
struct CameraInfo { Header head; float position[3], up[3], right[3], forward[3]; };
struct Configure {
    Header head; void* swapchain; void* present_callback; void* present_user; void* generate_callback; void* generate_user;
    bool enabled, async; Resource hudless; uint32_t flags; bool only_generated; Rect rect; uint64_t frame;
};
struct RegisterUi { Header head; Resource ui; uint32_t flags; };
struct Pacing { float margin, variance; bool sleep; uint32_t spin; bool wait; }; // FfxApiSwapchainFramePacingTuning, from v1.1.3 on
struct KeyValue { Header head; uint64_t key, number; void* at; };                // of the swap chain, 0x30008; key 2: Pacing
struct Generate {
    Header head; void* list; Resource present, outputs[4]; uint32_t count; bool reset; uint32_t transfer;
    float luminance[2]; Rect rect; uint64_t frame;
};
}
