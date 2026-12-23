# imgui_platform_glfw

Status: draft (S2, implemented; runtime behaviour untested — see §Tests)

## Responsibility
GLFW windowing and input, and the **multi-viewport lifecycle** (ADR 0004): creating, updating and
rendering additional OS windows, and restoring the GL context afterwards.

## Sources
`modules/imgui_platform_glfw/platform_glfw.cpp` (our wrapper) plus vendored
`backends/imgui_impl_glfw.cpp`.

## Public API
`distimgui_platform_init(window, install_callbacks)`, `distimgui_platform_enable_viewports(enable)`,
`distimgui_platform_new_frame()`, `distimgui_platform_update_windows()`,
`distimgui_platform_shutdown()` (`include/dist/distimgui_platform.h`).

## Internal API exposure
None: public API only.

## Dependencies
`imgui_core`, GLFW 3.5 (`glfw` imported target, shared `libglfw3.dll.a`).

## Build
Static archive `libimgui_platform_glfw.a`. Depends on `DISTIMGUI_BUILD_PLATFORM_GLFW`.

## Multi-viewport contract
- `distimgui_platform_enable_viewports(1)` sets `ImGuiConfigFlags_ViewportsEnable` and returns 0.
- `distimgui_platform_update_windows()` is a no-op when viewports are disabled; otherwise it calls
  `ImGui::UpdatePlatformWindows()` + `ImGui::RenderPlatformWindowsDefault()` and restores the
  previous GL context.
- `distimgui_platform_enable_viewports()` refuses (non-zero) if the backend is not initialised,
  instead of pretending to succeed.

## Variant availability
V1..V7. Requires the renderer module to support per-viewport draw data (`imgui_renderer_gl3` does).

## Tests
Compiled in every configuration, and used by `examples/glfw_gl3_multiview` (`interactive`, §10 of
`07-testing.md`). **Not exercised by the automated gate yet**: the golden demo must stay GPU-free,
so multi-viewport is verified manually until a dedicated integration test exists (TODO(S6)).
