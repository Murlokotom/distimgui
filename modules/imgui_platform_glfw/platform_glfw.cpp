#include "imgui.h"

#include "backends/imgui_impl_glfw.h"
#include "dist/distimgui_platform.h"

#include <GLFW/glfw3.h>

extern "C" int distimgui_platform_init(void* native_display, int install_callbacks)
{
    GLFWwindow* window = static_cast<GLFWwindow*>(native_display);
    if (window == nullptr)
    {
        return 1;
    }
    return ImGui_ImplGlfw_InitForOpenGL(window, install_callbacks != 0) ? 0 : 2;
}

extern "C" int distimgui_platform_enable_viewports(int enable)
{
    ImGuiIO& io = ImGui::GetIO();
    if (!io.BackendFlags)
    {
        /* Uninitialised backend: refuse instead of silently doing nothing. */
        return 3;
    }

    if (enable != 0)
    {
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    }
    else
    {
        io.ConfigFlags &= ~ImGuiConfigFlags_ViewportsEnable;
    }
    return 0;
}

extern "C" void distimgui_platform_new_frame(void)
{
    ImGui_ImplGlfw_NewFrame();
}

extern "C" void distimgui_platform_update_windows(void)
{
    if ((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) == 0)
    {
        return;
    }

    GLFWwindow* backup_context = glfwGetCurrentContext();
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
    glfwMakeContextCurrent(backup_context);
}

extern "C" void distimgui_platform_shutdown(void)
{
    ImGui_ImplGlfw_Shutdown();
}
