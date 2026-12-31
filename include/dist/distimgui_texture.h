#pragma once

/**
 * Driver-independent CPU texture helpers (texture API v1).
 *
 * The host texture services (host/distimgui_host.h) accept these pixel formats on every backend:
 * the host converts the caller's buffer to the format the renderer needs, so a plugin or an
 * application using distimgui::Runner sees the same API with OpenGL, Direct3D, Vulkan or the null
 * renderer. Use distimgui_texture_convert() when a conversion is wanted without creating a texture.
 */

#include "dist/distimgui_render_caps.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* Byte size of one pixel, 0 for an unsupported format. */
    uint32_t distimgui_texture_format_bytes_per_pixel(uint32_t format);

    /* Converts width*height pixels from src_format to dst_format on the CPU.
     * Returns 0 on success, 1 on null arguments or zero dimensions, 2 on an unsupported format and
     * 3 when dst_size is smaller than width*height*distimgui_texture_format_bytes_per_pixel(dst_format). */
    int distimgui_texture_convert(
        const void* pixels, uint32_t width, uint32_t height, uint32_t src_format, void* out_pixels, uint32_t out_size, uint32_t dst_format);

#ifdef __cplusplus
}
#endif
