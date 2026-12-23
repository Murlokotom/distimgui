# 0004. Multi-viewport from the start; platform and renderer are separate modules

Status: accepted
Date: 2026-12-23

## Context

Docking multi-viewport (`ImGuiConfigFlags_ViewportsEnable`) lets Dear ImGui create additional
OS windows outside the main one. It affects three layers:

- core: `ImGuiConfigFlags_ViewportsEnable`, viewport bookkeeping in `ImGuiContext`;
- platform backend: creation/destruction of OS windows, input routing (`imgui_impl_glfw.cpp`,
  `imgui_impl_win32.cpp`);
- renderer backend: rendering draw data for each extra window
  (`ImGui::RenderPlatformWindowsDefault()`, provided by `imgui_impl_opengl3.cpp`).

The docking reference tree adds 5 410 lines to `imgui.cpp` compared to master, a large part of
which is viewport and dock-node logic. Deferring multi-viewport would mean designing module
boundaries around a configuration that is not the target one.

## Decision

1. **Multi-viewport is in scope from the first implementation stage (S2), not deferred.**
2. **Platform and renderer are separate modules**, as requested: `imgui_platform_glfw` /
   `imgui_platform_win32` versus `imgui_renderer_gl3` / `imgui_renderer_dx11`.
3. The platform module owns viewport enablement; the renderer module owns per-window rendering.
   A platform module that cannot support viewports must reject the flag explicitly
   (`distimgui_platform_enable_viewports()` returns an error), never silently ignore it.
4. Delivery format is **CMake only**: install/export sets per module and a `find_package`
   config. CPack archives are produced from the same CMake projects; Conan/vcpkg are out of scope.

## Consequences

- Every platform module must implement the viewport lifecycle wrappers, not just single-window input.
- The golden demo test runs with viewports **disabled** (null platform is single-viewport by
  definition); multi-viewport is covered by a separate integration test with the GLFW platform.
- The platform/renderer split doubles the integration work per graphics API, but a host can now
  combine win32 + Vulkan or glfw + DX11 without recompiling core.
- `imgui_renderer_null` must also stay viewport-agnostic and never be used to claim
  multi-viewport support.
- CMake-only delivery: a consumer needs CMake ≥ 3.20 or must link manually using the documented
  artifact list; no package manager recipes are provided.

## Alternatives

- **Defer multi-viewport to S6.** Rejected: it would invalidate platform module boundaries and the
  test matrix after they are already implemented.
- **Single combined "backend" module (platform + renderer).** Rejected: loses the ability to mix
  windowing and graphics APIs, which is one of the stated goals.
- **Add Conan/vcpkg at S2.** Rejected for now: CMake export sets are sufficient and cheaper to
  keep correct; a package manager recipe without a stable ABI story would be premature.
