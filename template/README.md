# distimgui module template

A starting point for a **module with visual elements and its own visual output**: a custom widget
that Dear ImGui does not have, its tunnel table, and an application that shows it through a display
module — with no OpenGL, Direct3D, Vulkan, GLFW or Win32 header in the application code.

```
module/   example_gauge: the widget, plus a tunnel table so it is also callable by name
app/      a display module + the widget; the whole frame loop is two calls
smoke/    headless check: direct drawing and tunnel drawing must produce identical geometry
```

## Build against an installed distimgui

```bash
cmake --preset mingw-debug                       # in the distimgui checkout
cmake --build --preset mingw-debug
cmake --install build/mingw-debug --prefix /path/to/distimgui

cmake -S . -B build -DDistImgui_DIR=/path/to/distimgui/lib/cmake/DistImgui
cmake --build build
ctest --test-dir build
```

`find_package(DistImgui)` brings the module targets as `DistImgui::imgui_core`,
`DistImgui::imgui_widgets`, `DistImgui::imgui_display_glfw_gl3`, `DistImgui::dist_imgui_widget_tunnel`
and so on. Which of them exist depends on the composition that was installed; the display is chosen
with `DISTIMGUI_TEMPLATE_DISPLAY`.

## What to change

| File | Change |
|---|---|
| `module/include/example/gauge.h` | the widget's C API (parameters and result) |
| `module/gauge.cpp` | the drawing; keep the tunnel adapter in sync with the table |
| `app/main.cpp` | the window title and the UI |
| `CMakeLists.txt` | rename the module target and the include directory |

## Rules that the template follows

1. The module has one C entry point per widget and one tunnel table; both share one implementation,
   so a tunnelled call cannot draw something different (ADR 0012).
2. The application includes `dist/*` and `imgui.h` only. The display module owns the window, the
   context and the swap chain (ADR 0010).
3. The module declares its identity and its Dear ImGui range. An external module cannot use the
   in-tree `distimgui_add_module()` helper, so it fills `distimgui_module_info` itself — see
   `module/gauge.cpp`.
4. Nothing in `third_party` is edited; sources come from the package or from
   `DISTIMGUI_VENDOR_MODE=download` (ADR 0014, ADR 0017).
