#include "imgui.h"

#include "backends/imgui_impl_glfw.h"
#include "dist/distimgui_platform.h"

#if defined(DISTIMGUI_HAVE_VULKAN)
#include <vulkan/vulkan.h>
#endif
#include <GLFW/glfw3.h>

#if defined(_WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

namespace
{
GLFWwindow* g_owned_window = nullptr;
bool g_owns_glfw = false;
}  // namespace

extern "C" int distimgui_platform_init(void* native_display, int install_callbacks)
{
    GLFWwindow* window = static_cast<GLFWwindow*>(native_display);
    if (window == nullptr)
    {
        window = g_owned_window;  // window created by this module (ADR 0008)
    }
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

extern "C" int distimgui_platform_handle_message(void* native_window, unsigned int message, uintptr_t wparam, intptr_t lparam)
{
    // GLFW delivers input through callbacks, not through a window procedure.
    (void)native_window;
    (void)message;
    (void)wparam;
    (void)lparam;
    return 0;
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
// --- window ownership (ADR 0008) -------------------------------------------------------------

extern "C" int distimgui_platform_window_create(const distimgui_window_desc* description)
{
    if (g_owned_window != nullptr)
    {
        return 1;
    }

    const int width = description != nullptr && description->width > 0 ? description->width : 1280;
    const int height = description != nullptr && description->height > 0 ? description->height : 720;
    const char* title = description != nullptr && description->title != nullptr ? description->title : "distributed_imgui";

    if (glfwInit() == GLFW_FALSE)
    {
        return 2;
    }
    g_owns_glfw = true;

    if (description != nullptr && description->create_gl_context != 0)
    {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    }
    else
    {
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    }

    if (description != nullptr && description->visible == 0)
    {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }

    g_owned_window = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (g_owned_window == nullptr)
    {
        glfwTerminate();
        g_owns_glfw = false;
        return 3;
    }

    if (description == nullptr || description->create_gl_context != 0)
    {
        glfwMakeContextCurrent(g_owned_window);
        glfwSwapInterval(1);
    }
    return 0;
}

extern "C" int distimgui_platform_create_vulkan_surface(void* instance, void** out_surface)
{
#if defined(DISTIMGUI_HAVE_VULKAN)
    if (g_owned_window == nullptr || instance == nullptr || out_surface == nullptr)
    {
        return 1;
    }
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (glfwCreateWindowSurface(reinterpret_cast<VkInstance>(instance), g_owned_window, nullptr, &surface) != VK_SUCCESS)
    {
        return 2;
    }
    *out_surface = reinterpret_cast<void*>(surface);
    return 0;
#else
    (void)instance;
    (void)out_surface;
    return 3;
#endif
}

extern "C" void* distimgui_platform_native_handle(void)
{
    if (g_owned_window == nullptr)
    {
        return nullptr;
    }
#if defined(_WIN32)
    return glfwGetWin32Window(g_owned_window);
#else
    return g_owned_window;
#endif
}

extern "C" void distimgui_platform_window_destroy(void)
{
    if (g_owned_window != nullptr)
    {
        glfwDestroyWindow(g_owned_window);
        g_owned_window = nullptr;
    }
    if (g_owns_glfw)
    {
        glfwTerminate();
        g_owns_glfw = false;
    }
}
extern "C" int distimgui_platform_poll_events(void)
{
    glfwPollEvents();
    return g_owned_window != nullptr && glfwWindowShouldClose(g_owned_window) != 0 ? 1 : 0;
}

extern "C" void distimgui_platform_make_context_current(void)
{
    if (g_owned_window != nullptr)
    {
        glfwMakeContextCurrent(g_owned_window);
    }
}

extern "C" void distimgui_platform_get_framebuffer_size(int* width, int* height)
{
    int w = 0;
    int h = 0;
    if (g_owned_window != nullptr)
    {
        glfwGetFramebufferSize(g_owned_window, &w, &h);
    }
    if (width != nullptr)
    {
        *width = w;
    }
    if (height != nullptr)
    {
        *height = h;
    }
}

extern "C" void distimgui_platform_swap_buffers(void)
{
    if (g_owned_window != nullptr)
    {
        glfwSwapBuffers(g_owned_window);
    }
}