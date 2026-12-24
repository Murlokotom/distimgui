#include "imgui.h"

#include "backends/imgui_impl_win32.h"
#include "dist/distimgui_platform.h"

#include <windows.h>

#if defined(DISTIMGUI_HAVE_VULKAN)
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>
#endif

namespace
{
HWND g_window = nullptr;
}

// Upstream keeps this declaration inside an '#if 0' block on purpose (to avoid pulling <windows.h>
// into the header); the host is expected to declare it. We do that here, once.
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

extern "C" int distimgui_platform_init(void* native_display, int install_callbacks)
{
    if (native_display == nullptr)
    {
        return 1;
    }
    // The Win32 backend does not install callbacks itself: the host forwards its window messages
    // through distimgui_platform_handle_message(). The parameter is accepted for interface parity.
    (void)install_callbacks;
    g_window = static_cast<HWND>(native_display);
    return ImGui_ImplWin32_Init(native_display) ? 0 : 2;
}

extern "C" int distimgui_platform_enable_viewports(int enable)
{
    ImGuiIO& io = ImGui::GetIO();
    if (!io.BackendFlags)
    {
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
    ImGui_ImplWin32_NewFrame();
}

extern "C" int distimgui_platform_handle_message(void* native_window, unsigned int message, uintptr_t wparam, intptr_t lparam)
{
    return ImGui_ImplWin32_WndProcHandler(
               static_cast<HWND>(native_window), static_cast<UINT>(message), static_cast<WPARAM>(wparam), static_cast<LPARAM>(lparam))
             ? 1
             : 0;
}

extern "C" void distimgui_platform_update_windows(void)
{
    if ((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) == 0)
    {
        return;
    }
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
}

extern "C" void distimgui_platform_shutdown(void)
{
    ImGui_ImplWin32_Shutdown();
}
// The Win32 module consumes an existing HWND; window creation is implemented by backends that own
// a windowing library (GLFW). Declared in the contract so every platform module links the same
// surface (ADR 0008).
extern "C" int distimgui_platform_window_create(const distimgui_window_desc* description)
{
    (void)description;
    return 1;
}

extern "C" void* distimgui_platform_native_handle(void)
{
    return g_window;
}

extern "C" int distimgui_platform_create_vulkan_surface(void* instance, void** out_surface)
{
#if defined(DISTIMGUI_HAVE_VULKAN)
    if (g_window == nullptr || instance == nullptr || out_surface == nullptr)
    {
        return 1;
    }
    VkWin32SurfaceCreateInfoKHR create_info = {};
    create_info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    create_info.hinstance = GetModuleHandleW(nullptr);
    create_info.hwnd = g_window;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (vkCreateWin32SurfaceKHR(reinterpret_cast<VkInstance>(instance), &create_info, nullptr, &surface) != VK_SUCCESS)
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

extern "C" void distimgui_platform_window_destroy(void) {}
extern "C" int distimgui_platform_poll_events(void)
{
    return 0;  // the host owns its message loop
}

extern "C" void distimgui_platform_make_context_current(void) {}

extern "C" void distimgui_platform_get_framebuffer_size(int* width, int* height)
{
    if (width != nullptr)
    {
        *width = 0;
    }
    if (height != nullptr)
    {
        *height = 0;
    }
}

extern "C" void distimgui_platform_swap_buffers(void) {}