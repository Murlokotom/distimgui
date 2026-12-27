#include "imgui.h"

#include "backends/imgui_impl_dx12.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx12.h"
#include "renderer/distimgui_renderer_caps.h"

#include <d3d12.h>

#include <cstdio>
#include <vector>

namespace
{
struct SrvDescriptorAllocator
{
    ID3D12DescriptorHeap* heap = nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE start_cpu = {};
    D3D12_GPU_DESCRIPTOR_HANDLE start_gpu = {};
    UINT increment = 0;
    std::vector<int> free_indices;

    void Reset(ID3D12Device* device, ID3D12DescriptorHeap* descriptor_heap)
    {
        heap = descriptor_heap;
        free_indices.clear();
        if (heap == nullptr || device == nullptr)
        {
            return;
        }
        const D3D12_DESCRIPTOR_HEAP_DESC desc = heap->GetDesc();
        start_cpu = heap->GetCPUDescriptorHandleForHeapStart();
        start_gpu = heap->GetGPUDescriptorHandleForHeapStart();
        increment = device->GetDescriptorHandleIncrementSize(desc.Type);
        free_indices.reserve(static_cast<std::size_t>(desc.NumDescriptors));
        for (int i = static_cast<int>(desc.NumDescriptors) - 1; i >= 0; i--)
        {
            free_indices.push_back(i);
        }
    }

    void Alloc(D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu)
    {
        if (out_cpu == nullptr || out_gpu == nullptr || free_indices.empty())
        {
            return;
        }
        const int index = free_indices.back();
        free_indices.pop_back();
        out_cpu->ptr = start_cpu.ptr + static_cast<SIZE_T>(index) * increment;
        out_gpu->ptr = start_gpu.ptr + static_cast<UINT64>(index) * increment;
    }

    void Free(D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE gpu)
    {
        if (increment == 0 || cpu.ptr < start_cpu.ptr || gpu.ptr < start_gpu.ptr)
        {
            return;
        }
        const int cpu_index = static_cast<int>((cpu.ptr - start_cpu.ptr) / increment);
        const int gpu_index = static_cast<int>((gpu.ptr - start_gpu.ptr) / increment);
        if (cpu_index == gpu_index && cpu_index >= 0)
        {
            free_indices.push_back(cpu_index);
        }
    }
};

SrvDescriptorAllocator g_allocator;

void SrvAllocCallback(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu)
{
    g_allocator.Alloc(out_cpu, out_gpu);
}

void SrvFreeCallback(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE gpu)
{
    g_allocator.Free(cpu, gpu);
}
}  // namespace

extern "C" int distimgui_renderer_init(void* native_device)
{
    const distimgui_dx12_init* params = static_cast<const distimgui_dx12_init*>(native_device);
    if (params == nullptr || params->device == nullptr || params->command_queue == nullptr || params->srv_heap == nullptr)
    {
        return 1;
    }
    ID3D12Device* device = static_cast<ID3D12Device*>(params->device);
    g_allocator.Reset(device, static_cast<ID3D12DescriptorHeap*>(params->srv_heap));

    ImGui_ImplDX12_InitInfo info = {};
    info.Device = device;
    info.CommandQueue = static_cast<ID3D12CommandQueue*>(params->command_queue);
    info.NumFramesInFlight = params->num_frames_in_flight > 0 ? static_cast<int>(params->num_frames_in_flight) : 2;
    info.RTVFormat = static_cast<DXGI_FORMAT>(params->rtv_format);
    info.DSVFormat = DXGI_FORMAT_UNKNOWN;
    info.UserData = &g_allocator;
    info.SrvDescriptorHeap = static_cast<ID3D12DescriptorHeap*>(params->srv_heap);
    info.SrvDescriptorAllocFn = &SrvAllocCallback;
    info.SrvDescriptorFreeFn = &SrvFreeCallback;
    return ImGui_ImplDX12_Init(&info) ? 0 : 2;
}

extern "C" void distimgui_renderer_new_frame(void)
{
    ImGui_ImplDX12_NewFrame();
}

extern "C" void distimgui_renderer_render_draw_data(ImDrawData* draw_data)
{
    (void)draw_data;
    std::fprintf(stderr, "dx12 renderer: drawing needs a command list; call distimgui_dx12_render_draw_data()\n");
}

extern "C" void distimgui_dx12_render_draw_data(void* draw_data, void* command_list)
{
    if (draw_data == nullptr || command_list == nullptr)
    {
        return;
    }
    ImGui_ImplDX12_RenderDrawData(static_cast<ImDrawData*>(draw_data), static_cast<ID3D12GraphicsCommandList*>(command_list));
}

extern "C" void distimgui_renderer_shutdown(void)
{
    ImGui_ImplDX12_Shutdown();
    g_allocator = SrvDescriptorAllocator();
}

#if !defined(DISTIMGUI_NO_RENDERER_CAPS)
extern "C" int distimgui_renderer_caps(distimgui_render_caps* out)
{
    if (out == nullptr)
    {
        return 1;
    }
    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "d3d12");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_D3D12_GPU_DESCRIPTOR;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    *out = caps;
    return 0;
}
#endif
