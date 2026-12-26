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

    /* Installs the selected rasterizer as the default loader of the current context atlas.
     * Must be called after ImGui::CreateContext() and before any font is added.
     * Returns 0 on success. */
    int distimgui_fonts_apply(void);

    /* Font rasterizer registry (populated by font modules/plugins when they load). A rasterizer
     * is identified by its name: "stb_truetype" or "freetype". */
    typedef int (*distimgui_font_apply_fn)(void);
    int distimgui_fonts_register(const char* rasterizer, distimgui_font_apply_fn apply);
    int distimgui_fonts_count(void);
    const char* distimgui_fonts_name(int index);
    /* Selects the rasterizer used by distimgui_fonts_apply(). Returns 0 when found. */
    int distimgui_fonts_select(const char* rasterizer);
    const char* distimgui_fonts_selected(void);

#ifdef __cplusplus
}
#endif
