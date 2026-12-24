# imgui_ext_implot

Status: draft (S6, implemented)

## Responsibility
ImPlot 1.1 as an independent module: it draws plots and has its own context.

## Sources
the ImPlot tree (`DISTIMGUI_IMPLOT_DIR`, fetched by default; `implot.cpp`, `implot_items.cpp`,
`implot_demo.cpp`, headers) plus the thin
wrapper `modules/imgui_ext_implot/ext_implot.cpp`.

## Public API
`distimgui_implot_init()`, `distimgui_implot_shutdown()`, `distimgui_implot_demo(int)`,
`distimgui_implot_version()` (`include/dist/distimgui_implot.h`).

## Internal API exposure
The library itself includes `imgui_internal.h` (`implot_internal.h:41`) and uses `GImGui` (21 uses),
`ImRect` (100) and `ImGuiWindow`. The dependency is **one-way**: ImGui never calls into ImPlot, so a
DLL boundary is sound while the internal surface is exported by the runtime (ADR 0005).

## Dependencies
`imgui_core` and `imgui_demo` (the demo window calls `ImGui::ShowDemoWindow` and
`ImGui::ShowStyleEditor`).

## Build
`imgui_ext_implot` target; static archive in V3, shared library in V4. Vendored include dir is
marked SYSTEM so upstream warnings do not pollute our build.

## Tests
Compiled in every configuration; the interactive demo shows the ImPlot window on demand. It is not
part of the golden baseline, so plot content cannot mask ImGui regressions.

## Limitations
The demo sources add ~20 KB of code that most applications do not need; a shipping build can drop
`implot_demo.cpp` if the module is not used for its demo window.
