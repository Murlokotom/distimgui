# imgui_core

Status: draft (S2, implemented)

## Responsibility
Owns the Dear ImGui context, IO, style, windowing, draw lists, tables and the font atlas build.
The only module allowed to compile `imgui.cpp`.

## Sources
`imgui.cpp` (22 311 lines), `imgui_draw.cpp` (7 509), `imgui_tables.cpp` (4 413) — vendored
`v1.93.1-docking`.

## Public API
The whole public `ImGui::` surface declared in `imgui.h` (619 `IMGUI_API` declarations), plus the
single exported variable `GImGui` (`imgui_internal.h:235`).

## Internal API exposure
All of `imgui_internal.h` (563 `IMGUI_API` declarations) is compiled into this module and must be
exported for `imgui_widgets`, `imgui_ext_implot` and `imgui_ext_implot3d` in DLL variants.

## Dependencies
None at module level. Vendored `imstb_*.h` are used internally.

## Build
`distimgui_add_module(imgui_core ...)` with `IMGUI_DEFINE_MATH_OPERATORS`. Static archive
`libimgui_core.a`.

## Variant availability
All variants V1..V7. In every variant exactly one instance exists per process.

## Tests
`abi_*` tests compare its ABI hash with every other module; `golden_*` tests exercise it through
the demo. The single-owner rule is verified by the absence of `CreateContext` in sibling modules
(`02-abi-contract.md` §12).
