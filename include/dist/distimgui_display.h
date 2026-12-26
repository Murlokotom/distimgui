#pragma once

/**
 * Display module interface (ADR 0010).
 *
 * A display module owns the window, the graphics context, the platform backend and the renderer.
 * The application never includes OpenGL, Direct3D, GLFW or Win32 headers: it creates a display,
 * draws with Dear ImGui and asks the display to present.
 *
 * Two usage styles, both supported by the same module:
 *
 *   1. explicit frames
 *        while (distimgui_display_new_frame(d) == 0) {
 *            ImGui::NewFrame(); ... ImGui::Render();
 *            distimgui_display_present(d);
 *        }
 *
 *   2. the module runs the loop (closest to hello_imgui)
 *        distimgui_display_run(d, my_ui, user);   // my_ui builds the UI each frame
 */

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct distimgui_display_desc
    {
        int width;
        int height;
        const char* title; /* UTF-8, may be null */
        int visible;       /* 0 = hidden window, for automated runs */
        int viewports;     /* non-zero = enable multi-viewport */
    } distimgui_display_desc;

    typedef struct distimgui_display distimgui_display;

    /* Called once per frame by distimgui_display_run(); build the UI here. `user` is pass-through. */
    typedef void (*distimgui_ui_frame)(void* user);

    /* Creates the display: window, context, platform and renderer, all hidden inside.
     * Returns 0 on success; on failure distimgui_loader_error() explains why. */
    int distimgui_display_create(const distimgui_display_desc* description, distimgui_display** out_display);

    /* Pumps events, updates the platform and renderer frame state and the display size.
     * Returns non-zero when the window should close. */
    int distimgui_display_new_frame(distimgui_display* display);

    /* Submits the frame that the application just rendered (ImGui::Render() must already have run)
     * and presents it. Multi-viewport windows are updated here. */
    void distimgui_display_present(distimgui_display* display);

    /* Size in pixels, useful for DPI-aware layouts. */
    void distimgui_display_size(const distimgui_display* display, int* width, int* height);

    /* Runs the frame loop until the window closes. `frame` may be null (nothing is drawn, which is
     * useful as a smoke test). Returns 0 when the loop ended normally. */
    int distimgui_display_run(distimgui_display* display, distimgui_ui_frame frame, void* user);

    /* Shuts the renderer, platform and window down and releases the module state. */
    void distimgui_display_destroy(distimgui_display* display);

    /* Switches between windowed and fullscreen. Entering fullscreen saves the windowed position and
     * size; leaving it restores them. Returns 0 on success. */
    int distimgui_display_set_fullscreen(distimgui_display* display, int fullscreen);
    int distimgui_display_is_fullscreen(const distimgui_display* display);

    /* Schedules a screenshot of the frame being rendered: the next distimgui_display_present() captures
     * the image (RGBA8, top-left origin). When path is not null it is also written as an uncompressed
     * 24-bit BMP. The last captured image stays available through distimgui_display_screenshot_rgba(). */
    int distimgui_display_screenshot(distimgui_display* display, const char* path);

    /* Copies the last captured RGBA8 image (width * height * 4 bytes) into rgba.
     * With rgba == null or capacity == 0 it only returns the dimensions. Returns 0 on success,
     * 1 when no screenshot was captured, 2 when the buffer is too small (dimensions are still written). */
    int distimgui_display_screenshot_rgba(const distimgui_display* display, unsigned char* rgba, int capacity, int* width, int* height);

#ifdef __cplusplus
}
#endif
