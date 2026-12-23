#include "imgui.h"

#include "implot3d.h"

#include "dist/distimgui_implot3d.h"

extern "C" int distimgui_implot3d_init(void)
{
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return 1;
    }
    return ImPlot3D::CreateContext() != nullptr ? 0 : 2;
}

extern "C" void distimgui_implot3d_shutdown(void)
{
    ImPlot3D::DestroyContext();
}

extern "C" void distimgui_implot3d_demo(int show)
{
    if (show != 0)
    {
        ImPlot3D::ShowDemoWindow();
    }
}

extern "C" const char* distimgui_implot3d_version(void)
{
    return IMPLOT3D_VERSION;
}
