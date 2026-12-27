#pragma once

/**
 * Direct3D 12 renderer module: the parameters `distimgui_renderer_init()` expects when the DX12
 * renderer is the one linked into the process.
 *
 * Like the Vulkan renderer, drawing needs a command list that the caller owns, so the display
 * module calls `distimgui_dx12_render_draw_data()` with its open `ID3D12GraphicsCommandList*`.
 * The header contains no Direct3D type so applications can use the display module without
 * including d3d12.h.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_dx12_init
    {
        void* device;        /* ID3D12Device* */
        void* command_queue; /* ID3D12CommandQueue* */
        void* srv_heap;      /* ID3D12DescriptorHeap* (shader-visible CBV/SRV/UAV heap) */
        uint32_t num_frames_in_flight;
        uint32_t rtv_format; /* DXGI_FORMAT of the render target */
    } distimgui_dx12_init;

    /* Draws ImDrawData into command_list (render target, viewport and descriptor heap are already
     * set by the caller). */
    void distimgui_dx12_render_draw_data(void* draw_data, void* command_list);

#ifdef __cplusplus
}
#endif
