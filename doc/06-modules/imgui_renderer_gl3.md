# imgui_renderer_gl3

Status: draft (S2, implemented; runtime behaviour untested — see §Tests)

## Responsibility
OpenGL3 draw-data submission, including rendering of additional viewport windows.

## Sources
`modules/imgui_renderer_gl3/renderer_gl3.cpp` (our wrapper) plus vendored
`backends/imgui_impl_opengl3.cpp` and `imgui_impl_opengl3_loader.h`.

## Public API
`distimgui_renderer_init(device)`, `distimgui_renderer_new_frame()`,
`distimgui_renderer_render_draw_data(ImDrawData*)`, `distimgui_renderer_shutdown()`
(`include/dist/distimgui_renderer.h`).

## Internal API exposure
None: public API only. `imgui_impl_opengl3.cpp` does not include `imgui_internal.h` (verified in
`01-source-map.md` §5).

## Dependencies
`imgui_core`, `OpenGL::GL` (`opengl32`). Uses the GL loader bundled with the backend, so no GLEW or
glad is required.

## Build
Static archive `libimgui_renderer_gl3.a`. Depends on `DISTIMGUI_BUILD_RENDERER_GL3`.

## Variant availability
V1..V7. Pairs with any platform module; `RenderPlatformWindowsDefault()` is what
`imgui_platform_glfw::update_windows()` relies on.

## Tests
Compiled in every configuration and used by the interactive example. **Not in the automated gate
yet** (the golden demo uses the null renderer). Planned GPU smoke test in S6: 300 frames, no
validation errors, no crashes.
