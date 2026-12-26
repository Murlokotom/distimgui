#pragma once

/**
 * Screenshot helper for display backends (visual debugging).
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Saves an RGBA8 image (top-left origin) as an uncompressed 24-bit BMP. Returns 0 on success. */
    int distimgui_save_bmp_rgba(const char* path, const unsigned char* rgba, int width, int height);

#ifdef __cplusplus
}
#endif
