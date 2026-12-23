#include "imgui.h"

#include "backends/imgui_impl_dx11.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx11.h"

#include <d3d11.h>

extern "C" int distimgui_renderer_init(void* native_device)
{
    const distimgui_dx11_init* params = static_cast<const distimgui_dx11_init*>(native_device);
    if (params == nullptr || params->device == nullptr || params->device_context == nullptr)
    {
        return 1;
    }

    ID3D11Device* device = static_cast<ID3D11Device*>(params->device);
    ID3D11DeviceContext* device_context = static_cast<ID3D11DeviceContext*>(params->device_context);
    return ImGui_ImplDX11_Init(device, device_context) ? 0 : 2;
}

extern "C" void distimgui_renderer_new_frame(void)
{
    ImGui_ImplDX11_NewFrame();
}

extern "C" void distimgui_renderer_render_draw_data(ImDrawData* draw_data)
{
    ImGui_ImplDX11_RenderDrawData(draw_data);
}

extern "C" void distimgui_renderer_shutdown(void)
{
    ImGui_ImplDX11_Shutdown();
}
