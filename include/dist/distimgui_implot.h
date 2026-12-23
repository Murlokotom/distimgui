#pragma once

/**
 * ImPlot module interface. ImPlot 1.1 is shipped as its own module: it depends on Dear ImGui's
 * internal API but never calls back into it from ImGui, so a one-way DLL boundary is sound
 * (ADR 0005).
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Creates the ImPlot context. Call after ImGui::CreateContext(). Returns 0 on success. */
    int distimgui_implot_init(void);

    /* Destroys the ImPlot context. Call before ImGui::DestroyContext(). */
    void distimgui_implot_shutdown(void);

    /* Shows the ImPlot demo window when show != 0. */
    void distimgui_implot_demo(int show);

    /* "1.1" */
    const char* distimgui_implot_version(void);

#ifdef __cplusplus
}
#endif
