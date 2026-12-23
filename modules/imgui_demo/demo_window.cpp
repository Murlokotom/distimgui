#include "imgui.h"

#include "dist/distimgui_demo.h"

extern "C" void distimgui_demo_show_window(void)
{
    ImGui::ShowDemoWindow();
}
