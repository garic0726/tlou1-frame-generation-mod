// The game speaks to Streamline 1.4.7. Here its calls are put into the words of 2.x. Same names and numbers of the game's side as in layouts.h; checked bit
// for bit by playing recordings of the game (tools/compare_dlss.py).
#pragma once
namespace upscale {
using streamline::api; using streamline::view; using namespace ability;
typedef uint64_t u;
typedef u (*Any)(u, u, u, u, u, u, u, u); // eight whole-number arguments: more than any of these functions has
#define ARGS u a, u b, u c, u d, u e, u f, u g, u h
struct Texture { ID3D12Resource* r = nullptr; sl::Extent part; };
static Texture textures[64];        // by Streamline's number for the kind
static sl::DLSSOptions options;
static bool options_new;
static sl::DLSSMode asked_mode;     // as the game says; it has no word for DLAA
struct OldSettings { uint32_t mode, w, h; float sharpness, pre_exposure, exposure_scale; char hdr, invert_x, invert_y; };
struct OldOptimal { uint32_t w, h; float sharpness; struct More { uint32_t least_w, least_h, most_w, most_h; uint64_t memory; void* ext; }* more; };
#ifdef TESTING
static bool no_restore;
#endif

static ID3D12Device* made; // the game's last; it keeps it alive
static bool device_there() { if (!streamline::ready && made) streamline::take(made); return streamline::ready && can(UPSCALING); } // normally the swap chain has brought it long ago
static bool settings(const OldSettings& o, sl::DLSSOptions& n) {
    if (o.mode > 5) return false; // off, performance, balanced, quality, ultra performance, ultra quality: the same numbers
    n = sl::DLSSOptions();
    n.mode = (sl::DLSSMode)o.mode;
    n.outputWidth = o.w; n.outputHeight = o.h;
    n.preExposure = o.pre_exposure; n.exposureScale = o.exposure_scale;
#pragma warning(suppress : 4996)
    n.sharpness = o.sharpness;
    n.colorBuffersHDR = (sl::Boolean)o.hdr;
    n.indicatorInvertAxisX = (sl::Boolean)o.invert_x; n.indicatorInvertAxisY = (sl::Boolean)o.invert_y;
#ifdef TESTING
    char t[4]; if (GetEnvironmentVariableA("TR_PRESET", t, 4)) n.performancePreset = n.balancedPreset = n.qualityPreset = (sl::DLSSPreset)atoi(t);
#endif
    return true;
}
static u init(ARGS) {
#ifdef TESTING
    rec::on_init((void*)a);
#endif
    return streamline::started;
}
static u shutdown(ARGS) { return 1; } // the program ends right after; see on_exit_process
static u supported(ARGS) { // (feature, places of the usable cards: the game never wants to know)
    // Asked twice: after the start, and again as soon as the game has made its device. Then there is a true answer: for this card, not for any.
    if (made) device_there();
    if ((uint32_t)a || !can(UPSCALING)) return 0;
    if (b) *(uint32_t*)b = ~0u;
    return 1;
}
static u enabled(ARGS) { return !(uint32_t)a && can(UPSCALING); }
static u allocate(ARGS) { return !(uint32_t)b && streamline::ready; }
static u release(ARGS) { split::Upscaling about; display::dlss_there = false; return !(uint32_t)a && device_there() && api.slFreeResources(sl::kFeatureDLSS, view) == sl::Result::eOk; }
static u feature(ARGS) { // (feature, settings, frame, id)
#ifdef TESTING
    rec::on_feature((uint32_t)a, (void*)b, (uint32_t)d);
#endif
    if ((uint32_t)a || !b || !settings(*(OldSettings*)b, options)) return 0;
    asked_mode = options.mode;
    options_new = true;
    return 1;
}
// How large to draw for a quality. The game ends itself if this fails ("Tuaa::GetResolutionForQuality"), so it never does: if NVIDIA does not answer, its own
// published ratios do.
static u optimal(ARGS) { // (feature, settings, answer)
    if ((uint32_t)a || !b || !c) return 0;
    const OldSettings& asked = *(OldSettings*)b;
    OldOptimal& t = *(OldOptimal*)c;
    static const float ratios[] = {1, .5f, .58f, 1 / 1.5f, 1 / 3.f, .77f};
    split::Upscaling about;
    sl::DLSSOptions o;
    sl::DLSSOptimalSettings s;
    if (!(device_there() && settings(asked, o) && api.optimalSettings(o, s) == sl::Result::eOk && s.optimalRenderWidth && s.optimalRenderHeight)) {
        if (first("optimal size")) tell("NVIDIA does not say how large to draw", asked.mode);
        const float r = ratios[min(asked.mode, 5u)];
        s.optimalRenderWidth = s.renderWidthMin = s.renderWidthMax = max(1u, (uint32_t)(asked.w * r)); s.optimalRenderHeight = s.renderHeightMin = s.renderHeightMax = max(1u, (uint32_t)(asked.h * r));
    }
    t.w = s.optimalRenderWidth; t.h = s.optimalRenderHeight; t.sharpness = s.optimalSharpness;
    if (t.more) { t.more->least_w = s.renderWidthMin; t.more->least_h = s.renderHeightMin; t.more->most_w = s.renderWidthMax; t.more->most_h = s.renderHeightMax; }
    return 1;
}
static u set_constants(ARGS) { // (constants, frame, id)
    if (!device_there()) return 0;
    const void* given = (void*)a;
#ifdef TESTING
    given = rec::on_constants(given, (uint32_t)b);
#endif
    frames::constants(*(const sl_old::Constants*)given, (uint32_t)b);
    return 1;
}
static u tag(ARGS) { // (texture, kind, id, part); the kinds have the same numbers
    const uint32_t kind = (uint32_t)b;
    if (kind >= 64) return 0;
#ifdef TESTING
    rec::on_tag((void*)a, kind, (uint32_t)c, (void*)d);
#endif
    Texture t;
    if (a) t.r = (ID3D12Resource*)((sl_old::Resource*)a)->native;
    if (d) { const auto& x = *(sl_old::Extent*)d; t.part = sl::Extent{x.top, x.left, x.w, x.h}; }
    textures[kind] = t;
    return 1;
}
static void choose_mode() { // the picture goes in as large as it comes out: DLAA
    const sl::Extent &in = textures[sl::kBufferTypeScalingInputColor].part, &out = textures[sl::kBufferTypeScalingOutputColor].part;
    const bool full = in && in.width == out.width && in.height == out.height && asked_mode != sl::DLSSMode::eOff;
    const sl::DLSSMode mode = full ? sl::DLSSMode::eDLAA : asked_mode;
    if (options.mode != mode) { options.mode = mode; options_new = true; }
    static int was;
    if (was != (int)full) { was = full; tell("DLAA, and what the game called it", full, (int)asked_mode); }
}
static void choose_model() { // the menu's, for every quality
    sl::DLSSPreset p = choices::model_used == 1 ? sl::DLSSPreset::ePresetK : choices::model_used == 2 ? sl::DLSSPreset::ePresetM : sl::DLSSPreset::eDefault;
#ifdef TESTING
    if (GetEnvironmentVariableA("TR_PRESET", nullptr, 0)) p = options.qualityPreset;
#endif
    if (options.qualityPreset == p && options.dlaaPreset == p) return;
    options.dlaaPreset = options.qualityPreset = options.balancedPreset = options.performancePreset = options.ultraPerformancePreset = p;
    options_new = true;
}
static u evaluate(ARGS) { // (list, feature, frame, id)
    if ((uint32_t)b || !device_there()) return 0;
    auto* list = (ID3D12GraphicsCommandList*)a;
    const uint32_t n = (uint32_t)c;
    done::dlss_at = GetTickCount64();
    if (display::owner == display::NVIDIAS) frames::inputs(list, n, textures[sl::kBufferTypeDepth].r, textures[sl::kBufferTypeDepth].part, textures[sl::kBufferTypeMotionVectors].r, textures[sl::kBufferTypeMotionVectors].part);
#ifdef TESTING
    if (getenv("TR_SKIP")) return 1;
    rec::before(list, n, 0, (uint32_t)d);
    struct After { ID3D12GraphicsCommandList* l; ~After() { rec::after(l, true); } } after{list};
#endif
    split::Upscaling about;
    choose_mode();
    choose_model();
    if (options_new) { if (api.dlssOptions(view, options) != sl::Result::eOk) return 0; options_new = false; }
    sl::FrameToken* token = frames::token(n);
    if (!token) return 0;
    static thread_local sl::Resource resources[16];
    static thread_local sl::ResourceTag tags[16];
    const sl::BaseStructure* given[17] = {&view};
    int count = 0;
    for (int kind = 0; kind < 64 && count < 16; kind++) {
        const Texture& t = textures[kind];
        if (!t.r) continue;
        resources[count] = sl::Resource(sl::ResourceType::eTex2d, t.r, kind == sl::kBufferTypeScalingOutputColor ? WRITTEN : READABLE); // frames.h says why
        tags[count] = sl::ResourceTag(&resources[count], (sl::BufferType)kind, sl::eValidUntilEvaluate, t.part ? &t.part : nullptr);
        given[count + 1] = &tags[count];
        count++;
    }
    static thread_local keep::State before;
    const bool kept = keep::save(list, before);
    const sl::Result r = api.slEvaluateFeature(sl::kFeatureDLSS, *token, given, count + 1, list);
#ifdef TESTING
    if (getenv("TR_DISTURB")) list->ClearState(nullptr); // as thorough a mess as there can be
    if (no_restore) return r == sl::Result::eOk;
#endif
    if (display::owner == display::AMDS && display::mixed) safely([=] { display::amd_prepares(list, n, textures[sl::kBufferTypeDepth].r, textures[sl::kBufferTypeMotionVectors].r, textures[sl::kBufferTypeDepth].part); }); // it disturbs the list too
    if (kept) keep::restore(list, before);
    display::dlss_there = true;
    if (r != sl::Result::eOk && first(r == sl::Result::eWarnOutOfVRAM ? "no memory left" : "upscaling refused")) tell(r == sl::Result::eWarnOutOfVRAM ? "video memory is used up" : "upscaling refused", (int)r);
    return r == sl::Result::eOk || r == sl::Result::eWarnOutOfVRAM; // that is a warning: the picture is there
}
static const struct { const char* name; Any ours; } words[] = {
    {"slInit", init}, {"slShutdown", shutdown}, {"slIsFeatureSupported", supported}, {"slIsFeatureEnabled", enabled}, {"slSetFeatureEnabled", enabled}, {"slAllocateResources", allocate},
    {"slFreeResources", release}, {"slSetFeatureConstants", feature}, {"slGetFeatureSettings", optimal}, {"slSetConstants", set_constants}, {"slSetTag", tag}, {"slEvaluateFeature", evaluate}};
static Any word(const char* name) { for (auto& w : words) if (!strcmp(w.name, name)) return w.ours; return nullptr; }

// Decided once, when the game looks up its first function: ours if Streamline 2.x runs, else the game's own 1.4.7 with everything as it was.
static bool ours() {
    static bool asked;
    if (!asked) { asked = true; safely(streamline::start); choices::remember_model(); tell("Streamline 2 for everything", streamline::started); }
    return streamline::started;
}
static HRESULT WINAPI make_device(IUnknown* adapter, D3D_FEATURE_LEVEL level, REFIID id, void** out) {
    const HRESULT hr = D3D12CreateDevice(adapter, level, id, out);
    if (hr == S_OK && out && *out) safely([=] {
        ID3D12Device* device = nullptr;
        if (SUCCEEDED(((IUnknown*)*out)->QueryInterface(IID_PPV_ARGS(&device)))) { if (!keep::watch(device)) tell("the command lists cannot be watched"); made = device; device->Release(); }
    });
    return hr;
}
// The game takes its device and factory from the old Streamline, which would wrap them. With ours it gets plain ones.
static FARPROC plain(const char* name, FARPROC p, decltype(&GetProcAddress) lookup) {
    if (!strcmp(name, "D3D12CreateDevice")) return (FARPROC)make_device;
    if (!strncmp(name, "CreateDXGIFactory", 17)) if (FARPROC own = lookup(GetModuleHandleW(L"dxgi.dll"), name)) return own;
    return p;
}
}
