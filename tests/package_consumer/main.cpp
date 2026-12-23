// Package smoke test: built against an installed DistImgui package, not the source tree.
// Creates a context, renders one frame through the null renderer and checks that geometry exists.

#include "imgui.h"

#include "dist/distimgui_fonts.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_renderer_null.h"

#include <cstdio>

int main()
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(800.0f, 600.0f);
    io.DeltaTime = 1.0f / 60.0f;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "fonts failed\n");
        return 1;
    }
    io.Fonts->AddFontDefault();
    if (distimgui_null_init() != 0)
    {
        std::fprintf(stderr, "backend failed\n");
        return 2;
    }

    ImDrawData* draw_data = nullptr;
    int total = 0;
    for (int frame = 0; frame < 3; frame++)
    {
        distimgui_null_new_frame();
        ImGui::NewFrame();
        ImGui::Begin("consumer");
        ImGui::Text("package works, abi %s", distimgui_abi_hash());
        ImGui::End();
        ImGui::Render();
        draw_data = ImGui::GetDrawData();
        if (draw_data != nullptr)
        {
            total += draw_data->TotalVtxCount;
        }
    }
    const bool ok = total > 0;
    distimgui_null_render_draw_data(draw_data);
    distimgui_null_shutdown();
    ImGui::DestroyContext();

    std::printf("consumer: %s (vertices: %d)\n", ok ? "ok" : "failed", total);
    return ok ? 0 : 3;
}
