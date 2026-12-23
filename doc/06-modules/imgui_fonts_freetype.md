# imgui_fonts_freetype

Status: draft (S2, implemented)

## Responsibility
Font facade that installs the **FreeType** rasterizer, giving the host high-quality scalable text.

## Sources
`modules/imgui_fonts_freetype/fonts_freetype.cpp` (our code) plus the vendored
`misc/freetype/imgui_freetype.cpp`, which implements `ImFontLoader` on top of FreeType.

## Public API
Same interface as `imgui_fonts_stb`: `distimgui_fonts_module()`, `distimgui_fonts_rasterizer()`,
`distimgui_fonts_apply()`.

## Internal API exposure
None beyond `imgui.h` and `misc/freetype/imgui_freetype.h`.

## Dependencies
`imgui_core`, FreeType 2.15 (`Freetype::Freetype`, shared `libfreetype.dll.a`).

## Build
Static archive `libimgui_fonts_freetype.a`. `IMGUI_ENABLE_FREETYPE` is deliberately not defined in
the core: calling `ImGuiFreeType::GetFontLoader()` is upstream's own definition of that macro
(ADR 0003), and keeping it out of core preserves the single-owner rule and keeps FreeType out of
the core's ABI.

## Variant availability
V1..V7. In dynamic variants it becomes a load-time choice rather than a build-time one.

## Tests
`golden_freetype` with baseline `tests/golden/freetype/frames.sha256`; the host asserts
`FontLoaderName` starts with `FreeType`. Measured: the golden differs from the stb baseline on all
300 frames, which proves the module actually rasterizes.
