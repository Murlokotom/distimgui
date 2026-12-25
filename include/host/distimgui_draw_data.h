#pragma once

/**
 * C mirror of a rendered frame for isolated renderer plugins (ADR 0018, doc/16).
 *
 * An isolated renderer is compiled without a Dear ImGui header. The host fills this view from
 * ImDrawData and the texture list right after ImGui::Render(); the plugin reads it during its
 * render_draw_data() call and copies nothing: all pointers are host memory, valid for that call.
 *
 * The layout is fixed-width C: vertices are two floats position, two floats uv, one 32-bit colour;
 * indices are 16 or 32 bits (see index_size); commands carry element count, offsets, clip rectangle
 * and the opaque texture key. User callbacks are host function pointers and cannot be called by a
 * foreign plugin: a command with has_callback != 0 means the frame is not renderable by an isolated
 * renderer and must be rejected by it.
 */

#include "host/distimgui_host.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define DISTIMGUI_DRAW_INDEX_U16 2u
#define DISTIMGUI_DRAW_INDEX_U32 4u

/* Texture update requests carried by the frame; same meaning as the renderer backend expects. */
#define DISTIMGUI_TEXTURE_WANT_CREATE 1u
#define DISTIMGUI_TEXTURE_WANT_UPDATES 2u
#define DISTIMGUI_TEXTURE_WANT_DESTROY 3u

    typedef struct distimgui_draw_vert
    {
        float pos[2];
        float uv[2];
        uint32_t color; /* RGBA8, alpha in the top byte, the same packing as Dear ImGui uses */
    } distimgui_draw_vert;

    typedef struct distimgui_draw_cmd
    {
        uint32_t elem_count;
        uint32_t vtx_offset;
        uint32_t idx_offset;
        float clip_rect[4];    /* x0, y0, x1, y1 in display coordinates */
        uint64_t texture_key;  /* opaque; matches a texture update's key */
        uint32_t has_callback; /* non-zero: the command needs a host callback, not renderable */
    } distimgui_draw_cmd;

    typedef struct distimgui_draw_list
    {
        const distimgui_draw_vert* verts;
        uint32_t vertex_count;
        const uint8_t* indices; /* index_size bytes per element */
        uint32_t index_count;
        uint32_t index_size; /* DISTIMGUI_DRAW_INDEX_U16 or _U32 */
        const distimgui_draw_cmd* cmds;
        uint32_t cmd_count;
    } distimgui_draw_list;

    typedef struct distimgui_texture_update
    {
        uint32_t status; /* DISTIMGUI_TEXTURE_WANT_* */
        uint32_t format; /* DISTIMGUI_TEXTURE_RGBA32 or _ALPHA8 */
        uint32_t width;
        uint32_t height;
        const uint8_t* pixels; /* full texture, borrowed for the frame; null for destroy */
        uint32_t pixels_size;
        uint64_t key; /* opaque; matches distimgui_draw_cmd.texture_key */
        uint32_t reserved;
    } distimgui_texture_update;

    typedef struct distimgui_draw_data
    {
        uint32_t struct_size;
        const distimgui_draw_list* lists;
        uint32_t list_count;
        const distimgui_texture_update* textures;
        uint32_t texture_count;
        float display_pos[2];
        float display_size[2];
        float framebuffer_scale[2];
    } distimgui_draw_data;

#ifdef __cplusplus
}
#endif
