#pragma once

/**
 * What an isolated plugin exports (ADR 0018, doc/16-plugin-isolation.md).
 *
 * A plugin shared library exports exactly one well-known symbol, DISTIMGUI_PLUGIN_EXPORT_SYMBOL,
 * returning a static `distimgui_plugin_export`. The loader finds it with dlsym/GetProcAddress and
 * decides from the descriptor whether the plugin is compatible with this host.
 *
 * The plugin is expected to report what it offers in two ways:
 *   - `manifest_json()`: a static UTF-8 JSON document describing the module, its widgets and their
 *     call formats. A host without the plugin's headers can parse it, list what the plugin does
 *     and render help, without linking anything.
 *   - the tunnel table it registers through host->tunnel_register: the binary, callable form of the
 *     same information.
 *
 * Isolation rules (enforced by the build and checked by the tests):
 *   - the plugin does not import a single symbol from the host or from distimgui;
 *   - the plugin includes no Dear ImGui header and links no Dear ImGui library;
 *   - the plugin uses only this header, host/distimgui_host.h and tunnel/distimgui_tunnel.h;
 *   - its own CRT, static or shared, is its business, because nothing allocated on one side is
 *     freed on the other.
 */

#include "host/distimgui_host.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define DISTIMGUI_PLUGIN_EXPORT_VERSION 1u
#define DISTIMGUI_PLUGIN_EXPORT_SYMBOL "distimgui_plugin_export_v1"

/* isolation field */
#define DISTIMGUI_PLUGIN_ISOLATION_C_ABI 1u

/* init() result codes */
#define DISTIMGUI_PLUGIN_OK 0
#define DISTIMGUI_PLUGIN_ERROR 1
#define DISTIMGUI_PLUGIN_UNSUPPORTED 2 /* this host cannot run the plugin; reason explains why */

    /* state passed between calls; owned by the plugin heap */
    typedef struct distimgui_plugin_export
    {
        uint32_t struct_size;
        uint32_t isolation; /* DISTIMGUI_PLUGIN_ISOLATION_C_ABI */
        uint32_t services_min;
        uint32_t services_max;
        const char* module_id; /* "acme.gauge" */
        const char* display_name;
        const char* module_version;
        const char* compiler; /* "clang 23.1.5", "msvc 19.40", ... */
        /* Called with the host services table. Must check get_render_caps() and return
         * DISTIMGUI_PLUGIN_UNSUPPORTED with a static string in *out_reason when it cannot work
         * correctly; it must not register anything before that check. */
        int32_t (*init)(const distimgui_host_services* host, void** out_state, const char** out_reason);
        void (*shutdown)(void* state);
        /* Optional (may be null): called by the host once per frame between NewFrame and Render. */
        void (*frame)(void* state);
        /* Static JSON document, valid for the lifetime of the module; never null. */
        const char* (*manifest_json)(void);
    } distimgui_plugin_export;

#ifdef __cplusplus
}
#endif
