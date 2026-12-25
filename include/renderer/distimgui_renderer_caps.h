#pragma once

/**
 * Optional export of a linked renderer module (ADR 0018, doc/16): fills what the backend can do so
 * an application can hand it to distimgui_host_services_set_render_caps() instead of describing the
 * renderer by hand. Returns 0 on success.
 *
 * Kept outside include/dist on purpose: the generated facade forwards every function declared in
 * dist/, and in V5 the runtime does not contain a renderer, so the symbol belongs to the renderer
 * module, not to the host runtime.
 */

#include "dist/distimgui_render_caps.h"

#ifdef __cplusplus
extern "C"
{
#endif

    int distimgui_renderer_caps(distimgui_render_caps* out);

#ifdef __cplusplus
}
#endif
