# 0021. Display helpers, Runner class and screenshots

- Status: accepted

## Decision

- The display API keeps `distimgui_display_create/new_frame/present/run/destroy` and adds
  `distimgui_display_screenshot(display, path)` (scheduled capture on the next present, optional
  24-bit BMP) and `distimgui_display_screenshot_rgba(...)` (RGBA8 readback, top-left origin).
  Display backends implement capture before swap/present (OpenGL `glReadPixels` back buffer,
  D3D11 staging texture copy); backend plugins dispatch through the backend registry.
- `include/sdk/distimgui_runner.hpp` provides `distimgui::Runner` / `RunnerParams` / `Run()`
  inspired by HelloImGui: ImGui context, font rasterizer selection, host services caps, display
  creation, queued runtime backend/font switching, plugin load/unload, screenshot requests and
  manual `BeginFrame`/`EndFrame` control.
- `usertest/` is the reference in-tree `add_subdirectory` application using `Runner` with
  `SEPARATED_SHARED`, `BACKEND_PLUGIN=ON` (`OPENGL3_GLFW` + `DX11_WIN32`), and three IPLUGIN DLLs.
