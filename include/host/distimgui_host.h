#pragma once

/**
 * Host services for isolated plugins (ADR 0018, doc/16-plugin-isolation.md).
 *
 * An isolated plugin is compiled without any knowledge of this project's runtime: it does not link
 * Dear ImGui, does not share a CRT and may come from another compiler. Everything it may do to the
 * host goes through this table, which the host fills once and passes to the plugin's init().
 *
 * The header is C, uses fixed-width types only and contains no Dear ImGui type. Rules that the
 * table implies:
 *
 *   - memory: the plugin allocates in its own heap; nothing allocated on one side is freed on the
 *     other. `alloc`/`free` here are the *host's* heap for buffers the host will keep or free.
 *   - strings and buffers passed to the plugin are borrowed for the duration of the call; the
 *     plugin copies them if it needs to keep them.
 *   - a plugin draws only through these calls; it never touches the host's draw lists directly.
 *   - functions return status codes; no exception or C++ object crosses the boundary.
 *
 * Versioning: the struct has `struct_size` and `version`. A plugin declares the range it accepts
 * (`services_min`..`services_max` in its export descriptor); the loader refuses a mismatch.
 */

#include "tunnel/distimgui_tunnel.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* Version of the table below. Bump on any change to an existing field's meaning or signature; new
 * fields are appended and covered by struct_size. */
#define DISTIMGUI_HOST_SERVICES_VERSION 2u

/* Pixel formats accepted by texture_create / texture_update (bitmask). */
#define DISTIMGUI_TEXTURE_RGBA32 1u /* 4 bytes per pixel, R,G,B,A */
#define DISTIMGUI_TEXTURE_ALPHA8 2u /* 1 byte per pixel, coverage */

/* Native texture kinds. A plugin never needs this to draw: draw_image() takes the host's opaque
 * texture handle. It is reported so a plugin that brings its own GPU texture can tell whether the
 * host's renderer could accept a native handle. */
#define DISTIMGUI_NATIVE_TEXTURE_NONE 0u
#define DISTIMGUI_NATIVE_TEXTURE_GLUINT 1u
#define DISTIMGUI_NATIVE_TEXTURE_D3D11_SRV 2u
#define DISTIMGUI_NATIVE_TEXTURE_VK_DESCRIPTOR 3u

/* Capability flags reported by the host's current renderer. */
#define DISTIMGUI_RENDER_FLAG_TEXTURE_UPDATES 1u /* texture_update() is honoured */
#define DISTIMGUI_RENDER_FLAG_NATIVE_TEXTURES 2u /* the renderer accepts a plugin's native handle */

    /* What the host's renderer can do. Answered by get_render_caps(); the plugin checks it before it
     * draws anything it cannot draw correctly instead of failing later. */
    typedef struct distimgui_render_caps
    {
        uint32_t struct_size;
        char backend[32];             /* "opengl3", "d3d11", "vulkan", "null", "unknown" */
        uint32_t pixel_formats;       /* DISTIMGUI_TEXTURE_* the host can upload */
        uint32_t max_texture_size;    /* longest side a texture may have */
        uint32_t native_texture_kind; /* DISTIMGUI_NATIVE_TEXTURE_* of draw_image() handles, 0 = opaque */
        uint32_t flags;               /* DISTIMGUI_RENDER_FLAG_* */
    } distimgui_render_caps;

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
    } distimgui_host_services;

#ifdef __cplusplus
}
#endif
