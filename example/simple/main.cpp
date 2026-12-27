// Demo application for the new build system. It uses only the public runtime API: no backend
// header, no Dear ImGui backend header. The active backend is selected through the backend registry
// (auto-first by default, switchable at runtime when several backends are compiled).

#include "imgui.h"

#include "dist/distimgui_backend.h"
#include "dist/distimgui_config.h"
#include "dist/distimgui_display.h"
#include "dist/distimgui_fonts.h"

#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT)
#include "dist/distimgui_implot.h"
#endif
#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT3D)
#include "dist/distimgui_implot3d.h"
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
struct DemoState
{
    distimgui_display* display = nullptr;
    bool show_demo = true;
    bool show_implot = false;
    bool show_implot3d = false;
    bool close_requested = false;
    std::string pending_backend;
    int frame = 0;
};

bool CreateDisplay(DemoState& state, bool smoke)
{
    distimgui_display_desc desc = {};
    desc.width = smoke ? 640 : 1280;
    desc.height = smoke ? 480 : 800;
    desc.title = "distributed_imgui";
    desc.visible = smoke ? 0 : 1;
    desc.viewports = 0;
    state.display = nullptr;
    return distimgui_display_create(&desc, &state.display) == 0;
}

void DrawUi(DemoState& state, bool smoke)
{
    if (state.show_demo)
    {
        ImGui::ShowDemoWindow(&state.show_demo);
    }

    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("distimgui");
    ImGui::Text("packing   : %s", DISTIMGUI_PACKING_NAME);
    ImGui::Text("abi hash  : %s", DISTIMGUI_ABI_HASH);
    ImGui::Text("backend   : %s", distimgui_backend_current());
    ImGui::Text("font      : %s", distimgui_fonts_rasterizer());
    ImGui::Text("frame     : %d", state.frame);
    ImGui::Text("fps       : %.1f", ImGui::GetIO().Framerate);
    ImGui::Separator();

    if (ImGui::Checkbox("Dear ImGui demo", &state.show_demo))
    {
    }
#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT)
    ImGui::Checkbox("ImPlot demo", &state.show_implot);
#else
    bool noop = false;
    ImGui::Checkbox("ImPlot demo (not built)", &noop);
#endif
#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT3D)
    ImGui::Checkbox("ImPlot3D demo", &state.show_implot3d);
#else
    bool noop3d = false;
    ImGui::Checkbox("ImPlot3D demo (not built)", &noop3d);
#endif

    const int backend_count = distimgui_backend_count();
    if (backend_count > 1)
    {
        ImGui::Separator();
        ImGui::TextUnformatted("Backends");
        for (int i = 0; i < backend_count; i++)
        {
            const char* name = distimgui_backend_name(i);
            const bool current = std::strcmp(name, distimgui_backend_current()) == 0;
            if (!smoke && ImGui::Selectable(name, current))
            {
                if (!current)
                {
                    state.pending_backend = name;
                }
            }
        }
    }
    ImGui::End();

#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT)
    if (state.show_implot)
    {
        distimgui_implot_demo(1);
    }
#endif
#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT3D)
    if (state.show_implot3d)
    {
        distimgui_implot3d_demo(1);
    }
#endif
}
}  // namespace

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    const bool smoke = std::getenv("DISTIMGUI_DEMO_SMOKE") != nullptr;

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font backend failed (registered: %d)\n", distimgui_fonts_count());
        return 1;
    }
    ImGui::GetIO().Fonts->AddFontDefault();

#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT)
    const bool have_implot = distimgui_implot_init() == 0;
#else
    const bool have_implot = false;
#endif
#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT3D)
    const bool have_implot3d = distimgui_implot3d_init() == 0;
#else
    const bool have_implot3d = false;
#endif
    (void)have_implot;
    (void)have_implot3d;

    DemoState state;
    if (!CreateDisplay(state, smoke))
    {
        std::fprintf(stderr, "cannot create display (backend '%s')\n", distimgui_backend_current());
        return 2;
    }

    int status = 0;
    const int frame_limit = smoke ? 8 : 1000000;
    while (state.frame < frame_limit)
    {
        if (distimgui_display_new_frame(state.display) != 0)
        {
            break;
        }
        ImGui::NewFrame();
        DrawUi(state, smoke);
        ImGui::Render();
        distimgui_display_present(state.display);
        state.frame++;

        if (!state.pending_backend.empty() && !smoke)
        {
            const std::string next = state.pending_backend;
            state.pending_backend.clear();
            distimgui_display_destroy(state.display);
            state.display = nullptr;
            if (distimgui_backend_select(next.c_str()) == 0 && CreateDisplay(state, smoke))
            {
                std::printf("backend switched to %s\n", next.c_str());
            }
            else
            {
                std::fprintf(stderr, "cannot switch to backend %s\n", next.c_str());
                status = 3;
                break;
            }
        }
    }

    if (!smoke)
    {
        // In interactive mode the loop exits through new_frame; nothing else to do.
    }
    if (state.display != nullptr)
    {
        distimgui_display_destroy(state.display);
    }
#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT)
    if (have_implot)
    {
        distimgui_implot_shutdown();
    }
#endif
#if defined(DISTIMGUI_DEMO_HAVE_IMPLOT3D)
    if (have_implot3d)
    {
        distimgui_implot3d_shutdown();
    }
#endif
    ImGui::DestroyContext();
    return status;
}
