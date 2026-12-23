#pragma once

/**
 * Renderer module interface. Renderer owns draw-data submission, including per-viewport
 * rendering when multi-viewport is enabled (ADR 0004).
 */

#include "imgui.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* native_device: backend-specific object, may be null when the backend reads it from the
     * current context. Returns 0 on success. */
    int distimgui_renderer_init(void* native_device);

    void distimgui_renderer_new_frame(void);

    void distimgui_renderer_render_draw_data(ImDrawData* draw_data);

    void distimgui_renderer_shutdown(void);

#ifdef __cplusplus
}
#endif
