// Demo application using distimgui::Runner and only the public runtime API. The default backend is
// platform-specific (DX11_WIN32 on Windows, OPENGL3_GLFW on Linux), switchable at runtime when
// several backends are compiled.

#include "imgui.h"

#include "dist/distimgui_config.h"
#include "dist/distimgui_fonts.h"
#include "sdk/distimgui_runner.hpp"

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
    distimgui::Runner* runner = nullptr;
    bool show_demo = true;
    bool show_implot = false;
    bool show_implot3d = false;
    int frame = 0;
};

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
    ImGui::Text("backend   : %s", state.runner != nullptr ? state.runner->CurrentBackend() : "");
    ImGui::Text("font      : %s", distimgui_fonts_rasterizer());
    ImGui::Text("frame     : %d", state.frame);
    ImGui::Text("fps       : %.1f", ImGui::GetIO().Framerate);
    ImGui::Separator();

    ImGui::Checkbox("Dear ImGui demo", &state.show_demo);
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

    if (state.runner != nullptr && state.runner->BackendCount() > 1)
    {
        ImGui::Separator();
        ImGui::TextUnformatted("Backends");
        for (int i = 0; i < state.runner->BackendCount(); i++)
        {
            const char* name = state.runner->BackendName(i);
            const bool current = std::strcmp(name, state.runner->CurrentBackend()) == 0;
            if (!smoke && ImGui::Selectable(name, current) && !current)
            {
                state.runner->RequestBackend(name);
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

    DemoState state;
    distimgui::RunnerParams params;
    params.window.title = "distributed_imgui";
    params.window.width = smoke ? 640 : 1280;
    params.window.height = smoke ? 480 : 800;
    params.window.visible = !smoke;
    params.window.docking = true;
    params.font_driver = "stb_truetype";
    params.show_gui = [&state, smoke]()
    {
        DrawUi(state, smoke);
    };

    distimgui::Runner runner(params);
    state.runner = &runner;
    if (!runner.Initialize())
    {
        std::fprintf(stderr, "cannot create display: %s\n", runner.Error().c_str());
        return 2;
    }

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

    int status = 0;
    const int frame_limit = smoke ? 8 : 1000000;
    while (state.frame < frame_limit)
    {
        if (!runner.BeginFrame())
        {
            break;
        }
        DrawUi(state, smoke);
        runner.EndFrame();
        state.frame++;
        if (!runner.Error().empty())
        {
            std::fprintf(stderr, "demo error: %s\n", runner.Error().c_str());
            status = 3;
            break;
        }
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
    runner.Shutdown();
    return status;
}
