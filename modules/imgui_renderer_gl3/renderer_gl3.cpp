#include "backends/imgui_impl_opengl3.h"
#include "dist/distimgui_renderer.h"

extern "C" int distimgui_renderer_init(void* native_device)
{
    (void)native_device;
    return ImGui_ImplOpenGL3_Init(nullptr) ? 0 : 1;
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
