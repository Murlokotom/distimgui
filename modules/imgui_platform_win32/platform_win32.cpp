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
bool g_is_fullscreen = false;
RECT g_windowed_rect = {};
LONG_PTR g_windowed_style = 0;
LONG_PTR g_windowed_ex_style = 0;
}  // namespace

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
    g_is_fullscreen = false;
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

extern "C" int distimgui_platform_set_fullscreen(int fullscreen)
{
    if (g_window == nullptr || IsWindow(g_window) == 0)
    {
        return 1;
    }
    const bool want_fullscreen = fullscreen != 0;
    if (want_fullscreen == g_is_fullscreen)
    {
        return 0;
    }
    if (want_fullscreen)
    {
        GetWindowRect(g_window, &g_windowed_rect);
        g_windowed_style = GetWindowLongPtrW(g_window, GWL_STYLE);
        g_windowed_ex_style = GetWindowLongPtrW(g_window, GWL_EXSTYLE);
        HMONITOR monitor = MonitorFromWindow(g_window, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info = {};
        info.cbSize = sizeof(info);
        if (monitor == nullptr || GetMonitorInfoW(monitor, &info) == 0)
        {
            return 2;
        }
        const LONG_PTR fullscreen_style =
            (g_windowed_style & ~static_cast<LONG_PTR>(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU)) | WS_POPUP;
        SetWindowLongPtrW(g_window, GWL_STYLE, fullscreen_style);
        SetWindowLongPtrW(
            g_window,
            GWL_EXSTYLE,
            (g_windowed_ex_style & ~static_cast<LONG_PTR>(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE | WS_EX_WINDOWEDGE)) |
                WS_EX_APPWINDOW);
        SetWindowPos(g_window,
                     HWND_TOP,
                     info.rcMonitor.left,
                     info.rcMonitor.top,
                     info.rcMonitor.right - info.rcMonitor.left,
                     info.rcMonitor.bottom - info.rcMonitor.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        g_is_fullscreen = true;
    }
    else
    {
        SetWindowLongPtrW(g_window, GWL_STYLE, g_windowed_style);
        SetWindowLongPtrW(g_window, GWL_EXSTYLE, g_windowed_ex_style);
        SetWindowPos(g_window,
                     HWND_TOP,
                     g_windowed_rect.left,
                     g_windowed_rect.top,
                     g_windowed_rect.right - g_windowed_rect.left,
                     g_windowed_rect.bottom - g_windowed_rect.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        g_is_fullscreen = false;
    }
    return 0;
}

extern "C" int distimgui_platform_is_fullscreen(void)
{
    return g_is_fullscreen ? 1 : 0;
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