// Interactive demo application, built once per composition variant.
//
// It uses only the public surface (imgui.h + dist/*), so the very same source compiles against a
// static link, an import library (V1) and the generated dynamic facade (V2).
//
// The variant name and the ABI hash are displayed in the "variant" window, which makes a manual
// test immediately self-describing.

#include "imgui.h"

#include "dist/distimgui_fonts.h"
#include "dist/distimgui_implot.h"
#include "dist/distimgui_implot3d.h"
#include "dist/distimgui_module.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"

#if defined(DISTIMGUI_DEMO_DYNAMIC)
#include "dyn/distimgui_dyn.h"
#endif

#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

#ifndef DISTIMGUI_DEMO_VARIANT
#define DISTIMGUI_DEMO_VARIANT "unknown"
#endif

namespace
{
void GlfwErrorCallback(int code, const char* description)
{
    std::fprintf(stderr, "glfw error %d: %s\n", code, description);
}

// Writes the current framebuffer as a binary PPM (P6). Used by DISTIMGUI_DEMO_CAPTURE for
// headless verification and for attaching a screenshot to a bug report.
bool SaveFramebufferPpm(const char* path, int width, int height)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 3u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr)
    {
        return false;
    }
    std::fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (int row = height - 1; row >= 0; row--)
    {
        std::fwrite(pixels.data() + static_cast<size_t>(row) * static_cast<size_t>(width) * 3u, 1, static_cast<size_t>(width) * 3u, file);
    }
    std::fclose(file);
    return true;
}
}  // namespace

int main()
{
#if defined(DISTIMGUI_DEMO_DYNAMIC)
    const int load_status = distimgui_dynamic_load(nullptr);
    if (load_status != 0)
    {
        std::fprintf(stderr, "cannot load the Dear ImGui library (status %d)\n", load_status);
        return 1;
    }
    std::printf("variant: %s (dynamic facade)\n", DISTIMGUI_DEMO_VARIANT);
#else
    std::printf("variant: %s (linked)\n", DISTIMGUI_DEMO_VARIANT);
#endif

    glfwSetErrorCallback(GlfwErrorCallback);
    if (glfwInit() == GLFW_FALSE)
    {
        std::fprintf(stderr, "glfwInit failed\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1400, 900, "distributed_imgui demo", nullptr, nullptr);
    if (window == nullptr)
    {
        std::fprintf(stderr, "glfwCreateWindow failed\n");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Useful for manual triage: DISTIMGUI_DEMO_VIEWPORTS=0 disables multi-viewport.
    const char* viewports_env = std::getenv("DISTIMGUI_DEMO_VIEWPORTS");
    const bool enable_viewports = viewports_env == nullptr || std::atoi(viewports_env) != 0;

    // Multi-viewport must be requested BEFORE the backends are initialised: they read the flag
    // during Init to install the platform callbacks. Enabling it afterwards is not supported.
    if (enable_viewports)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }

    if (distimgui_fonts_apply() != 0)
    {
        std::fprintf(stderr, "font module failed\n");
        return 1;
    }
    io.Fonts->AddFontDefault();

    if (distimgui_platform_init(window, 1) != 0)
    {
        std::fprintf(stderr, "platform module failed\n");
        return 1;
    }
    if (distimgui_renderer_init(nullptr) != 0)
    {
        std::fprintf(stderr, "renderer module failed\n");
        return 1;
    }

    // Optional external modules: they must be initialised after the Dear ImGui context.
    const bool have_implot = distimgui_implot_init() == 0;
    const bool have_implot3d = distimgui_implot3d_init() == 0;
    bool show_implot = false;
    bool show_implot3d = false;
    // For screenshots and quick inspection: open the plot windows immediately.
    if (std::getenv("DISTIMGUI_DEMO_SHOW_PLOTS") != nullptr)
    {
        show_implot = true;
        show_implot3d = true;
    }

    bool show_variant_window = true;
    bool show_demo = true;
    int frame = 0;

    const char* capture_path = std::getenv("DISTIMGUI_DEMO_CAPTURE");
    int capture_frame = 60;
    if (const char* capture_frame_env = std::getenv("DISTIMGUI_DEMO_CAPTURE_FRAME"))
    {
        capture_frame = std::atoi(capture_frame_env);
    }

    while (glfwWindowShouldClose(window) == GLFW_FALSE)
    {
        glfwPollEvents();

        distimgui_platform_new_frame();
        distimgui_renderer_new_frame();
        ImGui::NewFrame();

        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

        const char* minimal_env = std::getenv("DISTIMGUI_DEMO_MINIMAL");
        if (minimal_env == nullptr || std::atoi(minimal_env) == 0)
        {
            if (show_demo)
            {
                ImGui::ShowDemoWindow(&show_demo);
            }
        }
        else
        {
            ImGui::Begin("minimal");
            ImGui::Text("minimal frame %d", frame);
            ImGui::End();
        }

        if (show_variant_window)
        {
            ImGui::Begin("variant", &show_variant_window);
            ImGui::Text("variant   : %s", DISTIMGUI_DEMO_VARIANT);
#if defined(DISTIMGUI_DEMO_DYNAMIC)
            ImGui::Text("linkage   : dynamic facade (LoadLibrary)");
#else
            ImGui::Text("linkage   : linked");
#endif
            ImGui::Text("abi hash  : %s", distimgui_abi_hash());
            ImGui::Text("abi rev   : %u", distimgui_abi_version());
            ImGui::Text("frame     : %d", frame);
            ImGui::Text("viewports : %s", (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) != 0 ? "enabled" : "disabled");
            ImGui::Text("fps       : %.1f", io.Framerate);
            if (ImGui::Button("Show demo window"))
            {
                show_demo = true;
            }
            ImGui::Separator();
            if (have_implot)
            {
                ImGui::Text("implot    : %s", distimgui_implot_version());
                ImGui::Checkbox("ImPlot demo", &show_implot);
            }
            else
            {
                ImGui::TextDisabled("implot    : not available");
            }
            if (have_implot3d)
            {
                ImGui::Text("implot3d  : %s", distimgui_implot3d_version());
                ImGui::Checkbox("ImPlot3D demo", &show_implot3d);
            }
            else
            {
                ImGui::TextDisabled("implot3d  : not available");
            }
            ImGui::End();
        }

        distimgui_implot_demo(show_implot ? 1 : 0);
        distimgui_implot3d_demo(show_implot3d ? 1 : 0);

        ImGui::Render();

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0)
        {
            glViewport(0, 0, width, height);
            glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            distimgui_renderer_render_draw_data(ImGui::GetDrawData());

            if (capture_path != nullptr && frame == capture_frame)
            {
                if (SaveFramebufferPpm(capture_path, width, height))
                {
                    std::fprintf(stderr, "framebuffer captured: %s (%dx%d)\n", capture_path, width, height);
                }
                else
                {
                    std::fprintf(stderr, "framebuffer capture failed: %s\n", capture_path);
                }
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
        }

        distimgui_platform_update_windows();
        glfwSwapBuffers(window);
        frame++;
    }

    distimgui_implot3d_shutdown();
    distimgui_implot_shutdown();
    distimgui_renderer_shutdown();
    distimgui_platform_shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
