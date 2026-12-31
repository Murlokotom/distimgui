#pragma once

/**
 * What a renderer module can do, reported by distimgui_renderer_caps() (include/renderer) and
 * consumed by the host services (include/host). A data-only header: no function is declared here,
 * so the generated facade does not forward it.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* Pixel formats accepted by texture_create / texture_update (bitmask). The names follow the
 * familiar OpenCV-style channel order; the host converts every format to RGBA8 for Dear ImGui. */
#define DISTIMGUI_TEXTURE_RGBA32 1u    /* 4 bytes per pixel, R,G,B,A (same as RGBA8) */
#define DISTIMGUI_TEXTURE_RGBA8 1u     /* alias of RGBA32 */
#define DISTIMGUI_TEXTURE_ALPHA8 2u    /* 1 byte per pixel, coverage expanded to white + alpha */
#define DISTIMGUI_TEXTURE_BGRA8 4u     /* 4 bytes per pixel, B,G,R,A */
#define DISTIMGUI_TEXTURE_RGB8 8u      /* 3 bytes per pixel, R,G,B */
#define DISTIMGUI_TEXTURE_BGR8 16u     /* 3 bytes per pixel, B,G,R */
#define DISTIMGUI_TEXTURE_GRAY8 32u    /* 1 byte per pixel, luminance */
#define DISTIMGUI_TEXTURE_RGBA32F 64u  /* 4 floats per pixel, R,G,B,A in [0,1] */
#define DISTIMGUI_TEXTURE_RGB32F 128u  /* 3 floats per pixel, R,G,B in [0,1] */
#define DISTIMGUI_TEXTURE_GRAY32F 256u /* 1 float per pixel, luminance in [0,1] */
#define DISTIMGUI_TEXTURE_RGBA16 512u  /* 4 unsigned 16-bit channels per pixel */
#define DISTIMGUI_TEXTURE_GRAY16 1024u /* 1 unsigned 16-bit channel per pixel */
#define DISTIMGUI_TEXTURE_ALL_FORMATS                                                                                                        \
    (DISTIMGUI_TEXTURE_RGBA32 | DISTIMGUI_TEXTURE_ALPHA8 | DISTIMGUI_TEXTURE_BGRA8 | DISTIMGUI_TEXTURE_RGB8 | DISTIMGUI_TEXTURE_BGR8 |       \
     DISTIMGUI_TEXTURE_GRAY8 | DISTIMGUI_TEXTURE_RGBA32F | DISTIMGUI_TEXTURE_RGB32F | DISTIMGUI_TEXTURE_GRAY32F | DISTIMGUI_TEXTURE_RGBA16 | \
     DISTIMGUI_TEXTURE_GRAY16)

/* Native texture kinds. A plugin never needs this to draw: draw_image() takes the host's opaque
 * texture handle. It is reported so a plugin that brings its own GPU texture can tell whether the
 * host's renderer could accept a native handle. */
#define DISTIMGUI_NATIVE_TEXTURE_NONE 0u
#define DISTIMGUI_NATIVE_TEXTURE_GLUINT 1u
#define DISTIMGUI_NATIVE_TEXTURE_D3D11_SRV 2u
#define DISTIMGUI_NATIVE_TEXTURE_VK_DESCRIPTOR 3u
#define DISTIMGUI_NATIVE_TEXTURE_D3D12_GPU_DESCRIPTOR 4u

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

#ifdef __cplusplus
}
#endif
