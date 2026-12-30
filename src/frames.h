// What is known of each frame, under the game's own numbers: Streamline's token for it, and what the drawing threads have handed over so far.
#pragma once
// The game's render graph brings every texture that a pass reads into the state "shader read" before the pass (its flag 0xC, the table at 0x2ef8350), and what
// it writes into "unordered access". So these are the states at the upscaling, whatever other lists that are recorded at the same time say; in the captures it
// was so 23 times of 23, in the card's order. (Guessing from the newest barrier seen was wrong more often than not, NVIDIA's 1.4.7 included. NOTES)
static const D3D12_RESOURCE_STATES READABLE = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, WRITTEN = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
namespace frames {
using streamline::api; using streamline::view;
struct Frame {
    amd_frames::Camera camera = {};                          // for AMD's frame generation
    uint32_t n = ~0u; sl::FrameToken* token = nullptr;
    bool constants = false, inputs = false, wanted = false; // wanted: the game itself would make a frame in between now (not in menus, not while loading)
    ID3D12Resource* clean = nullptr; float shape = 0;        // the picture without the HUD; width by height of the part of the screen that has a picture
};
static Frame all[32];
static SRWLOCK turn = SRWLOCK_INIT;
struct Lock { Lock() { AcquireSRWLockExclusive(&turn); } ~Lock() { ReleaseSRWLockExclusive(&turn); } };
static volatile LONG missing;
static Frame* of(uint32_t n) { // call with the lock held
    if (!streamline::ready) return nullptr;
    Frame& f = all[n % 32];
    if (f.n != n) {
        f = Frame();
        if (api.slGetNewFrameToken(f.token, &n) != sl::Result::eOk || !f.token) return nullptr;
        f.n = n;
    }
    return &f;
}
static sl::FrameToken* token(uint32_t n) { Lock k; Frame* f = of(n); return f ? f->token : nullptr; }
static void mark(sl::PCLMarker m, uint32_t n) { if (ability::can(ability::LATENCY)) if (sl::FrameToken* t = token(n)) api.marker(m, *t); }
static void answer(sl::FrameToken* t) { // NVIDIA's panel has asked; the next frame that begins answers
    if (InterlockedExchange(&lag::pinged, 0) && api.marker(sl::PCLMarker::ePCLatencyPing, *t) == sl::Result::eOk) InterlockedIncrement(&lag::answers), InterlockedIncrement(&lag::answered_ever);
}
static void constants(const sl_old::Constants& c, uint32_t n) { // the camera of frame n, once a frame
    sl::Constants k;
    static_assert(sizeof k.cameraViewToClip == 64, "matrix");
    memcpy(&k.cameraViewToClip, c.view_to_clip, 64); memcpy(&k.clipToCameraView, c.clip_to_view, 64);
    memcpy(&k.clipToPrevClip, c.clip_to_prev, 64); memcpy(&k.prevClipToClip, c.prev_to_clip, 64);
    for (int i = 0; i < 4; i++) k.clipToLensClip.setRow(i, sl::float4(i == 0, i == 1, i == 2, i == 3));
    k.jitterOffset = {c.jitter[0], c.jitter[1]}; k.mvecScale = {c.motion_scale[0], c.motion_scale[1]}; k.cameraPinholeOffset = {0, 0};
    k.cameraPos = {c.position[0], c.position[1], c.position[2]}; k.cameraUp = {c.up[0], c.up[1], c.up[2]};
    k.cameraRight = {c.right[0], c.right[1], c.right[2]}; k.cameraFwd = {c.forward[0], c.forward[1], c.forward[2]};
    k.cameraNear = c.nearest; k.cameraFar = c.farthest;
    k.cameraAspectRatio = fabsf(c.view_to_clip[5] / c.view_to_clip[0]); // the game says 1; its own projection knows
    k.cameraFOV = 2 * atanf(1 / fabsf(c.view_to_clip[5])); // upwards; the game's number is sideways
    k.motionVectorsInvalidValue = c.invalid_motion;
    const auto yes = [](char x) { return x ? sl::eTrue : sl::eFalse; };
    k.depthInverted = yes(c.depth_inverted); k.cameraMotionIncluded = yes(c.camera_motion); k.motionVectors3D = yes(c.motion_3d); k.reset = yes(c.reset);
    k.motionVectorsDilated = yes(c.dilated); k.motionVectorsJittered = yes(c.jittered);
    Lock l;
    Frame* f = of(n);
    if (!f || f->constants) return;
    f->camera = {{c.jitter[0], c.jitter[1]}, {c.motion_scale[0], c.motion_scale[1]}, c.nearest, c.farthest, k.cameraFOV, c.depth_inverted != 0, c.reset != 0};
    f->constants = api.slSetConstants(k, *f->token, view) == sl::Result::eOk;
    if (ability::can(ability::LATENCY)) { api.marker(sl::PCLMarker::eSimulationEnd, *f->token); api.marker(sl::PCLMarker::eRenderSubmitStart, *f->token); }
}
// Depth and motion as the upscaling is about to read them. They are copied there and then: the game may use their memory for something else before the
// frame is presented.
static void inputs(ID3D12GraphicsCommandList* list, uint32_t n, ID3D12Resource* depth, const sl::Extent& of_depth, ID3D12Resource* motion, const sl::Extent& of_motion) {
    if (!depth || !motion) { InterlockedIncrement(&missing); return; }
    sl::Resource d(sl::ResourceType::eTex2d, depth, READABLE), m(sl::ResourceType::eTex2d, motion, READABLE);
    sl::ResourceTag tags[] = {{&d, sl::kBufferTypeDepth, sl::eOnlyValidNow, of_depth ? &of_depth : nullptr}, {&m, sl::kBufferTypeMotionVectors, sl::eOnlyValidNow, of_motion ? &of_motion : nullptr}};
    Lock l;
    if (Frame* f = of(n)) f->inputs = api.slSetTagForFrame(*f->token, view, tags, 2, list) == sl::Result::eOk;
}
static void clean(ID3D12Resource* picture, uint32_t n, bool wanted, float shape) { // the game has drawn its picture without the HUD
    Lock l;
    if (Frame* f = of(n)) f->clean = picture, f->wanted = wanted, f->shape = shape;
}
static void let_go() { // of every texture that Streamline still holds for frame generation
    Lock l;
    uint32_t newest = 0; bool any = false;
    for (const Frame& f : all) if (f.token && f.n != ~0u && (!any || (int32_t)(f.n - newest) > 0)) newest = f.n, any = true;
    for (uint32_t k = 0; any && k < 6; k++) {
        const Frame& f = all[(newest - k) % 32];
        if (f.n != newest - k || !f.token || (uint32_t)*f.token != f.n) continue;
        sl::ResourceTag none[] = {{nullptr, sl::kBufferTypeDepth, sl::eValidUntilPresent}, {nullptr, sl::kBufferTypeMotionVectors, sl::eValidUntilPresent}, {nullptr, sl::kBufferTypeHUDLessColor, sl::eValidUntilPresent}, {nullptr, sl::kBufferTypeUIAlpha, sl::eValidUntilPresent}, {nullptr, sl::kBufferTypeBackbuffer, sl::eValidUntilPresent}};
        api.slSetTagForFrame(*f.token, view, none, 5, nullptr);
    }
}
}
