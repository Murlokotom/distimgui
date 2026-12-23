#pragma once

/**
 * ImPlot3D module interface. Same contract as the ImPlot module.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Creates the ImPlot3D context. Call after ImGui::CreateContext(). Returns 0 on success. */
    int distimgui_implot3d_init(void);

    /* Destroys the ImPlot3D context. Call before ImGui::DestroyContext(). */
    void distimgui_implot3d_shutdown(void);

    /* Shows the ImPlot3D demo window when show != 0. */
    void distimgui_implot3d_demo(int show);

    /* "0.5" */
    const char* distimgui_implot3d_version(void);

#ifdef __cplusplus
}
#endif
