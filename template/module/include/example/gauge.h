#pragma once

/**
 * example_gauge: a custom widget with its own visual output.
 *
 * Draws a semicircular gauge. Nothing in Dear ImGui looks like it, and it has parameters Dear ImGui
 * does not have, which makes it a good template for "a module with visual elements".
 *
 * The same widget is reachable two ways:
 *   - directly, `example_gauge(...)`;
 *   - through the widget tunnel as ("example", "Gauge") with slots {STR, FLOAT, VEC2, VEC4}.
 */

#include "dist/distimgui_module.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* label       text under the needle, required
     * value       float[1], 0.0 .. 1.0; clamped
     * size_xy     float[2]; null = 160 x 90
     * color_rgba  float[4]; null = module default
     *
     * Returns 1 when the gauge is clicked, 0 otherwise. */
    int example_gauge(const char* label, const float* value, const float* size_xy, const float* color_rgba);

    /* Publishes the module's tunnel table and installs the registry as the client backend. */
    void example_register_tunnel(void);

    /* Identity of the module, as every distimgui module reports it (ADR 0013). */
    const distimgui_module_info* example_module_info(void);

#ifdef __cplusplus
}
#endif
