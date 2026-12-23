# imgui_renderer_null

Status: draft (S2, implemented)

## Responsibility
No-op renderer and the headless single-window platform used by the golden demo. It turns a GUI
library into a deterministic function of its input: no GPU, no OS, no wall clock.

## Sources
Vendored `backends/imgui_impl_null.{h,cpp}`. Upstream describes it as a blind context with no input
and no output; it pins `io.DeltaTime = 1.0f/60.0f` (`imgui_impl_null.cpp:61`).

## Public API
`ImGui_ImplNull_Init/Shutdown/NewFrame`, plus the split `ImGui_ImplNullPlatform_*` and
`ImGui_ImplNullRender_*` entry points.

## Internal API exposure
None: public API only.

## Dependencies
`imgui_core`.

## Build
Static archive `libimgui_renderer_null.a`.

## Variant availability
V1..V7. Never shipped to users; it exists for tests and CI.

## Tests
It *enables* the tests: the harness captures `ImGui::GetDrawData()` itself, so the backend does not
need to provide capture. Known interaction: it sets `RendererHasTextures` but does not assign a
`TexID` on `WantCreate`, so `ImDrawCmd::GetTexID()` asserts until upload — the harness hashes
`TexRef` instead (`07-testing.md` §10).

## Limitations
Single viewport by definition. Multi-viewport is covered by `imgui_platform_glfw` + `imgui_renderer_gl3`
in the interactive example.
