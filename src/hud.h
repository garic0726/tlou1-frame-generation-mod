// The opacity of the HUD for NVIDIA's frame generation (hud.hlsl), made on the game's own queue right before the picture is presented. NVIDIA's guide calls
// the picture without the HUD AND the HUD's opacity "critical" for the best picture; the game has only the first. If anything here fails, it goes on without.
#pragma once
#include "../build/hud_shader.h"
namespace hud {
enum { RING = 4 };
struct Slot { ID3D12CommandAllocator* orders; ID3D12Resource* opacity; UINT64 value; };
static Slot slots[RING];
static ID3D12Device* device;
static ID3D12RootSignature* root;
static ID3D12PipelineState* pipeline;
static ID3D12DescriptorHeap* heap;
static ID3D12GraphicsCommandList* list;
static ID3D12Fence* fence;
static UINT64 value;
static UINT wide, high, step, next;
static bool usable;
#ifdef TESTING
static int variant = 1;             // for the test that compares: 0 no opacity, 1 as it is, 2 ours but NVIDIA is not told to use it, 3 the one given by the test
static ID3D12Resource* given;
static bool recompose() { return usable && (variant == 1 || variant == 3); }
#else
static bool recompose() { return usable; }
#endif
static volatile LONG made, skipped;
template <class T> static void drop(T*& p) { if (p) p->Release(); p = nullptr; }
static bool tools(ID3D12Device* d) { // once
    if (list) return true;
    D3D12_DESCRIPTOR_RANGE r[2] = {{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 0, 0, 0}, {D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0, 0, 2}};
    D3D12_ROOT_PARAMETER p = {};
    p.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p.DescriptorTable = {2, r};
    const D3D12_ROOT_SIGNATURE_DESC rd = {1, &p};
    ID3DBlob *code = nullptr, *error = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &code, &error))) { drop(error); return false; }
    bool ok = SUCCEEDED(d->CreateRootSignature(0, code->GetBufferPointer(), code->GetBufferSize(), IID_PPV_ARGS(&root)));
    drop(code);
    D3D12_COMPUTE_PIPELINE_STATE_DESC pd = {};
    pd.pRootSignature = root; pd.CS = {hud_shader, sizeof hud_shader};
    ok = ok && SUCCEEDED(d->CreateComputePipelineState(&pd, IID_PPV_ARGS(&pipeline)));
    const D3D12_DESCRIPTOR_HEAP_DESC hd = {D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 3 * RING, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
    ok = ok && SUCCEEDED(d->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&heap))) && SUCCEEDED(d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
    for (Slot& s : slots) ok = ok && SUCCEEDED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&s.orders)));
    ok = ok && SUCCEEDED(d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, slots[0].orders, nullptr, IID_PPV_ARGS(&list)));
    if (ok) list->Close(); else drop(list);
    step = d->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device = d;
    return ok;
}
static void leave() { usable = false; for (Slot& s : slots) drop(s.opacity); } // with NVIDIA's swap chain, when the card is idle
static void fit(ID3D12Device* d, UINT w, UINT h) { // the size of the swap chain that is being made
    leave();
    if (!tools(d)) { tell("the HUD's opacity cannot be made"); return; }
    D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_DEFAULT};
    D3D12_RESOURCE_DESC t = {};
    t.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; t.Width = wide = w; t.Height = high = h; t.DepthOrArraySize = t.MipLevels = 1; t.Format = DXGI_FORMAT_R8_UNORM; t.SampleDesc.Count = 1; t.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    bool ok = true;
    for (Slot& s : slots) ok = ok && SUCCEEDED(d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &t, READABLE, nullptr, IID_PPV_ARGS(&s.opacity)));
    if (ok) usable = true; else { leave(); tell("no memory for the HUD's opacity"); }
}
static void turn(ID3D12Resource* r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b, D3D12_RESOURCE_BARRIER& to) { to = {}; to.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, a, b}; }
// shown: the back buffer, ready to be presented; clean: the same without the HUD, as the game leaves it. Gives a texture in the state READABLE, or null.
static ID3D12Resource* draw(ID3D12CommandQueue* queue, ID3D12Resource* shown, ID3D12Resource* clean) {
    if (!usable) return nullptr;
#ifdef TESTING
    if (variant == 0) return nullptr;
    if (variant == 3) return given;
#endif
    const D3D12_RESOURCE_DESC a = shown->GetDesc(), b = clean->GetDesc();
    Slot& s = slots[next % RING];
    if (a.Width != wide || a.Height != high || b.Width != wide || b.Height != high || fence->GetCompletedValue() < s.value) { InterlockedIncrement(&skipped); return nullptr; }
    const UINT k = next++ % RING;
    if (FAILED(s.orders->Reset()) || FAILED(list->Reset(s.orders, pipeline))) return nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE c = heap->GetCPUDescriptorHandleForHeapStart(); c.ptr += (SIZE_T)k * 3 * step;
    D3D12_GPU_DESCRIPTOR_HANDLE g = heap->GetGPUDescriptorHandleForHeapStart(); g.ptr += (UINT64)k * 3 * step;
    device->CreateShaderResourceView(shown, nullptr, c); c.ptr += step;
    device->CreateShaderResourceView(clean, nullptr, c); c.ptr += step;
    device->CreateUnorderedAccessView(s.opacity, nullptr, nullptr, c);
    D3D12_RESOURCE_BARRIER x[2];
    turn(shown, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, x[0]); turn(s.opacity, READABLE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, x[1]);
    list->ResourceBarrier(2, x);
    list->SetDescriptorHeaps(1, &heap); list->SetComputeRootSignature(root); list->SetComputeRootDescriptorTable(0, g);
    list->Dispatch((wide + 7) / 8, (high + 7) / 8, 1);
    turn(shown, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PRESENT, x[0]); turn(s.opacity, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, READABLE, x[1]);
    list->ResourceBarrier(2, x);
    if (FAILED(list->Close())) return nullptr;
    ID3D12CommandList* one[] = {list};
    queue->ExecuteCommandLists(1, one);
    queue->Signal(fence, s.value = ++value);
    InterlockedIncrement(&made);
    return s.opacity;
}
}
