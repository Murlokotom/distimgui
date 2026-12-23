# imgui_fonts_stb

Status: draft (S2, implemented)

## Responsibility
Font facade that installs the **built-in stb_truetype** rasterizer and gives the host a stable entry
point for font configuration.

## Sources
`modules/imgui_fonts_stb/fonts_stb.cpp` (our code). The rasterizer itself lives in `imgui_draw.cpp`
and is exposed by `ImFontAtlasGetFontLoaderForStbTruetype()`.

## Public API
`distimgui_fonts_module()`, `distimgui_fonts_rasterizer()`, `distimgui_fonts_apply()`
(`include/dist/distimgui_fonts.h`).

## Internal API exposure
Includes `imgui_internal.h` to reach the stb loader getter — an accepted internal consumer
(`01-source-map.md` §4).

## Dependencies
`imgui_core` only. No external libraries: this is the "without FreeType" build.

## Build
Static archive `libimgui_fonts_stb.a`. `IMGUI_ENABLE_FREETYPE` is not defined anywhere in the core;
the loader is installed at runtime by `distimgui_fonts_apply()` (ADR 0003).

## Variant availability
V1..V7. Mutually exclusive with `imgui_fonts_freetype` in static variants (same symbol names).

## Tests
`golden_stb` with baseline `tests/golden/stb/frames.sha256`; the host asserts
`FontLoaderName == "stb_truetype"`.
