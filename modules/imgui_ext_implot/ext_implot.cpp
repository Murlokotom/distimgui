#include "imgui.h"

#include "implot.h"

#include "dist/distimgui_implot.h"

extern "C" int distimgui_implot_init(void)
{
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return 1;
    }
    return ImPlot::CreateContext() != nullptr ? 0 : 2;
}

extern "C" void distimgui_implot_shutdown(void)
{
    ImPlot::DestroyContext();
}

extern "C" void distimgui_implot_demo(int show)
{
    if (show != 0)
    {
        ImPlot::ShowDemoWindow();
    }
}

extern "C" const char* distimgui_implot_version(void)
{
    return IMPLOT_VERSION;
}
