#pragma once

/**
 * Null (headless) renderer and platform interface.
 *
 * Exists so that consumers of the dynamic variants never include upstream backend headers:
 * the public surface is imgui.h plus the dist/ interfaces.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Creates a headless context backend: no input, no output, fixed timestep. */
    int distimgui_null_init(void);

    /* Advances one frame: refreshes DisplaySize and DeltaTime. */
    void distimgui_null_new_frame(void);

    /* Processes texture requests like a real renderer would (no drawing). */
    void distimgui_null_render_draw_data(void* draw_data);

    void distimgui_null_shutdown(void);

#ifdef __cplusplus
}
#endif
