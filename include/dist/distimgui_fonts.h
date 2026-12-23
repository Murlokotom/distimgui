#pragma once

/**
 * Font module interface. Implemented by imgui_fonts_stb and imgui_fonts_freetype.
 * See ADR 0003.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Module identity, e.g. "imgui_fonts_stb". */
    const char* distimgui_fonts_module(void);

    /* Rasterizer installed by this module, e.g. "stb_truetype" or "freetype". */
    const char* distimgui_fonts_rasterizer(void);

    /* Installs this module's rasterizer as the default loader of the current context atlas.
     * Must be called after ImGui::CreateContext() and before any font is added.
     * Returns 0 on success. */
    int distimgui_fonts_apply(void);

#ifdef __cplusplus
}
#endif
