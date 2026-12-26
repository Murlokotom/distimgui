# 0002. `imgui_demo` is the primary conformance test

Status: accepted
Date: 2026-12-23

## Context

Every packing mode and plugin mode must be proven to work and to behave identically. Unit tests
over a handful of widgets would not cover the surface area that actually breaks when modules are
split: public symbol export, struct layout across boundaries, backend integration, docking state.

Measured properties of `imgui_demo.cpp` (docking `v1.93.1`) make it the best available candidate:

| Fact | Value |
|---|---|
| lines | 10 767 |
| `ImGui::` calls | 4 330 |
| includes | `imgui.h` only — no `imgui_internal.h` |
| `DockSpace` / `ImGuiDockNode` usage | 82 / 16 |
| top-level entry points | `ShowDemoWindow`, `ShowAboutWindow`, `ShowStyleEditor`, `ShowUserGuide` |

Because the demo includes only the public header, it validates exactly the boundary that this
project creates and exposes. Additionally, `imgui_impl_null` provides a blind context with a
fixed timestep (`io.DeltaTime = 1.0f / 60.0f`, `imgui_impl_null.cpp:61`), which makes a
deterministic, GPU-free run possible.

## Decision

`imgui_demo` is a first-class module in every variant and the **primary conformance test**:

1. A variant-agnostic host (`dist_imgui_test_host`) loads any variant through the public facade,
   runs a fixed 300-frame scripted demo sequence on `imgui_impl_null`, and captures
   `ImGui::GetDrawData()` itself.
2. Each frame is canonicalized (draw lists, vertices, indices, draw commands, counters) and hashed
   with SHA-256.
3. **Strict** comparison (byte-identical hashes) gates parity between variants built with the same
   toolchain. **Tolerant** comparison (identical structure, coordinates within epsilon) is used
   across compilers, because `sinf`/`cosf`/FMA differ.
4. Baselines live in `tests/golden/` and change only through an explicit `--update-golden` flag
   reviewed in the commit diff.

## Consequences

- The demo module cannot be omitted from test builds; shipping builds may disable it via a flag.
- The test host must not depend on any internal API, so it also proves the public facade is complete.
- Determinism becomes a hard requirement: no wall clock, no system fonts, no locale dependence,
  no real input, no GPU in hash tests.
- A golden update is a reviewable event, never a silent side effect.
- Failure triage is possible by frame index, because hashes are stored per frame.
- Cost: ~10.5k extra lines compiled into test builds, and a maintained capture/canonicalization
  component.

## Alternatives

- **Unit tests over selected widgets.** Rejected: would not exercise layout, docking, or backend
  integration, and would not catch export/layout regressions between variants.
- **Screenshot comparison as the primary criterion.** Rejected as primary: GPU- and
  driver-dependent, therefore flaky in CI; retained as a secondary local check.
- **Manual testing only.** Rejected: not reproducible and not a gate.
