#pragma once

/**
 * Module loader helpers (ADR 0009).
 *
 * Every function here replaces a hand-written LoadLibrary/GetProcAddress sequence: the loader opens
 * the library, verifies the ABI hash against this build, resolves the module's entry points and
 * hands back an opaque handle. Closing a handle releases the library.
 *
 * Handles are per kind of module, because each kind has its own entry points.
 *
 * Return convention: an "open" function returns NULL on failure; ask distimgui_loader_error() for
 * the reason. Other functions return 0 on success and non-zero on failure.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_module distimgui_module;
    typedef struct distimgui_fonts distimgui_fonts;
    typedef struct distimgui_plot distimgui_plot;
    typedef struct distimgui_renderer_handle distimgui_renderer_handle;
    typedef struct distimgui_platform_handle distimgui_platform_handle;

    /* Last error message of this thread, never NULL. */
    const char* distimgui_loader_error(void);

    /* ------------------------------------------------------------------ generic */

    /* Opens any module and verifies its ABI hash. */
    distimgui_module* distimgui_loader_open(const char* path);
    void distimgui_loader_close(distimgui_module* module);

    /* Raw symbol lookup, for cases the typed handles below do not cover. */
    void* distimgui_loader_symbol(const distimgui_module* module, const char* name);

    /* ------------------------------------------------------------------ fonts */

    /* Opens a font module (imgui_fonts_stb / imgui_fonts_freetype). */
    distimgui_fonts* distimgui_loader_fonts_open(const char* path);
    /* Installs its rasterizer on the current context. 0 on success. */
    int distimgui_loader_fonts_apply(distimgui_fonts* fonts);
    /* "imgui_fonts_stb" */
    const char* distimgui_loader_fonts_name(const distimgui_fonts* fonts);
    /* "stb_truetype" or "freetype" */
    const char* distimgui_loader_fonts_rasterizer(const distimgui_fonts* fonts);
    void distimgui_loader_fonts_close(distimgui_fonts* fonts);

    /* ------------------------------------------------------------------ plot */

    /* Opens ImPlot or ImPlot3D; the kind is detected from the exported functions. */
    distimgui_plot* distimgui_loader_plot_open(const char* path);
    /* "implot" or "implot3d" */
    const char* distimgui_loader_plot_kind(const distimgui_plot* plot);
    /* "1.1" / "0.5" */
    const char* distimgui_loader_plot_version(const distimgui_plot* plot);
    int distimgui_loader_plot_init(distimgui_plot* plot);
    void distimgui_loader_plot_shutdown(distimgui_plot* plot);
    /* Shows the module's demo window when show != 0. */
    void distimgui_loader_plot_demo(distimgui_plot* plot, int show);
    void distimgui_loader_plot_close(distimgui_plot* plot);

    /* ------------------------------------------------------------------ renderer */

    /* Opens a renderer module (gl3 / dx11 / null). */
    distimgui_renderer_handle* distimgui_loader_renderer_open(const char* path);
    /* native_params: NULL for OpenGL, distimgui_dx11_init* for Direct3D 11. */
    int distimgui_loader_renderer_init(distimgui_renderer_handle* renderer, void* native_params);
    void distimgui_loader_renderer_new_frame(distimgui_renderer_handle* renderer);
    /* draw_data: ImDrawData* */
    void distimgui_loader_renderer_render_draw_data(distimgui_renderer_handle* renderer, void* draw_data);
    void distimgui_loader_renderer_shutdown(distimgui_renderer_handle* renderer);
    void distimgui_loader_renderer_close(distimgui_renderer_handle* renderer);

    /* ------------------------------------------------------------------ platform */

    /* Opens a platform module (glfw / win32). */
    distimgui_platform_handle* distimgui_loader_platform_open(const char* path);
    int distimgui_loader_platform_init(distimgui_platform_handle* platform, void* native_display, int install_callbacks);
    int distimgui_loader_platform_enable_viewports(distimgui_platform_handle* platform, int enable);
    void distimgui_loader_platform_new_frame(distimgui_platform_handle* platform);
    void distimgui_loader_platform_update_windows(distimgui_platform_handle* platform);
    int distimgui_loader_platform_handle_message(distimgui_platform_handle* platform, void* native_window,
                                                 unsigned int message, uintptr_t wparam, intptr_t lparam);
    int distimgui_loader_platform_window_create(distimgui_platform_handle* platform, void* description);
    void* distimgui_loader_platform_native_handle(distimgui_platform_handle* platform);
    int distimgui_loader_platform_poll_events(distimgui_platform_handle* platform);
    void distimgui_loader_platform_make_context_current(distimgui_platform_handle* platform);
    void distimgui_loader_platform_get_framebuffer_size(distimgui_platform_handle* platform, int* width, int* height);
    void distimgui_loader_platform_swap_buffers(distimgui_platform_handle* platform);
    void distimgui_loader_platform_window_destroy(distimgui_platform_handle* platform);
    void distimgui_loader_platform_shutdown(distimgui_platform_handle* platform);
    void distimgui_loader_platform_close(distimgui_platform_handle* platform);

#ifdef __cplusplus
}
#endif
