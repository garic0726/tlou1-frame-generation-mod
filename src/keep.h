// The game counts on Streamline 1.4.7 to leave a command list as it was before the upscaling (it starts it with flags 0; the game itself sets its
// descriptor heaps once a list and never again). 2.x leaves that to its user, so it is done here: the same things that the old one puts back - heaps,
// compute root signature, pipeline and everything set for compute shaders.
#pragma once
extern "C" const int slots_keep[12];
namespace keep {
typedef ID3D12GraphicsCommandList List;
struct Root { enum Kind : unsigned char { NONE, TABLE, CBV, SRV, UAV, NUMBERS } kind; unsigned char count; UINT64 address; UINT numbers[32]; UINT set; };
struct State {
    List* volatile list;
    UINT heap_count;
    ID3D12DescriptorHeap* heaps[4];
    ID3D12RootSignature* root;
    ID3D12PipelineState* pipeline;
    ID3D12StateObject* object;
    Root roots[32];
    void clear() { heap_count = 0; root = nullptr; pipeline = nullptr; object = nullptr; for (Root& r : roots) r.kind = Root::NONE; }
    void fresh_root(ID3D12RootSignature* r) { if (r != root) for (Root& x : roots) x.kind = Root::NONE; root = r; }
};
static State* volatile states[4096];
static size_t spot(void* p) { return (size_t)(((size_t)p >> 4) * 0x9E3779B97F4A7C15ull >> 32); }
static State* of(List* l) {
    size_t at = spot(l) % 4096;
    for (int step = 0; step < 64; step++, at = (at + 1) % 4096) {
        State* s = states[at];
        if (!s) {
            State* mine = (State*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(State));
            if (!mine) return nullptr;
            mine->list = l;
            s = (State*)InterlockedCompareExchangePointer((void* volatile*)&states[at], mine, nullptr);
            if (!s) return mine;
            HeapFree(GetProcessHeap(), 0, mine);
        }
        if (s->list == l) return s;
    }
    return nullptr;
}
static void* real[12];
static HRESULT STDMETHODCALLTYPE Reset(List* l, ID3D12CommandAllocator* a, ID3D12PipelineState* p) { if (State* s = of(l)) { s->clear(); s->pipeline = p; } return ((HRESULT(STDMETHODCALLTYPE*)(List*, ID3D12CommandAllocator*, ID3D12PipelineState*))real[0])(l, a, p); }
static void STDMETHODCALLTYPE ClearState(List* l, ID3D12PipelineState* p) { if (State* s = of(l)) { s->clear(); s->pipeline = p; } ((void(STDMETHODCALLTYPE*)(List*, ID3D12PipelineState*))real[1])(l, p); }
static void STDMETHODCALLTYPE Pipeline(List* l, ID3D12PipelineState* p) { if (State* s = of(l)) { s->pipeline = p; s->object = nullptr; } ((void(STDMETHODCALLTYPE*)(List*, ID3D12PipelineState*))real[2])(l, p); }
static void STDMETHODCALLTYPE Heaps(List* l, UINT n, ID3D12DescriptorHeap* const* h) { if (State* s = of(l)) { s->heap_count = n < 4 ? n : 4; for (UINT i = 0; i < s->heap_count; i++) s->heaps[i] = h[i]; } ((void(STDMETHODCALLTYPE*)(List*, UINT, ID3D12DescriptorHeap* const*))real[3])(l, n, h); }
static void STDMETHODCALLTYPE RootSignature(List* l, ID3D12RootSignature* r) { if (State* s = of(l)) s->fresh_root(r); ((void(STDMETHODCALLTYPE*)(List*, ID3D12RootSignature*))real[4])(l, r); }
template <int SLOT, Root::Kind KIND> static void STDMETHODCALLTYPE Address(List* l, UINT i, UINT64 a) { if (i < 32) if (State* s = of(l)) { s->roots[i].kind = KIND; s->roots[i].address = a; } ((void(STDMETHODCALLTYPE*)(List*, UINT, UINT64))real[SLOT])(l, i, a); }
static void number(State* s, UINT i, UINT at, const UINT* v, UINT n) {
    Root& r = s->roots[i];
    if (r.kind != Root::NUMBERS) { r.kind = Root::NUMBERS; r.set = 0; }
    for (UINT k = 0; k < n && at + k < 32; k++) { r.numbers[at + k] = v[k]; r.set |= 1u << (at + k); }
}
static void STDMETHODCALLTYPE Number(List* l, UINT i, UINT v, UINT at) { if (i < 32) if (State* s = of(l)) number(s, i, at, &v, 1); ((void(STDMETHODCALLTYPE*)(List*, UINT, UINT, UINT))real[6])(l, i, v, at); }
static void STDMETHODCALLTYPE Numbers(List* l, UINT i, UINT n, const void* v, UINT at) { if (i < 32) if (State* s = of(l)) number(s, i, at, (const UINT*)v, n); ((void(STDMETHODCALLTYPE*)(List*, UINT, UINT, const void*, UINT))real[7])(l, i, n, v, at); }
static void STDMETHODCALLTYPE Object(List* l, ID3D12StateObject* o) { if (State* s = of(l)) { s->object = o; s->pipeline = nullptr; } ((void(STDMETHODCALLTYPE*)(List*, ID3D12StateObject*))real[11])(l, o); }

static bool watching;
static bool watch(ID3D12Device* device) { // all command lists share one table; a list made for a moment leads to it
    if (watching) return true;
    ID3D12CommandAllocator* a = nullptr; List* l = nullptr;
    const bool made = SUCCEEDED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&a))) && SUCCEEDED(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, a, nullptr, IID_PPV_ARGS(&l)));
    void** table = made ? *(void***)l : nullptr;
    if (l) { l->Close(); l->Release(); }
    if (a) a->Release();
    if (!table) return false;
#ifdef TESTING
    if (getenv("TR_NOKEEP")) return false;
#endif
    void* ours[12] = {(void*)Reset, (void*)ClearState, (void*)Pipeline, (void*)Heaps, (void*)RootSignature, (void*)Address<5, Root::TABLE>, (void*)Number, (void*)Numbers, (void*)Address<8, Root::CBV>, (void*)Address<9, Root::SRV>, (void*)Address<10, Root::UAV>, (void*)Object};
    bool all = true;
    for (int i = 0; i < 12; i++) all &= replace(table + slots_keep[i], ours[i], &real[i]);
    return watching = all;
}
static volatile LONG put_back, never_seen;
static bool save(List* l, State& to) { State* s = of(l); if (!watching || !s) return false; to = *s; return true; }
static void restore(List* l, const State& s) {
    if (s.heap_count) l->SetDescriptorHeaps(s.heap_count, s.heaps);
    if (s.root) {
        l->SetComputeRootSignature(s.root);
        for (UINT i = 0; i < 32; i++) {
            const Root& r = s.roots[i];
            switch (r.kind) {
            case Root::TABLE: l->SetComputeRootDescriptorTable(i, D3D12_GPU_DESCRIPTOR_HANDLE{r.address}); break;
            case Root::CBV: l->SetComputeRootConstantBufferView(i, r.address); break;
            case Root::SRV: l->SetComputeRootShaderResourceView(i, r.address); break;
            case Root::UAV: l->SetComputeRootUnorderedAccessView(i, r.address); break;
            case Root::NUMBERS: for (UINT k = 0; k < 32; k++) if (r.set >> k & 1) l->SetComputeRoot32BitConstant(i, r.numbers[k], k); break;
            default: break;
            }
        }
    }
    if (s.pipeline) l->SetPipelineState(s.pipeline);
    else if (s.object) { ID3D12GraphicsCommandList4* four; if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&four)))) { four->SetPipelineState1(s.object); four->Release(); } }
    if (s.heap_count || s.root || s.pipeline || s.object) InterlockedIncrement(&put_back); else InterlockedIncrement(&never_seen);
}
}
