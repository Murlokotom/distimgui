#pragma once

/**
 * What an isolated plugin exports (ADR 0018, doc/16-plugin-isolation.md).
 *
 * A plugin shared library exports exactly one well-known symbol, DISTIMGUI_PLUGIN_EXPORT_SYMBOL,
 * returning a static `distimgui_plugin_export`. The loader finds it with dlsym/GetProcAddress and
 * decides from the descriptor whether the plugin is compatible with this host.
 *
 * Two isolation classes use this descriptor:
 *   - C_ABI (ADR 0018): the plugin imports no host symbol, includes no Dear ImGui header and talks
 *     through the C host services/UI tunnel; its CRT and compiler are its own business;
 *   - TRUSTED_IMGUI (ADR 0023): the plugin still imports no host symbol, but compiles the host's
 *     exact imgui.h/imgui_internal.h copies and calls every IMGUI_API function through the
 *     generated function table (host/distimgui_imgui_function_table.h). Its imgui_abi() probe must
 *     match the host layout, imconfig and GCC/Clang compiler family on load.
 *
 * The descriptor is append-only: older plugins have a smaller struct_size and appended fields are
 * ignored for them.
 *
 * The plugin reports what it offers in two ways:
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

    struct distimgui_imgui_abi;

#define DISTIMGUI_PLUGIN_EXPORT_VERSION 1u
#define DISTIMGUI_PLUGIN_EXPORT_SYMBOL "distimgui_plugin_export_v1"

/* isolation field */
#define DISTIMGUI_PLUGIN_ISOLATION_C_ABI 1u
/* Trusted Dear ImGui plugin: compiles exact host imgui.h/imgui_internal.h copies, calls the host
 * through the generated function table and must pass the layout/imconfig/compiler-family ABI
 * check on load (host/distimgui_imgui_abi.h, ADR 0023). */
#define DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI 2u

#define DISTIMGUI_PLUGIN_FLAG_TRUSTED 1u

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

        /* ------------------------------------------------------------------ appended fields
         * Fields below were added after the v1 descriptor. Older plugins have a smaller
         * struct_size and their missing fields are treated as null. */
        uint32_t flags; /* DISTIMGUI_PLUGIN_FLAG_* */
        uint32_t reserved;
        /* Trusted plugin only: returns the plugin's compiled ABI probe (distimgui_imgui_abi.h).
         * The loader compares it with the host before init(). */
        const struct distimgui_imgui_abi* (*imgui_abi)(void);
        /* Lifecycle hooks (optional, may be null): after a successful init(), before shutdown(),
         * around the host frame (begin_frame before frame, end_frame after frame). */
        void (*after_load)(void* state);
        void (*before_unload)(void* state);
        void (*begin_frame)(void* state);
        void (*end_frame)(void* state);
        /* Trusted plugins: called after the host recreated its ImGui context. The plugin keeps its
         * state and rebinds its private GImGui to the new context through `host`. */
        int32_t (*recover)(void* state, const distimgui_host_services* host, void* new_context, const char** out_reason);
    } distimgui_plugin_export;

#ifdef __cplusplus
}
#endif
