#pragma once

/**
 * Platform module interface. The platform module owns windowing, input and the
 * multi-viewport lifecycle (ADR 0004), and it owns the window itself (ADR 0008): the application
 * asks the module to create it instead of creating one and passing it in.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_window_desc
    {
        int width;
        int height;
        const char* title;     /* UTF-8, may be null */
        int create_gl_context; /* non-zero when a renderer will need an OpenGL context */
        int visible;           /* 0 = hidden window, for automated runs */
    } distimgui_window_desc;

    /* Creates the application window inside the platform module and makes its GL context current
     * when requested. Returns 0 on success. Follow with distimgui_platform_init(null, 0). */
    int distimgui_platform_window_create(const distimgui_window_desc* description);

    /* Native handle of that window (HWND on Win32), for renderers that need a surface. */
    void* distimgui_platform_native_handle(void);

    /* Creates a Vulkan surface for the window this module owns or was given.
     * `instance` is a VkInstance and `*out_surface` receives a VkSurfaceKHR, both as opaque
     * pointers: the platform module includes Vulkan, the application does not.
     * Returns 0 on success, non-zero when the platform has no window or no Vulkan support. */
    int distimgui_platform_create_vulkan_surface(void* instance, void** out_surface);

    /* Destroys the window created above. The renderer and the context must be shut down first. */
    void distimgui_platform_window_destroy(void);

    /* Pumps OS events. Returns non-zero when the window has been asked to close. */
    int distimgui_platform_poll_events(void);

    /* Presentation primitives for the surface the module owns. */
    void distimgui_platform_make_context_current(void);
    void distimgui_platform_get_framebuffer_size(int* width, int* height);
    void distimgui_platform_swap_buffers(void);

    /* native_display: backend-specific object (e.g. GLFWwindow*), may be null if the module
     * creates its own. install_callbacks: non-zero to let the backend install its callbacks. */
    int distimgui_platform_init(void* native_display, int install_callbacks);

    /* Enables or disables multi-viewport. Must return non-zero if the module cannot honour the
     * request, instead of silently ignoring it. */
    int distimgui_platform_enable_viewports(int enable);

    void distimgui_platform_new_frame(void);

    /* Platform-specific message pump hook. Windows/Win32: pass the WndProc arguments and return
     * non-zero when the message was consumed by Dear ImGui. Other platforms: return 0. */
    int distimgui_platform_handle_message(void* native_window, unsigned int message, uintptr_t wparam, intptr_t lparam);

    /* Pump for additional OS windows: must be a no-op when viewports are disabled. */
    void distimgui_platform_update_windows(void);

    /* Switches the platform window between windowed and fullscreen. The windowed position and size
     * are saved when entering fullscreen and restored when leaving it. Returns 0 on success. */
    int distimgui_platform_set_fullscreen(int fullscreen);
    int distimgui_platform_is_fullscreen(void);

    void distimgui_platform_shutdown(void);

#ifdef __cplusplus
}
#endif
