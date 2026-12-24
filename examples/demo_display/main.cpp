// A demo that knows nothing about OpenGL, GLFW or Win32.
//
// The whole graphics stack lives in a display module: the application creates a display, draws with
// Dear ImGui and asks the display to present. Run with DISTIMGUI_DISPLAY_SMOKE=1 for a headless pass.

#include "dist/distimgui_demo.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_fonts.h"
#include "loader/distimgui_loader.h"
#include "dist/distimgui_module.h"

#include "imgui.h"

#include <cstdio>
#include <cstdlib>

namespace
{
int g_frames = 0;
int g_limit = 0;

void Ui(void* /*user*/)
{
    ImGui::SetNextWindowSize(ImVec2(520.0f, 260.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("display module");
    ImGui::Text("variant   : %s", DISTIMGUI_DEMO_VARIANT);
    ImGui::Text("abi hash  : %s", distimgui_abi_hash());
    ImGui::Text("frames    : %d", g_frames);
    ImGui::Text("fps       : %.1f", ImGui::GetIO().Framerate);
    if (ImGui::Button("Show demo window"))
    {
        g_limit = g_frames + 1;
    }
    ImGui::End();

    if (g_limit > 0)
    {
        distimgui_demo_show_window();
    }

    if (g_frames == 2)
    {
        // Prove that fonts and the demo module are reachable from this binary too.
        std::printf("display: %.0fx%.0f, %s\n", ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y,
                    distimgui_fonts_rasterizer());
    }
    g_frames++;
}
} // namespace

int main()
{
    const bool smoke = std::getenv("DISTIMGUI_DISPLAY_SMOKE") != nullptr;

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed\n");
        return 1;
    }
    ImGui::GetIO().Fonts->AddFontDefault();

    distimgui_display_desc description = {};
    description.width = smoke ? 640 : 1400;
    description.height = smoke ? 480 : 900;
    description.title = "distributed_imgui display";
    description.visible = smoke ? 0 : 1;
    description.viewports = smoke ? 0 : 1;

    distimgui_display* display = nullptr;
    if (distimgui_display_create(&description, &display) != 0)
    {
        std::fprintf(stderr, "display module failed: %s\n", distimgui_loader_error());
#if defined(DISTIMGUI_DEMO_OPTIONAL_DEVICE)
        // No device of this kind on this machine: CTest reports SKIP_RETURN_CODE.
        return 77;
#else
        return 2;
#endif
    }

    int status = 0;
    if (smoke)
    {
        // Fixed number of frames, hidden window: this is the CI path.
        int width = 0;
        int height = 0;
        distimgui_display_size(display, &width, &height);
        std::printf("display smoke: %dx%d\n", width, height);

        for (int frame = 0; frame < 8; frame++)
        {
            if (distimgui_display_new_frame(display) != 0)
            {
                status = 3;
                break;
            }
            ImGui::NewFrame();
            Ui(nullptr);
            ImGui::Render();
            distimgui_display_present(display);
        }
        if (status == 0 && g_frames != 8)
        {
            status = 4;
        }
        std::printf("display smoke: %s\n", status == 0 ? "ok" : "failed");
    }
    else
    {
        status = distimgui_display_run(display, Ui, nullptr);
    }

    distimgui_display_destroy(display);
    ImGui::DestroyContext();
    return status;
}
