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

#include "dist/distimgui_module.h"
#include "host/distimgui_display_plugin.h"
#include "host/distimgui_host.h"
#include "host/distimgui_plugin.h"
#include "host/distimgui_renderer_plugin.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* How strictly a module is checked when it is opened (ADR 0013).
     *
     * EXACT (default) compares the ABI hash: the module must be built from exactly the same Dear
     * ImGui headers and the same build profile. This is the only policy that guarantees a shared
     * ImGuiContext layout.
     * RANGE checks the module's declared compatibility instead (version range, ABI revision and
     * required features). It accepts a module rebuilt against another supported version; use it in
     * experiments, not in production.
     * ANY skips all checks. Debugging only. */
    typedef enum distimgui_compat_policy
    {
        DISTIMGUI_COMPAT_EXACT = 0,
        DISTIMGUI_COMPAT_RANGE = 1,
        DISTIMGUI_COMPAT_ANY = 2,
    } distimgui_compat_policy;

    /* Reader of DISTIMGUI_COMPAT_POLICY ("exact" / "range" / "any"); EXACT when unset. */
    distimgui_compat_policy distimgui_loader_policy(void);
    void distimgui_loader_set_policy(distimgui_compat_policy policy);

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

    /* Identity of an opened module. Never NULL for a valid handle; the fields are empty when the
     * module exports no distimgui_module_info (a plugin built against the host runtime). */
    const distimgui_module_info* distimgui_loader_module_info(const distimgui_module* module);

    /* Opens the module whose module_id is `module_id`, looking through the shared libraries of
     * `directory` (the current directory when NULL). The file name is not part of the contract:
     * "distimgui.renderer.gl3" finds libimgui_renderer_gl3.dll. */
    distimgui_module* distimgui_loader_open_by_id(const char* directory, const char* module_id);

    /* ------------------------------------------------------------------ isolated plugins */

    typedef struct distimgui_plugin_handle distimgui_plugin_handle;

    /* Identity and state of an isolated plugin (ADR 0018). */
    typedef struct distimgui_plugin_info
    {
        uint32_t struct_size;
        const char* module_id;
        const char* display_name;
        const char* module_version;
        const char* compiler;
        uint32_t isolation;
        uint32_t services_min;
        uint32_t services_max;
        uint32_t state; /* 0 = opened, 1 = initialised, 2 = refused (unsupported or error) */
        const char* last_reason;
        /* Appended fields: trusted plugin marker and recovery status. */
        uint32_t trusted;
        uint32_t disabled_after_error;
        const char* status_text; /* "plugin disabled after error: ..." or "" */
    } distimgui_plugin_info;

    /* Opens an isolated plugin: loads the library, reads distimgui_plugin_export_v1 and checks that
     * its service range covers DISTIMGUI_HOST_SERVICES_VERSION. The ABI hash is not consulted: an
     * isolated plugin does not use the host's headers. NULL on failure; distimgui_loader_error()
     * explains why. */
    distimgui_plugin_handle* distimgui_loader_plugin_open(const char* path);
    void distimgui_loader_plugin_close(distimgui_plugin_handle* plugin);
    const distimgui_plugin_info* distimgui_loader_plugin_info(const distimgui_plugin_handle* plugin);
    /* The plugin's static JSON manifest: what it offers and how it is called. Never NULL. */
    const char* distimgui_loader_plugin_manifest(const distimgui_plugin_handle* plugin);
    /* Calls the plugin's init(). Returns DISTIMGUI_PLUGIN_OK, DISTIMGUI_PLUGIN_UNSUPPORTED (the
     * host cannot run it correctly; *reason says why and the handle stays valid) or
     * DISTIMGUI_PLUGIN_ERROR. The host application decides what to do with an unsupported plugin:
     * normally it logs the reason and keeps running. */
    int32_t distimgui_loader_plugin_init(distimgui_plugin_handle* plugin, const distimgui_host_services* host, const char** reason);
    /* Calls the optional per-frame callback of an initialised plugin. */
    void distimgui_loader_plugin_frame(distimgui_plugin_handle* plugin);
    /* Lifecycle hooks (trusted plugins and any plugin that exports them). Each returns 0 on
     * success and non-zero after catching an exception at the plugin boundary; the plugin is then
     * marked disabled_after_error and the application performs recovery. */
    int32_t distimgui_loader_plugin_begin_frame(distimgui_plugin_handle* plugin);
    int32_t distimgui_loader_plugin_frame_checked(distimgui_plugin_handle* plugin);
    int32_t distimgui_loader_plugin_end_frame(distimgui_plugin_handle* plugin);
    /* Rebinds an initialised trusted plugin to the host's recreated ImGui context without
     * recreating its state. */
    int32_t
    distimgui_loader_plugin_recover(distimgui_plugin_handle* plugin, const distimgui_host_services* host, void* new_context, const char** reason);
    void distimgui_loader_plugin_shutdown(distimgui_plugin_handle* plugin);

    /* ------------------------------------------------------------------ isolated renderer plugins */

    typedef struct distimgui_renderer_plugin_handle distimgui_renderer_plugin_handle;

    /* Opens an isolated renderer plugin (distimgui_renderer_export_v1). The loader checks the
     * service range; the ABI hash is not consulted. NULL on failure. */
    distimgui_renderer_plugin_handle* distimgui_loader_renderer_plugin_open(const char* path);
    int32_t distimgui_loader_renderer_plugin_init(distimgui_renderer_plugin_handle* plugin,
                                                  const distimgui_host_services* host,
                                                  const void* native_params,
                                                  const char** reason);
    void distimgui_loader_renderer_plugin_new_frame(distimgui_renderer_plugin_handle* plugin);
    void distimgui_loader_renderer_plugin_render_draw_data(distimgui_renderer_plugin_handle* plugin, const distimgui_draw_data* draw_data);
    const char* distimgui_loader_renderer_plugin_manifest(const distimgui_renderer_plugin_handle* plugin);
    void distimgui_loader_renderer_plugin_close(distimgui_renderer_plugin_handle* plugin);

    /* ------------------------------------------------------------------ isolated display plugins */

    typedef struct distimgui_display_plugin_handle distimgui_display_plugin_handle;

    /* Opens an isolated display plugin (distimgui_display_export_v1). NULL on failure. */
    distimgui_display_plugin_handle* distimgui_loader_display_plugin_open(const char* path);
    int32_t distimgui_loader_display_plugin_init(distimgui_display_plugin_handle* plugin,
                                                 const distimgui_host_services* host,
                                                 const distimgui_display_plugin_desc* desc,
                                                 const char** reason);
    int32_t distimgui_loader_display_plugin_begin_frame(distimgui_display_plugin_handle* plugin);
    void distimgui_loader_display_plugin_present(distimgui_display_plugin_handle* plugin, const distimgui_draw_data* draw_data);
    void distimgui_loader_display_plugin_size(distimgui_display_plugin_handle* plugin, int32_t* width, int32_t* height);
    const char* distimgui_loader_display_plugin_manifest(const distimgui_display_plugin_handle* plugin);
    void distimgui_loader_display_plugin_close(distimgui_display_plugin_handle* plugin);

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
    int distimgui_loader_platform_handle_message(
        distimgui_platform_handle* platform, void* native_window, unsigned int message, uintptr_t wparam, intptr_t lparam);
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
