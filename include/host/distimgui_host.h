#pragma once

/**
 * Host services for isolated plugins (ADR 0018/0023, doc/16-plugin-isolation.md).
 *
 * These are the C-ABI services: the plugin does not link Dear ImGui or the runtime, and everything
 * it may do to the host goes through this table, filled by the host and passed to init().
 * Trusted Dear ImGui plugins (isolation = TRUSTED_IMGUI) additionally receive the real
 * ImGuiContext* and the generated C++ function table in version 7; see ADR 0023.
 *
 * The header is C, uses fixed-width types only and contains no Dear ImGui type. Rules that the
 * table implies:
 *
 *   - memory: the plugin allocates in its own heap; nothing allocated on one side is freed on the
 *     other. `alloc`/`free` here are the *host's* heap for buffers the host will keep or free.
 *   - strings and buffers passed to the plugin are borrowed for the duration of the call; the
 *     plugin copies them if it needs to keep them.
 *   - a plugin draws only through these calls; it never touches the host's draw lists directly.
 *   - C-ABI functions return status codes; no exception or C++ object crosses that boundary.
 *     Trusted function-table calls keep their real C++ signatures and are wrapped with catch(...)
 *     by the loader.
 *
 * Versioning: the struct has `struct_size` and `version`. A plugin declares the range it accepts
 * (`services_min`..`services_max` in its export descriptor); the loader refuses a mismatch.
 * Version 7 appends trusted ImGui context/table/ABI/bind fields (host/distimgui_plugin.h). */

#include "dist/distimgui_render_caps.h"
#include "tunnel/distimgui_tunnel.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* Version of the table below. Bump on any change to an existing field's meaning or signature; new
     * fields are appended and covered by struct_size. Version 5 appends `ui`, the UI tunnel for
     * third-party widget plugins (host/distimgui_ui_tunnel.h); version 6 appends the nested module
     * host; version 7 appends trusted Dear ImGui plugin binding (ADR 0023). */
    struct distimgui_ui_tunnel;
    struct distimgui_imgui_abi;
#define DISTIMGUI_HOST_SERVICES_VERSION 7u

    typedef struct distimgui_texture_desc
    {
        uint32_t struct_size;
        uint32_t width;
        uint32_t height;
        uint32_t format;      /* DISTIMGUI_TEXTURE_* */
        const void* pixels;   /* borrowed for this call; copied by the host */
        uint32_t pixels_size; /* bytes; must equal width * height * bytes per pixel */
    } distimgui_texture_desc;

    /* Opaque handle to a texture created through the host. 0 is never a valid texture. */
    typedef uint64_t distimgui_texture_id;

    /* A vertex for draw_mesh: the same 20-byte layout as distimgui_draw_vert / ImDrawVert. */
    typedef struct distimgui_mesh_vertex
    {
        float pos[2];
        float uv[2];
        uint32_t color; /* RGBA8, alpha in the top byte */
    } distimgui_mesh_vertex;

    /* Input snapshot for widget plugins that run their own UI logic (added in services version 4).
     * Keys are indexed from DISTIMGUI_INPUT_KEY_BASE (the Dear ImGui ImGuiKey_NamedKey_BEGIN value);
     * the plugin and the host are built against the same Dear ImGui version, so key values match. */
#define DISTIMGUI_INPUT_KEY_BASE 512u
#define DISTIMGUI_INPUT_KEY_COUNT 256u
#define DISTIMGUI_INPUT_TEXT_MAX 256u

    typedef struct distimgui_input_state
    {
        uint32_t struct_size;
        int32_t focused;
        int32_t config_macosx_behaviors;
        float display_size[2];
        float framebuffer_scale[2];
        float delta_time;
        float time;
        int32_t has_mouse;
        float mouse_x;
        float mouse_y;
        int32_t mouse_down[3];
        float mouse_wheel;
        float mouse_wheel_h;
        int32_t key_down[DISTIMGUI_INPUT_KEY_COUNT];
        uint32_t text_length;
        char text[DISTIMGUI_INPUT_TEXT_MAX]; /* UTF-8 characters queued this frame */
    } distimgui_input_state;

    /* Levels for the log service: 0 = debug, 1 = info, 2 = warning, 3 = error. */
    typedef void (*distimgui_host_log_fn)(void* user, int32_t level, const char* text, uint32_t len);

    typedef struct distimgui_host_services
    {
        uint32_t struct_size;
        uint32_t version;
        void* user; /* host context, passed back to every function */

        /* ------------------------------------------------------------------ memory of the host */

        void* (*alloc)(void* user, uint32_t size, uint32_t alignment);
        void (*free)(void* user, void* ptr);
        void (*log)(void* user, int32_t level, const char* text, uint32_t len);

        /* ------------------------------------------------------------------ tunnel */

        /* Publishes the plugin's widget table under `module`; the host calls it by name through the
         * tunnel. Returns 0 on success. */
        int32_t (*tunnel_register)(void* user, const char* module, const distimgui_tunnel_entry* entries, uint32_t count);

        /* ------------------------------------------------------------------ renderer capabilities */

        void (*get_render_caps)(void* user, distimgui_render_caps* out_caps);

        /* ------------------------------------------------------------------ widget host */

        /* An invisible button: advances the layout cursor and reports interaction. Any output pointer
         * may be null. Returns the same value as *clicked. */
        int32_t (*invisible_button)(void* user, const char* id, float width, float height, int32_t* hovered, int32_t* held, int32_t* clicked);
        int32_t (*is_item_hovered)(void* user);
        int32_t (*is_item_active)(void* user);
        void (*get_cursor_screen_pos)(void* user, float* x, float* y);
        void (*get_content_region_avail)(void* user, float* width, float* height);
        void (*calc_text_size)(void* user, const char* text, uint32_t len, float* width, float* height);
        float (*get_frame_height)(void* user);
        uint32_t (*color_u32)(void* user, const float rgba[4]);
        /* Reserves layout space without interaction. */
        void (*dummy)(void* user, float width, float height);

        /* ------------------------------------------------------------------ draw list of the current window */

        void (*draw_rect_filled)(void* user, float x0, float y0, float x1, float y1, uint32_t col, float rounding);
        void (*draw_rect_filled_multi_color)(
            void* user, float x0, float y0, float x1, float y1, uint32_t col_tl, uint32_t col_tr, uint32_t col_br, uint32_t col_bl);
        void (*draw_rect)(void* user, float x0, float y0, float x1, float y1, uint32_t col, float rounding, float thickness);
        void (*draw_line)(void* user, float x0, float y0, float x1, float y1, uint32_t col, float thickness);
        void (*draw_circle_filled)(void* user, float cx, float cy, float radius, uint32_t col, int32_t segments);
        /* `text` need not be NUL-terminated: `len` bytes are drawn. */
        void (*draw_text)(void* user, float x, float y, uint32_t col, const char* text, uint32_t len);
        void (*draw_path_arc_to)(void* user, float cx, float cy, float radius, float a_min, float a_max, int32_t segments);
        void (*draw_path_stroke)(void* user, uint32_t col, int32_t flags, float thickness);
        void (*push_clip_rect)(void* user, float x0, float y0, float x1, float y1, int32_t intersect_with_current);
        void (*pop_clip_rect)(void* user);

        /* ------------------------------------------------------------------ textures owned by the host */

        /* Creates a texture from RGBA32 or Alpha8 pixels. The host hands it to the renderer in whatever
         * format the backend needs; the plugin never sees GL/D3D/Vulkan handles for it. Returns 0 on
         * success, non-zero when the format or the size is not supported (caps are the contract). */
        int32_t (*texture_create)(void* user, const distimgui_texture_desc* desc, distimgui_texture_id* out_id);
        /* Replaces the pixels of a texture created by texture_create. */
        int32_t (*texture_update)(void* user, distimgui_texture_id texture, const void* pixels, uint32_t pixels_size);
        /* Releases the texture. The id is invalid afterwards; drawing with it is ignored. */
        void (*texture_destroy)(void* user, distimgui_texture_id texture);
        /* Draws a texture created by texture_create with the given UV rectangle. */
        void (*draw_image)(void* user,
                           distimgui_texture_id texture,
                           float x0,
                           float y0,
                           float x1,
                           float y1,
                           float u0,
                           float v0,
                           float u1,
                           float v1,
                           uint32_t tint_col);

        /* ------------------------------------------------------------------ input, for display plugins */

        void (*io_add_mouse_pos)(void* user, float x, float y);
        void (*io_add_mouse_button)(void* user, int32_t button, int32_t down);
        void (*io_add_mouse_wheel)(void* user, float wheel_x, float wheel_y);
        /* key: an ImGuiKey value obtained from key_from_name(); down: 0 or 1. */
        void (*io_add_key)(void* user, int32_t key, int32_t down);
        /* Maps a platform-neutral key name ("A", "Enter", "LeftArrow", "F5", ...) to the host's key
         * value, so a display plugin never needs Dear ImGui's key enum. Returns 0 for an unknown name. */
        int32_t (*key_from_name)(void* user, const char* name);
        /* UTF-8 text typed by the user. */
        void (*io_add_input_chars)(void* user, const char* utf8, uint32_t len);
        void (*io_set_display_size)(void* user, float width, float height);
        /* Tells the host that the texture updates of the last captured frame were applied (a renderer
         * that is a display plugin calls this after drawing). */
        void (*textures_processed)(void* user);
        /* Logical size (io_set_display_size) times this scale gives the framebuffer size. Added in
         * services version 3; a plugin checks host->version before calling it. */
        void (*io_set_framebuffer_scale)(void* user, float scale_x, float scale_y);

        /* ------------------------------------------------------------------ services version 4 */

        /* Snapshot of the host's input and display state for the current frame. Added in services
         * version 4; a plugin checks host->version >= 4 before calling it. */
        void (*io_get_state)(void* user, distimgui_input_state* out);
        /* Clipboard as UTF-8: get copies up to capacity bytes and returns the full length, set
         * replaces the host's clipboard text. */
        uint32_t (*io_get_clipboard)(void* user, char* buffer, uint32_t capacity);
        void (*io_set_clipboard)(void* user, const char* text);
        /* Appends a triangle mesh to the host's current window draw list using a texture created by
         * texture_create. Positions are in the host's screen coordinates, indices are 32-bit and
         * local to the mesh, clip_rect is x0,y0,x1,y1 (null keeps the current clip). Returns 0 on
         * success. Added in services version 4. */
        int32_t (*draw_mesh)(void* user,
                             const distimgui_mesh_vertex* verts,
                             uint32_t vertex_count,
                             const uint32_t* indices,
                             uint32_t index_count,
                             distimgui_texture_id texture,
                             const float clip_rect[4]);

        /* ------------------------------------------------------------------ services version 5 */

        /* UI tunnel: runs the Dear ImGui operations of a third-party widget plugin on the host's
         * context (host/distimgui_ui_tunnel.h). Null in a host without version 5. */
        const struct distimgui_ui_tunnel* ui;

        /* ------------------------------------------------------------------ services version 6 */

        /* Isolated plugin loading and call-by-name from inside another plugin. A host without
         * IPLUGIN support leaves these pointers null. plugin_open() opens the library, checks its
         * ABI/services contract and runs its init() with the host's services table. The returned
         * handle is opaque and stays owned by the host. plugin_call()/plugin_describe() address
         * functions registered by the loaded plugin in the host widget-tunnel registry. */
        void* (*plugin_open)(void* user, const char* path, const char** out_reason);
        void (*plugin_close)(void* user, void* plugin);
        const char* (*plugin_module_id)(void* user, void* plugin);
        const char* (*plugin_manifest)(void* user, void* plugin);
        int32_t (*plugin_call)(void* user, void* plugin, const char* module, const char* function, distimgui_arg* args, uint32_t count, int* result);
        int32_t (*plugin_describe)(void* user, void* plugin, const char* module, const char* function, distimgui_signature* out);

        /* ------------------------------------------------------------------ services version 7 */

        /* Trusted Dear ImGui plugin support (ADR 0023). `imgui_context` is the one host
         * ImGuiContext*; `imgui_function_table` is the generated table of every IMGUI_API function
         * (host/distimgui_imgui_function_table.h). `imgui_abi` describes the host's exact layout.
         * The function table type is C++; a plugin casts it to its generated table type. */
        void* imgui_context;
        const void* imgui_function_table;
        const struct distimgui_imgui_abi* imgui_abi;
        /* Validates that `context` is the host's current ImGui context. Returns 0 on success. */
        int32_t (*imgui_bind_context)(void* user, void* context);
    } distimgui_host_services;

#ifdef __cplusplus
}
#endif
