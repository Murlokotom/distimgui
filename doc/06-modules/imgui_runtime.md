# imgui_runtime

Status: draft (S3, implemented for shared variants)

## Responsibility
Packaging of `imgui_core` and `imgui_widgets` into one shared library for compositions that need a
DLL boundary (V1, V2, V4, V5). It is not a new source module: it is the same two modules, shipped
together.

## Sources
`imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, `imgui_widgets.cpp` — vendored `v1.93.1-docking`.
Built only when `DISTIMGUI_SHARED_RUNTIME=ON`; the static variant keeps two separate archives.

## Why one binary
The dependency between core and widgets is bidirectional and includes object lifetimes:

| Direction | Symbols |
|---|---|
| core → widgets | 70 (incl. `ImGuiTabBar` ctor/dtor, `ImGuiInputTextState` ctor/dtor) |
| widgets → core | 237 |

A hard DLL split therefore needs a trampoline layer for constructors and destructors, which is
semantically unsound. Full analysis in ADR 0005.

## Public API
The union of the core and widgets public surface, plus the internal API required by one-way
consumers (fonts, renderers, ImPlot, ImPlot3D).

## Build
`add_library` SHARED with `-Wl,--export-all-symbols`. On the consumer side nothing changes: `imgui_core`
and `imgui_widgets` exist as INTERFACE targets that forward to `imgui_runtime`, so dependent modules
are written identically in all variants.

## Variant availability
V1, V2, V4, V5. Not used in V3 (separate archives) or V7 (single library).

## Tests
Golden demo parity: the shared build passes the **same** committed baselines as the static build
(4/4), and the ABI hash is identical. This is the proof that the DLL boundary is transparent.
