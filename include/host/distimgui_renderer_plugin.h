#pragma once

/**
 * Isolated renderer plugin contract (ADR 0018, doc/16).
 *
 * A renderer plugin owns the graphics API (OpenGL, Direct3D, Vulkan) and draws a frame given as the
 * C mirror in host/distimgui_draw_data.h. It is loaded with LoadLibrary/dlopen, exports one symbol,
 * DISTIMGUI_RENDERER_EXPORT_SYMBOL, and imports nothing from the host.
 *
 * The plugin includes no Dear ImGui header. It receives the host services table for logging and
 * capabilities and the opaque native device object from the application (for OpenGL the context is
 * simply current on the calling thread and `native_params` may be null).
 */

#include "host/distimgui_draw_data.h"
#include "host/distimgui_host.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define DISTIMGUI_RENDERER_EXPORT_VERSION 1u
#define DISTIMGUI_RENDERER_EXPORT_SYMBOL "distimgui_renderer_export_v1"

    typedef struct distimgui_renderer_plugin
    {
        uint32_t struct_size;
        uint32_t isolation; /* DISTIMGUI_PLUGIN_ISOLATION_C_ABI */
        uint32_t services_min;
        uint32_t services_max;
        const char* module_id;
        const char* display_name;
        const char* module_version;
        const char* compiler;
        /* native_params is application-defined (borrowed for the call only). */
        int32_t (*init)(const distimgui_host_services* host, const void* native_params, void** out_state, const char** out_reason);
        void (*shutdown)(void* state);
        void (*new_frame)(void* state);
        /* Draws the frame into the current render target. Texture updates in draw_data must be
         * applied before the commands that use them. */
        void (*render_draw_data)(void* state, const distimgui_draw_data* draw_data);
        const char* (*manifest_json)(void);
    } distimgui_renderer_plugin;

#ifdef __cplusplus
}
#endif
