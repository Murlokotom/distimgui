// V7 smoke test: a minimal compile-time profile.
//
// The profile drops the demo module and the obsolete API surface, so the golden demo cannot run
// here by construction. What is verified instead: the library links without the demo, a frame is
// produced with real geometry, and the obsolete entry points are genuinely absent.

#include "imgui.h"

#include "dist/distimgui_fonts.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_renderer_null.h"

#include <cstdio>
#include <cstring>

int main()
{
    std::printf("profile: %s\n", DISTIMGUI_PROFILE_NAME);
    std::printf("imgui  : %s (%d)\n", IMGUI_VERSION, IMGUI_VERSION_NUM);

#if defined(DISTIMGUI_EXPECT_OBSOLETE_DISABLED)
#if !defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    std::fprintf(stderr, "profile check failed: obsolete functions are still enabled\n");
    return 1;
#endif
#endif

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(640.0f, 480.0f);
    io.DeltaTime = 1.0f / 60.0f;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed\n");
        return 2;
    }
    io.Fonts->AddFontDefault();

    if (distimgui_null_init() != 0)
    {
        std::fprintf(stderr, "null backend failed\n");
        return 3;
    }

    int total_vertices = 0;
    int total_commands = 0;
    for (int frame = 0; frame < 4; frame++)
    {
        distimgui_null_new_frame();
        ImGui::NewFrame();
        ImGui::Begin("profile smoke");
        ImGui::Text("minimal profile, frame %d", frame);
        if (ImGui::Button("button"))
        {
            ImGui::OpenPopup("popup");
        }
        ImGui::End();
        ImGui::Render();

        ImDrawData* draw_data = ImGui::GetDrawData();
        if (draw_data == nullptr)
        {
            std::fprintf(stderr, "no draw data at frame %d\n", frame);
            return 4;
        }
        total_vertices += draw_data->TotalVtxCount;
        total_commands += draw_data->CmdLists.Size;
        distimgui_null_render_draw_data(draw_data);
    }

    distimgui_null_shutdown();
    ImGui::DestroyContext();

    if (total_vertices <= 0 || total_commands <= 0)
    {
        std::fprintf(stderr, "no geometry produced (vertices=%d, lists=%d)\n", total_vertices, total_commands);
        return 5;
    }

    std::printf("profile smoke: ok (%d vertices, %d draw lists)\n", total_vertices, total_commands);
    return 0;
}
