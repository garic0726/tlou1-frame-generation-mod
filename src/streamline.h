// NVIDIA's Streamline: starting it, asking what it can do here, and giving it the game's device. One Streamline does everything of NVIDIA's; the game's own
// 1.4.7 is loaded by the game but does nothing then. If ours does not start, the game has its own back, untouched: there is no mixture of the two.
#pragma once
#include "api.h"
namespace streamline {
static Api api;
static bool started, ready; // the library runs; it has the device
static const sl::ViewportHandle view(0u);

static void message(sl::LogType type, const char* text) {
    // Among its many words of information are the ones that say why there are no frames in between: "window not focused", "interpolation state changed".
    static const char* const worth[] = {"interpolation state changed", "DLSS-G disabled", "flip queue throttling", "Created swap-chain", "GSYNC FS OFF"};
    bool keep = type != sl::LogType::eInfo;
    for (const char* w : worth) keep |= strstr(text, w) != nullptr;
#ifdef TESTING
    if (getenv("SLINFO")) { static FILE* f = _wfsopen(place::own(L"logs\\streamline.txt"), L"w", _SH_DENYNO); if (f) { fputs(text, f); fflush(f); } }
#endif
    if (!keep) return;
    const char* says = strstr(text, "us]"); // what stands before it is date, thread and time
    says = says ? says + 3 : text;
    static volatile LONG lines;
    if (type != sl::LogType::eInfo ? !first(says) : InterlockedIncrement(&lines) > 400) return;
    Line l;
    l.add("\"k\":\"streamline\",\"error\":%d,\"text\":\"", type == sl::LogType::eError);
    for (int i = 0; says[i] && i < 400; i++) l.add("%c", (unsigned char)says[i] < 32 || says[i] == '"' || says[i] == '\\' ? ' ' : says[i]);
    l.add("\"");
    write(l);
}
static ability::Why meaning(sl::Result r) {
    switch (r) {
    case sl::Result::eOk: return ability::FINE;
    case sl::Result::eErrorOSDisabledHWS: return ability::SCHEDULING;
    case sl::Result::eErrorOSOutOfDate: case sl::Result::eErrorDriverOutOfDate: return ability::UPDATE;
    case sl::Result::eErrorNoSupportedAdapterFound: case sl::Result::eErrorAdapterNotSupported: case sl::Result::eErrorFeatureNotSupported: return ability::CARD;
    case sl::Result::eErrorFeatureMissing: return ability::NO_FILES;
    default: return ability::FAULT;
    }
}
static bool generates; // Streamline has its part for frame generation here, whether it is used or not
static void ask(ability::Thing t, sl::Feature f, const sl::AdapterInfo& a) {
    const sl::Result r = api.slIsFeatureSupported(f, a);
    ability::Why w = meaning(r);
#ifdef TESTING
    if (t == ability::GENERATING && GetEnvironmentVariableA("TR_OLD_CARD", nullptr, 0)) w = ability::CARD; // as with RTX 20 and 30
#endif
    ability::is(t, w, (int)r);
    if (t == ability::GENERATING) generates = r == sl::Result::eOk;
}
static bool has_nvidia() { // without a card of NVIDIA's nothing of all this is even loaded
    IDXGIFactory1* f = nullptr;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))) return false;
    bool yes = false;
    IDXGIAdapter1* a;
    for (UINT i = 0; !yes && f->EnumAdapters1(i, &a) == S_OK; i++) { DXGI_ADAPTER_DESC1 d = {}; a->GetDesc1(&d); yes = d.VendorId == 0x10de; if (yes) { char name[64] = {}; for (int k = 0; k < 63 && d.Description[k]; k++) name[k] = d.Description[k] < 128 && d.Description[k] != '"' ? (char)d.Description[k] : '?'; Line l; l.add("\"k\":\"card\",\"name\":\"%s\",\"memory_mb\":%llu", name, (unsigned long long)d.DedicatedVideoMemory >> 20); write(l); } a->Release(); }
    f->Release();
    return yes;
}
static void take_turns() { // NVIDIA's parts look their functions up in NGX: there they get ones that take turns (turns.h)
    HMODULE all[1024];
    DWORD size = 0;
    int found = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &size)) return;
    for (DWORD i = 0; i < size / sizeof(HMODULE) && i < 1024; i++) {
        char name[MAX_PATH] = {};
        K32GetModuleBaseNameA(GetCurrentProcess(), all[i], name, MAX_PATH);
        if (_strnicmp(name, "sl.", 3)) continue;
        void* old = nullptr;
        if (replace_import(all[i], "GetProcAddress", (void*)ngx::find, &old)) { if (old != (void*)ngx::find) ngx::real_find = (decltype(ngx::real_find))old; found++; }
    }
    if (!found) tell("NVIDIA's libraries could not be made to take turns");
}
static void start() { // when the game looks up the first function of its own Streamline
    static bool tried;
    if (tried || ability::why[ability::UPSCALING] == ability::VERSION) return;
    tried = true;
    if (place::there(L"off")) return ability::none(ability::TURNED_OFF);
    const guard::Stage before = guard::last_time();
    if (before == guard::START) return ability::none(ability::LAST_TIME);
    if (before == guard::GENERATE) ability::is(ability::GENERATING, ability::LAST_TIME);
    if (place::there(L"no-framegen")) ability::is(ability::GENERATING, ability::TURNED_OFF);
    if (!has_nvidia()) return ability::none(ability::CARD);
    ngx::real_find = GetProcAddress;
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\sl.interposer.dll", place::library.text);
    if (!api.load(path)) return ability::none(ability::NO_FILES, GetLastError());
    guard::enter(guard::START);
    split::wanted = true;
    const wchar_t* folders[] = {place::library.text};
    const sl::Feature want[] = {sl::kFeatureDLSS, sl::kFeatureReflex, sl::kFeaturePCL, sl::kFeatureDLSS_G};
    sl::Preferences p;
    p.logMessageCallback = message;
    p.pathsToPlugins = folders; p.numPathsToPlugins = 1;
    p.featuresToLoad = want; p.numFeaturesToLoad = 4;
    p.engineVersion = "1.0"; p.projectId = "7b0a3f0e-6e0f-4b53-9d0a-5d1f3c0f7a11";
    p.flags = sl::PreferenceFlags::eDisableCLStateTracking | sl::PreferenceFlags::eUseManualHooking | sl::PreferenceFlags::eUseFrameBasedResourceTagging;
    const sl::Result r = api.slInit(p, sl::kSDKVersion);
    if (r != sl::Result::eOk) { split::wanted = false; guard::over(); return ability::none(ability::FAULT, (int)r); }
    started = true;
    take_turns();
    swprintf_s(path, L"%s\\sl.common.dll", place::library.text);
    if (!api.presents(path)) tell("Streamline cannot be told of pictures it does not see");
    const sl::AdapterInfo any;
    ask(ability::UPSCALING, sl::kFeatureDLSS, any); ask(ability::LATENCY, sl::kFeatureReflex, any); ask(ability::GENERATING, sl::kFeatureDLSS_G, any);
}
// The device the game draws with. Streamline takes one only, and once: a second one is refused.
static void take(ID3D12Device* device) {
    static SRWLOCK once = SRWLOCK_INIT;
    if (!started || ready || !device) return;
    AcquireSRWLockExclusive(&once);
    static bool tried;
    if (!tried) {
        tried = true;
        LUID id = device->GetAdapterLuid();
        sl::AdapterInfo a;
        a.deviceLUID = (uint8_t*)&id; a.deviceLUIDSizeInBytes = sizeof id;
        if (generates) ask(ability::GENERATING, sl::kFeatureDLSS_G, a);
        const sl::Result r = api.slSetD3DDevice(device);
        if (r != sl::Result::eOk) ability::none(ability::FAULT, (int)r);
        else {
            if (!api.upscaling()) ability::is(ability::UPSCALING, ability::FAULT);
            if (!api.latency()) ability::is(ability::LATENCY, ability::FAULT);
            if ((generates && !api.generating()) || !ability::can(ability::LATENCY)) ability::is(ability::GENERATING, ability::FAULT); // it needs Reflex
            ready = true;
        }
    }
    ReleaseSRWLockExclusive(&once);
}
static void take_from(IUnknown* queue) { // of the swap chain that is being made
    ID3D12Device* d = nullptr;
    if (!started || ready || !queue || FAILED(((ID3D12CommandQueue*)queue)->GetDevice(IID_PPV_ARGS(&d)))) return;
    take(d);
    d->Release();
}
}
