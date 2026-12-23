#include "backends/imgui_impl_opengl3.h"
#include "dist/distimgui_renderer.h"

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
