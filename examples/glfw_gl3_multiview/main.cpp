// Interactive smoke example: GLFW platform module + OpenGL3 renderer module, multi-viewport on.
// This is the manual half of doc/07-testing.md section 10; it is not part of the automated gate.

#include "imgui.h"

#include "dist/distimgui_fonts.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"

#include <GLFW/glfw3.h>
#include <cstdio>

int main()
{
    if (glfwInit() == GLFW_FALSE)
    {
        std::fprintf(stderr, "glfwInit failed\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "distributed_imgui - multi-viewport", nullptr, nullptr);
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

    // Multi-viewport is requested explicitly; a platform module that cannot honour it must fail.
    if (distimgui_platform_enable_viewports(1) != 0)
    {
        std::fprintf(stderr, "platform module rejected multi-viewport\n");
        return 1;
    }

    while (glfwWindowShouldClose(window) == GLFW_FALSE)
    {
        glfwPollEvents();

        distimgui_platform_new_frame();
        ImGui::NewFrame();
        ImGui::ShowDemoWindow(nullptr);
        ImGui::Render();

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        distimgui_renderer_render_draw_data(ImGui::GetDrawData());

        // Additional OS windows created by the viewport system.
        distimgui_platform_update_windows();

        glfwSwapBuffers(window);
    }

    distimgui_renderer_shutdown();
    distimgui_platform_shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
