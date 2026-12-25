#include "imgui.h"
#include "imgui_impl_null.h"

#include "dist/distimgui_renderer_null.h"
#include "renderer/distimgui_renderer_caps.h"

#include <cstdio>

extern "C" int distimgui_null_init(void)
{
    return ImGui_ImplNull_Init() ? 0 : 1;
}

extern "C" void distimgui_null_new_frame(void)
{
    ImGui_ImplNull_NewFrame();
}

extern "C" void distimgui_null_render_draw_data(void* draw_data)
{
    ImGui_ImplNullRender_RenderDrawData(static_cast<ImDrawData*>(draw_data));
}

extern "C" void distimgui_null_shutdown(void)
{
    ImGui_ImplNull_Shutdown();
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
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "null");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_NONE;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    *out = caps;
    return 0;
}
#endif
