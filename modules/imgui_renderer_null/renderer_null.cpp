#include "imgui.h"

#include "backends/imgui_impl_null.h"
#include "dist/distimgui_renderer_null.h"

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
