#pragma once

/**
 * A custom widget module (ADR 0012, S8-5).
 *
 * `GradientButton` exists to prove the point the tunnel was designed for: a widget that Dear ImGui
 * does not have, with parameters Dear ImGui does not have, is callable through the same name-addressed
 * tunnel without changing the tunnel's ABI.
 *
 * Two entry points are offered on purpose:
 *
 *   - the direct C function below, for ordinary callers;
 *   - the tunnel table, registered with distimgui_tunnel_register_custom_widgets() and addressed as
 *     ("custom", "GradientButton") with the slots {STR, VEC4, VEC4, VEC2, INT}.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Draws a button with a vertical gradient.
     *
     * label        text, required
     * top_rgba     gradient at the top, float[4]; null = module default
     * bottom_rgba  gradient at the bottom, float[4]; null = module default
     * size_xy      float[2]; null or non-positive = fit the label
     * enabled      non-zero = interactive and bright, zero = disabled and dimmed
     *
     * Returns 1 when clicked, 0 otherwise. */
    int distimgui_gradient_button(const char* label, const float* top_rgba, const float* bottom_rgba, const float* size_xy, int enabled);

    /* Publishes the module's tunnel table and installs the registry as the client backend. */
    void distimgui_tunnel_register_custom_widgets(void);

#ifdef __cplusplus
}
#endif
