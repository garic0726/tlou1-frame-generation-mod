/* Places in a command list's table of what the upscaling disturbs. */
#define COBJMACROS
#include <stddef.h>
#include <d3d12.h>
#define AT(n) (int)(offsetof(ID3D12GraphicsCommandList7Vtbl, n) / sizeof(void*))
const int slots_keep[12] = {AT(Reset), AT(ClearState), AT(SetPipelineState), AT(SetDescriptorHeaps), AT(SetComputeRootSignature), AT(SetComputeRootDescriptorTable),
    AT(SetComputeRoot32BitConstant), AT(SetComputeRoot32BitConstants), AT(SetComputeRootConstantBufferView), AT(SetComputeRootShaderResourceView), AT(SetComputeRootUnorderedAccessView), AT(SetPipelineState1)};
