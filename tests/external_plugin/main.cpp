// S8-3: a statically composed application (runtime, demo, fonts and the null renderer are linked
// in) that loads ImPlot as a DLL at run time through the loader helpers.
//
// The executable exports the Dear ImGui symbols; the plugin imports them and is opened with one
// call. Nothing in this file mentions the operating system loader.

#include "loader/distimgui_loader.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_renderer_null.h"

#include "imgui.h"

#include <cstdio>

#ifndef DISTIMGUI_EXTERNAL_PLUGIN
#define DISTIMGUI_EXTERNAL_PLUGIN "libimgui_ext_implot.dll"
#endif

int main()
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(800.0f, 600.0f);
    io.DeltaTime = 1.0f / 60.0f;

    if (distimgui_null_init() != 0)
    {
        std::fprintf(stderr, "null backend failed\n");
        return 1;
    }

    distimgui_plot* plot = distimgui_loader_plot_open(DISTIMGUI_EXTERNAL_PLUGIN);
    if (plot == nullptr)
    {
        std::fprintf(stderr, "external plugin failed: %s\n", distimgui_loader_error());
        return 2;
    }
    std::printf("external plugin: %s %s\n", distimgui_loader_plot_kind(plot), distimgui_loader_plot_version(plot));

    if (distimgui_loader_plot_init(plot) != 0)
    {
        std::fprintf(stderr, "plugin context failed\n");
        return 3;
    }

    int vertices = 0;
    for (int frame = 0; frame < 12; frame++)
    {
        distimgui_null_new_frame();
        ImGui::NewFrame();
        distimgui_loader_plot_demo(plot, 1);
        ImGui::Render();
        ImDrawData* draw_data = ImGui::GetDrawData();
        if (draw_data != nullptr)
        {
            vertices += draw_data->TotalVtxCount;
            distimgui_null_render_draw_data(draw_data);
        }
    }

    distimgui_loader_plot_shutdown(plot);
    distimgui_loader_plot_close(plot);
    distimgui_null_shutdown();
    ImGui::DestroyContext();

    if (vertices <= 0)
    {
        std::fprintf(stderr, "plugin produced no geometry\n");
        return 4;
    }
    std::printf("external plugin: ok (%d vertices)\n", vertices);
    return 0;
}
