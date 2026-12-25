#pragma once

/**
 * Isolated display plugin contract (ADR 0018, doc/16, stage D).
 *
 * A display plugin owns the window, the input events and the graphics context and renderer. It
 * includes no Dear ImGui header and imports nothing from the host: it feeds input through the
 * host's `io_*` services, and the host gives it the C frame mirror to present.
 *
 * The frame protocol is explicit, so the application keeps control of Dear ImGui:
 *
 *     display->begin_frame()                 events + input + context current, non-zero = close
 *     ImGui::NewFrame(); UI; ImGui::Render()
 *     capture_frame(&mirror)
 *     display->present(&mirror)              draw + swap + tell the host textures are done
 */

#include "host/distimgui_draw_data.h"
#include "host/distimgui_host.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define DISTIMGUI_DISPLAY_EXPORT_VERSION 1u
#define DISTIMGUI_DISPLAY_EXPORT_SYMBOL "distimgui_display_export_v1"

    typedef struct distimgui_display_plugin_desc
    {
        uint32_t struct_size;
        int32_t width;
        int32_t height;
        const char* title; /* borrowed for the init call only */
        int32_t visible;
        int32_t reserved;
    } distimgui_display_plugin_desc;

    typedef struct distimgui_display_plugin
    {
        uint32_t struct_size;
        uint32_t isolation; /* DISTIMGUI_PLUGIN_ISOLATION_C_ABI */
        uint32_t services_min;
        uint32_t services_max;
        const char* module_id;
        const char* display_name;
        const char* module_version;
        const char* compiler;
        int32_t (*init)(const distimgui_host_services* host, const distimgui_display_plugin_desc* desc, void** out_state, const char** out_reason);
        void (*shutdown)(void* state);
        /* Pumps OS events, feeds input through host->io_*, makes the graphics context current.
         * Returns 0 to continue, non-zero when the window should close. */
        int32_t (*begin_frame)(void* state);
        /* Renders the mirror and presents it. */
        void (*present)(void* state, const distimgui_draw_data* draw_data);
        void (*size)(void* state, int32_t* width, int32_t* height);
        const char* (*manifest_json)(void);
    } distimgui_display_plugin;

#ifdef __cplusplus
}
#endif
