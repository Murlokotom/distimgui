#pragma once

/**
 * Host side of the isolated plugin contract (ADR 0018).
 *
 * `distimgui_host_services_instance()` returns the table a plugin receives in init(). The
 * application configures the renderer capabilities once it knows which renderer it uses, and calls
 * poll() after each frame so textures the renderer destroyed are released in the host's heap.
 *
 * These functions are linked into the application (and the test host); an isolated plugin never
 * sees them.
 */

#include "host/distimgui_draw_data.h"
#include "host/distimgui_host.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* The single services table. Valid for the lifetime of the process. */
    const distimgui_host_services* distimgui_host_services_instance(void);

    /* Publishes what the current renderer can do. Until called, the caps say: backend "unknown",
     * RGBA32 and Alpha8 accepted, 16384 max side, no native textures, no texture updates. */
    void distimgui_host_services_set_render_caps(const distimgui_render_caps* caps);

    /* Frees textures the plugin destroyed and the renderer has released. Call after rendering a
     * frame (after RenderDrawData / present). Idempotent. */
    void distimgui_host_services_poll(void);

    /* Releases every host texture and forgets the caps. For tests and orderly shutdown. */
    void distimgui_host_services_reset(void);

    /* Marks every live texture for a full re-upload (WantCreate). A display broker restarted after a
     * crash has a fresh renderer that has never seen the host's textures, so call this before the
     * next frame. */
    void distimgui_host_services_invalidate_textures(void);

    /* Fills a C mirror of the last ImGui::Render() output for an isolated renderer plugin. All
     * pointers in `out` are host memory, valid until the next NewFrame. Returns 0 on success. */
    int distimgui_host_services_capture_frame(distimgui_draw_data* out);

#ifdef __cplusplus
}
#endif
