# imgui_renderer_dx11

Status: draft (S6, implemented)

## Responsibility
Direct3D 11 draw-data submission, including per-viewport rendering.

## Sources
`modules/imgui_renderer_dx11/renderer_dx11.cpp` plus vendored
`backends/imgui_impl_dx11.cpp` (+ header).

## Public API
Same renderer contract as the GL3 module: `distimgui_renderer_init/new_frame/render_draw_data/shutdown`.
`distimgui_renderer_init()` expects a `distimgui_dx11_init` (device + device context) when this
module is the one linked (`include/dist/distimgui_renderer_dx11.h`).

## Internal API exposure
None: public API only.

## Dependencies
`imgui_core`, `d3d11`, `dxgi`, `d3dcompiler` (all shipped with the Windows toolchain; no extra
package needed).

## Build
`imgui_renderer_dx11` target; static in V3, DLL in V4. Option `DISTIMGUI_BUILD_RENDERER_DX11`.

## Tests
Compiled and exercised by `examples/demo_app_dx11`; verified by a framebuffer capture (the demo
prints the variant, hash and frame counters, and the capture shows the demo window rendered).
Not part of the golden baseline, which stays GPU-free.

## Notes
The module is mutually exclusive with `imgui_renderer_gl3` inside one binary: both implement the
same `distimgui_renderer_*` symbols. Only one renderer is linked per application, which is exactly
the module contract.
