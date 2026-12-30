// AMD shows its pictures from a thread of its own. To be there it gets a shell around the factory, which gives it a shell around the swap chain. Nothing of Windows' own tables
// is changed: a hook in the table of Present ran in circles with Steam's overlay once (NOTES). Steam sees the real object as ever. Two things are done there:
// - NVIDIA's panel matches the marks of a frame with the pictures by the thread that presents them. So each picture is marked again ("out of band"), or the panel shows nothing
//   (seen with tests/panel_client.cpp).
// - Each picture is shown when it is its turn (parts/pace.h). AMD's own pacing is turned down by its setting for that, because the game waits for it whatever comes. With the same
//   setting its threads sleep while they wait; as delivered they keep one and a half processors busy with nothing.
#pragma once
namespace relay {
static void (*tell)(bool start, uint32_t frame);
static uint32_t (*tune)(const ffx::Pacing&); // AMD's setting; 0: taken
// The frames given to AMD and not yet shown: each comes out as the picture made in between, if one was made, and then itself. Nothing says which picture it is that AMD shows, they are
// counted. So the line begins with the swap chain, when AMD has none, and is not emptied while it may have some: then its last picture was taken for the frame after, that one's for the next,
// and so on for good; none was known, nobody held the game back or spaced the pictures (30 December 2026: the test had it emptied in the middle, one time of many). Should the count be lost
// some other way, it is found again: when the game's own thread presents, for then AMD has shown all it had; and when a picture is ordered for a frame that has gone from the line already.
struct Given { uint32_t frame; int pictures; };
static Given line[16]; static int first_, count_; static uint32_t newest; static bool any; static SRWLOCK turn = SRWLOCK_INIT;
static volatile DWORD games; // the game's presenting thread
static pace::Beat beat; static volatile bool ours; // of AMD's thread alone. ours: AMD's pacing is turned down, the beat is ours
struct Hold { Hold() { AcquireSRWLockExclusive(&turn); } ~Hold() { ReleaseSRWLockExclusive(&turn); } };
static void anew() { beat.anew(); ours = false; if (!pace::news) pace::news = CreateEventW(nullptr, FALSE, FALSE, nullptr); }
static void empty() { { Hold h; first_ = count_ = 0; any = false; } anew(); } // a new swap chain
static void none_left() { Hold h; first_ = count_ = 0; }
static void given(uint32_t frame) { Hold h; games = GetCurrentThreadId(); newest = frame; any = true; if (count_ == 4) { first_ = (first_ + 1) % 16; count_--; } line[(first_ + count_++) % 16] = {frame, 1}; } // AMD keeps fewer: then we have lost the thread
static void one_more() { Hold h; if (!count_ && any) line[first_] = {newest, 1}, count_ = 1; if (count_) line[(first_ + count_ - 1) % 16].pictures = 2; } // one is being made for the last
static bool next(uint32_t& frame, bool& between) { Hold h; if (!count_) return false; Given& g = line[first_]; frame = g.frame; between = g.pictures == 2; if (!--g.pictures) { first_ = (first_ + 1) % 16; count_--; } return true; }

// AMD waits from one picture to the next for half its mean of the last ten times between two frames, less the margin it is told; not at all before there are ten, or after a time
// of more than 100 ms. It is told the margin that leaves 4 ms, or less if the pictures come fast: that never holds anybody back. Nothing at all would do too, but AMD's other
// thread waits asleep for the card only if the next picture is not due for 2 ms. Its mean is the same as the beat's.
static void turn_down() {
    ffx::Pacing p = {};
    p.margin = beat.n > 10 ? (float)max(0., beat.mean() / 2 - min(4., beat.half * .8)) : 1000.f; // one frame later than AMD has its ten
    p.sleep = p.wait = true; p.spin = 2;
    ours = tune && !tune(p);
}
#ifdef TESTING
static struct { uint32_t n; double ready, between, real; } went[64];
#endif
static void its_turn(uint32_t frame, bool between) { // right before AMD shows this picture
    const double now = pace::now();
    if (between) {
        pace::ready(frame, now); beat.ready(now);
        turn_down();
        if (ours) pace::until([=] { return beat.between(frame, now); }, pace::news);
        beat.between_at = pace::now();
    } else {
        if (ours) pace::until(beat.real());
        beat.real_at = pace::now();
#ifdef TESTING
        went[frame % 64] = {frame, beat.last, beat.between_at, beat.real_at};
#endif
    }
}

struct Chain final : IDXGISwapChain4 {
    IDXGISwapChain4* r; volatile LONG n = 1;
    Chain(IDXGISwapChain4* real) : r(real) {}
    template <class F> HRESULT shown(UINT flags, F present) {
        uint32_t f = 0; bool between = false;
        bool amds = false;
        if (!(flags & DXGI_PRESENT_TEST)) { if (GetCurrentThreadId() == games) none_left(); else amds = next(f, between); } // the game's own thread presents where nothing is made in between
        if (amds) its_turn(f, between);
        if (amds && tell) tell(true, f);
        const HRESULT hr = present();
        if (amds && tell) tell(false, f);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        if (id == __uuidof(IUnknown) || id == __uuidof(IDXGIObject) || id == __uuidof(IDXGIDeviceSubObject) || id == __uuidof(IDXGISwapChain) || id == __uuidof(IDXGISwapChain1) || id == __uuidof(IDXGISwapChain2) || id == __uuidof(IDXGISwapChain3) || id == __uuidof(IDXGISwapChain4)) { *out = this; AddRef(); return S_OK; }
        return r->QueryInterface(id, out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&n); }
    ULONG STDMETHODCALLTYPE Release() override { const LONG left = InterlockedDecrement(&n); if (!left) { r->Release(); delete this; } return left; }
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID a, UINT b, const void* c) override { return r->SetPrivateData(a, b, c); }
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID a, const IUnknown* b) override { return r->SetPrivateDataInterface(a, b); }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID a, UINT* b, void* c) override { return r->GetPrivateData(a, b, c); }
    HRESULT STDMETHODCALLTYPE GetParent(REFIID a, void** b) override { return r->GetParent(a, b); }
    HRESULT STDMETHODCALLTYPE GetDevice(REFIID a, void** b) override { return r->GetDevice(a, b); }
    HRESULT STDMETHODCALLTYPE Present(UINT s, UINT f) override { return shown(f, [&] { return r->Present(s, f); }); }
    HRESULT STDMETHODCALLTYPE GetBuffer(UINT a, REFIID b, void** c) override { return r->GetBuffer(a, b, c); }
    HRESULT STDMETHODCALLTYPE SetFullscreenState(BOOL a, IDXGIOutput* b) override { return r->SetFullscreenState(a, b); }
    HRESULT STDMETHODCALLTYPE GetFullscreenState(BOOL* a, IDXGIOutput** b) override { return r->GetFullscreenState(a, b); }
    HRESULT STDMETHODCALLTYPE GetDesc(DXGI_SWAP_CHAIN_DESC* a) override { return r->GetDesc(a); }
    HRESULT STDMETHODCALLTYPE ResizeBuffers(UINT a, UINT b, UINT c, DXGI_FORMAT d, UINT e) override { return r->ResizeBuffers(a, b, c, d, e); }
    HRESULT STDMETHODCALLTYPE ResizeTarget(const DXGI_MODE_DESC* a) override { return r->ResizeTarget(a); }
    HRESULT STDMETHODCALLTYPE GetContainingOutput(IDXGIOutput** a) override { return r->GetContainingOutput(a); }
    HRESULT STDMETHODCALLTYPE GetFrameStatistics(DXGI_FRAME_STATISTICS* a) override { return r->GetFrameStatistics(a); }
    HRESULT STDMETHODCALLTYPE GetLastPresentCount(UINT* a) override { return r->GetLastPresentCount(a); }
    HRESULT STDMETHODCALLTYPE GetDesc1(DXGI_SWAP_CHAIN_DESC1* a) override { return r->GetDesc1(a); }
    HRESULT STDMETHODCALLTYPE GetFullscreenDesc(DXGI_SWAP_CHAIN_FULLSCREEN_DESC* a) override { return r->GetFullscreenDesc(a); }
    HRESULT STDMETHODCALLTYPE GetHwnd(HWND* a) override { return r->GetHwnd(a); }
    HRESULT STDMETHODCALLTYPE GetCoreWindow(REFIID a, void** b) override { return r->GetCoreWindow(a, b); }
    HRESULT STDMETHODCALLTYPE Present1(UINT s, UINT f, const DXGI_PRESENT_PARAMETERS* p) override { return shown(f, [&] { return r->Present1(s, f, p); }); }
    BOOL STDMETHODCALLTYPE IsTemporaryMonoSupported() override { return r->IsTemporaryMonoSupported(); }
    HRESULT STDMETHODCALLTYPE GetRestrictToOutput(IDXGIOutput** a) override { return r->GetRestrictToOutput(a); }
    HRESULT STDMETHODCALLTYPE SetBackgroundColor(const DXGI_RGBA* a) override { return r->SetBackgroundColor(a); }
    HRESULT STDMETHODCALLTYPE GetBackgroundColor(DXGI_RGBA* a) override { return r->GetBackgroundColor(a); }
    HRESULT STDMETHODCALLTYPE SetRotation(DXGI_MODE_ROTATION a) override { return r->SetRotation(a); }
    HRESULT STDMETHODCALLTYPE GetRotation(DXGI_MODE_ROTATION* a) override { return r->GetRotation(a); }
    HRESULT STDMETHODCALLTYPE SetSourceSize(UINT a, UINT b) override { return r->SetSourceSize(a, b); }
    HRESULT STDMETHODCALLTYPE GetSourceSize(UINT* a, UINT* b) override { return r->GetSourceSize(a, b); }
    HRESULT STDMETHODCALLTYPE SetMaximumFrameLatency(UINT a) override { return r->SetMaximumFrameLatency(a); }
    HRESULT STDMETHODCALLTYPE GetMaximumFrameLatency(UINT* a) override { return r->GetMaximumFrameLatency(a); }
    HANDLE STDMETHODCALLTYPE GetFrameLatencyWaitableObject() override { return r->GetFrameLatencyWaitableObject(); }
    HRESULT STDMETHODCALLTYPE SetMatrixTransform(const DXGI_MATRIX_3X2_F* a) override { return r->SetMatrixTransform(a); }
    HRESULT STDMETHODCALLTYPE GetMatrixTransform(DXGI_MATRIX_3X2_F* a) override { return r->GetMatrixTransform(a); }
    UINT STDMETHODCALLTYPE GetCurrentBackBufferIndex() override { return r->GetCurrentBackBufferIndex(); }
    HRESULT STDMETHODCALLTYPE CheckColorSpaceSupport(DXGI_COLOR_SPACE_TYPE a, UINT* b) override { return r->CheckColorSpaceSupport(a, b); }
    HRESULT STDMETHODCALLTYPE SetColorSpace1(DXGI_COLOR_SPACE_TYPE a) override { return r->SetColorSpace1(a); }
    HRESULT STDMETHODCALLTYPE ResizeBuffers1(UINT a, UINT b, UINT c, DXGI_FORMAT d, UINT e, const UINT* f, IUnknown* const* g) override { return r->ResizeBuffers1(a, b, c, d, e, f, g); }
    HRESULT STDMETHODCALLTYPE SetHDRMetaData(DXGI_HDR_METADATA_TYPE a, UINT b, void* c) override { return r->SetHDRMetaData(a, b, c); }
};
static volatile LONG shells; // swap chains given in a shell, ever
struct Factory final : IDXGIFactory2 { // never freed: AMD may keep it. If something is asked that it does not know, the real one answers
    IDXGIFactory2* r;
    Factory(IDXGIFactory2* real) : r(real) {}
    HRESULT wrap(HRESULT hr, IDXGISwapChain1** out) {
        IDXGISwapChain4* four = nullptr;
        if (SUCCEEDED(hr) && out && *out && SUCCEEDED((*out)->QueryInterface(IID_PPV_ARGS(&four)))) { (*out)->Release(); *out = new Chain(four); InterlockedIncrement(&shells); }
        return hr;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        if (id == __uuidof(IUnknown) || id == __uuidof(IDXGIObject) || id == __uuidof(IDXGIFactory) || id == __uuidof(IDXGIFactory1) || id == __uuidof(IDXGIFactory2)) { *out = this; return S_OK; }
        return r->QueryInterface(id, out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID a, UINT b, const void* c) override { return r->SetPrivateData(a, b, c); }
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID a, const IUnknown* b) override { return r->SetPrivateDataInterface(a, b); }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID a, UINT* b, void* c) override { return r->GetPrivateData(a, b, c); }
    HRESULT STDMETHODCALLTYPE GetParent(REFIID a, void** b) override { return r->GetParent(a, b); }
    HRESULT STDMETHODCALLTYPE EnumAdapters(UINT a, IDXGIAdapter** b) override { return r->EnumAdapters(a, b); }
    HRESULT STDMETHODCALLTYPE MakeWindowAssociation(HWND a, UINT b) override { return r->MakeWindowAssociation(a, b); }
    HRESULT STDMETHODCALLTYPE GetWindowAssociation(HWND* a) override { return r->GetWindowAssociation(a); }
    HRESULT STDMETHODCALLTYPE CreateSwapChain(IUnknown* a, DXGI_SWAP_CHAIN_DESC* b, IDXGISwapChain** c) override { return r->CreateSwapChain(a, b, c); }
    HRESULT STDMETHODCALLTYPE CreateSoftwareAdapter(HMODULE a, IDXGIAdapter** b) override { return r->CreateSoftwareAdapter(a, b); }
    HRESULT STDMETHODCALLTYPE EnumAdapters1(UINT a, IDXGIAdapter1** b) override { return r->EnumAdapters1(a, b); }
    BOOL STDMETHODCALLTYPE IsCurrent() override { return r->IsCurrent(); }
    BOOL STDMETHODCALLTYPE IsWindowedStereoEnabled() override { return r->IsWindowedStereoEnabled(); }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForHwnd(IUnknown* a, HWND b, const DXGI_SWAP_CHAIN_DESC1* c, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* d, IDXGIOutput* e, IDXGISwapChain1** f) override { return wrap(r->CreateSwapChainForHwnd(a, b, c, d, e, f), f); }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForCoreWindow(IUnknown* a, IUnknown* b, const DXGI_SWAP_CHAIN_DESC1* c, IDXGIOutput* d, IDXGISwapChain1** e) override { return r->CreateSwapChainForCoreWindow(a, b, c, d, e); }
    HRESULT STDMETHODCALLTYPE GetSharedResourceAdapterLuid(HANDLE a, LUID* b) override { return r->GetSharedResourceAdapterLuid(a, b); }
    HRESULT STDMETHODCALLTYPE RegisterStereoStatusWindow(HWND a, UINT b, DWORD* c) override { return r->RegisterStereoStatusWindow(a, b, c); }
    HRESULT STDMETHODCALLTYPE RegisterStereoStatusEvent(HANDLE a, DWORD* b) override { return r->RegisterStereoStatusEvent(a, b); }
    void STDMETHODCALLTYPE UnregisterStereoStatus(DWORD a) override { r->UnregisterStereoStatus(a); }
    HRESULT STDMETHODCALLTYPE RegisterOcclusionStatusWindow(HWND a, UINT b, DWORD* c) override { return r->RegisterOcclusionStatusWindow(a, b, c); }
    HRESULT STDMETHODCALLTYPE RegisterOcclusionStatusEvent(HANDLE a, DWORD* b) override { return r->RegisterOcclusionStatusEvent(a, b); }
    void STDMETHODCALLTYPE UnregisterOcclusionStatus(DWORD a) override { r->UnregisterOcclusionStatus(a); }
    HRESULT STDMETHODCALLTYPE CreateSwapChainForComposition(IUnknown* a, const DXGI_SWAP_CHAIN_DESC1* b, IDXGIOutput* c, IDXGISwapChain1** d) override { return r->CreateSwapChainForComposition(a, b, c, d); }
};
// The factory for AMD in place of the game's; the same one again for the same. If anything is odd, the game's own.
static IDXGIFactory* around(IDXGIFactory* games_own) {
    static Factory* last;
    IDXGIFactory2* two = nullptr;
    if (!games_own || FAILED(games_own->QueryInterface(IID_PPV_ARGS(&two)))) return games_own;
    if (last && last->r == two) { two->Release(); return last; }
    return last = new Factory(two); // keeps the real one alive
}
}
