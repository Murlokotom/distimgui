#include "backends/imgui_impl_opengl3.h"
#include "dist/distimgui_renderer.h"
#include "renderer/distimgui_renderer_caps.h"

#include <cstdio>

extern "C" int distimgui_renderer_init(void* native_device)
{
    (void)native_device;
    // The demo creates an OpenGL 3.2 *core* context; a core profile rejects "#version 130",
    // which is what the backend picks when glsl_version is null. "#version 150" matches 3.2.
    return ImGui_ImplOpenGL3_Init("#version 150") ? 0 : 1;
}

extern "C" void distimgui_renderer_new_frame(void)
{
    ImGui_ImplOpenGL3_NewFrame();
}

extern "C" void distimgui_renderer_render_draw_data(ImDrawData* draw_data)
{
    ImGui_ImplOpenGL3_RenderDrawData(draw_data);
}

extern "C" void distimgui_renderer_shutdown(void)
{
    ImGui_ImplOpenGL3_Shutdown();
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
    std::snprintf(caps.backend, sizeof(caps.backend), "%s", "opengl3");
    caps.pixel_formats = DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8;
    caps.max_texture_size = 16384u;
    caps.native_texture_kind = DISTIMGUI_NATIVE_TEXTURE_GLUINT;
    caps.flags = DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES;
    *out = caps;
    return 0;
}
#endif
