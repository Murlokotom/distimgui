# imgui_ext_implot3d

Status: draft (S6, implemented)

## Responsibility
ImPlot3D 0.5 as an independent module: 3D plots with their own context.

## Sources
`third_party/implot3d/` (`implot3d.cpp`, `implot3d_items.cpp`, `implot3d_meshes.cpp`,
`implot3d_demo.cpp`, headers) plus `modules/imgui_ext_implot3d/ext_implot3d.cpp`.

## Public API
`distimgui_implot3d_init()`, `distimgui_implot3d_shutdown()`, `distimgui_implot3d_demo(int)`,
`distimgui_implot3d_version()` (`include/dist/distimgui_implot3d.h`).

## Internal API exposure
Same shape as ImPlot: `implot3d_internal.h` includes `imgui_internal.h`, the dependency is one-way.

## Dependencies
`imgui_core`, `imgui_demo`.

## Build
`imgui_ext_implot3d` target; static in V3, shared in V4.

## Tests
Compiled in every configuration; reachable through the interactive demo. Not in the golden
baseline.

## Limitations
`implot3d_demo.cpp` is the largest of the vendored demo files and can be dropped from shipping
builds that do not expose the demo.
