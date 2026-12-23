#pragma once

/**
 * Demo module interface: the primary conformance test (ADR 0002). The window is owned by the demo
 * module, so consumers never call ImGui::ShowDemoWindow() from a different binary.
 */

#ifdef __cplusplus
extern "C"
{
#endif

    /* Shows the Dear ImGui demo window for this frame. */
    void distimgui_demo_show_window(void);

#ifdef __cplusplus
}
#endif
