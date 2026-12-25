#include "imgui.h"

#include "backends/imgui_impl_dx11.h"
#include "dist/distimgui_renderer.h"
#include "dist/distimgui_renderer_dx11.h"
#include "renderer/distimgui_renderer_caps.h"

#include <d3d11.h>

#include <cstdio>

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

#if !defined(DISTIMGUI_NO_RENDERER_CAPS)
extern "C" int distimgui_renderer_caps(distimgui_render_caps* out)
{
    if (out == nullptr)
    {
        return 1;
    }
    distimgui_render_caps caps = {};
    caps.struct_size = sizeof(caps);
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "d3d11");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_D3D11_SRV;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    *out = caps;
    return 0;
}
#endif
