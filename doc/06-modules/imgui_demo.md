# imgui_demo

Status: draft (S2, implemented)

## Responsibility
The demo windows. **This is the primary conformance test of the project** (ADR 0002), not a sample.

## Sources
`imgui_demo.cpp` — 10 767 lines, 4 330 `ImGui::` calls, 82 `DockSpace` / 16 `ImGuiDockNode` uses.

## Public API
`ShowDemoWindow`, `ShowAboutWindow`, `ShowStyleEditor`, `ShowUserGuide`, `ShowMetricsWindow`.

## Internal API exposure
None. It includes `imgui.h` only, which is why it validates exactly the public boundary the module
system creates, and why it doubles as a completeness test for the generated facade in V2.

## Dependencies
`imgui_core` — public API only. Widgets are resolved at link time through the same public surface.

## Build
Static archive `libimgui_demo.a`. May be excluded from shipping packages via a build option, but
must never be missing from a test build (`../agents/testing.md` §2).

## Variant availability
V1..V7, always.

## Tests
It *is* the test. The harness runs 300 frames with scripted input and compares canonicalized draw
data and texture pixels against `tests/golden/<font-module>/frames.sha256`.
