# imgui_widgets

Status: draft (S2, implemented)

## Responsibility
Built-in widgets: buttons, inputs, sliders, combos, menus, tables widgets, colour pickers.

## Sources
`imgui_widgets.cpp` (10 100 lines), vendored `v1.93.1-docking`.

## Public API
Widget functions declared in `imgui.h` (defined here, called from anywhere).

## Internal API exposure
Consumes core internals (`ItemAdd` ×51, `ItemSize` ×36, `MarkItemEdited` ×17); exports its own
public functions, which core calls back (`BulletText` ×48, `Checkbox` ×21). This is the
bidirectional coupling documented in `01-source-map.md` §3.

## Dependencies
`imgui_core`, in both directions.

## Build
Static archive `libimgui_widgets.a`. In V3 the cycle is resolved by the linker re-scanning
`imgui_core` (`04-variants/v3-monolithic-static.md` §3). In DLL variants it requires the internal
export surface of core.

## Variant availability
V1..V7. In V4/V5 it is a DLL that imports ~600 internal symbols.

## Tests
Covered by the golden demo: the demo exercises every widget through the public API.
