# 0003. Two font modules selected through `ImFontLoader`, not through `IMGUI_ENABLE_FREETYPE`

Status: accepted
Date: 2026-12-23

## Context

Dear ImGui 1.93 exposes a pluggable font rasterizer interface:

| Fact | Location |
|---|---|
| `ImFontAtlas::SetFontLoader(const ImFontLoader*)` | `imgui_draw.cpp:3981` |
| `ImFontAtlasGetFontLoaderForStbTruetype()` | `imgui_internal.h:4308` |
| `ImGuiFreeType::GetFontLoader()` | `misc/freetype/imgui_freetype.cpp:578` |
| upstream statement of equivalence | `misc/freetype/imgui_freetype.h` header comment |

Upstream documents `IMGUI_ENABLE_FREETYPE` as *equivalent* to
`io.Fonts->SetFontLoader(ImGuiFreeType::GetFontLoader())`. The macro only changes the default
loader inside `imgui_draw.cpp` (`imgui_draw.cpp:39`).

The project requirement is two functional font modules: one with FreeType, one without.

## Decision

Two modules are implemented, both implementing the same module interface:

| Module | Rasterizer | Extra dependencies |
|---|---|---|
| `imgui_fonts_stb` | `ImFontAtlasGetFontLoaderForStbTruetype()` | none |
| `imgui_fonts_freetype` | `ImGuiFreeType::GetFontLoader()`, vendored `misc/freetype/imgui_freetype.cpp` | FreeType 2.15 |

`IMGUI_ENABLE_FREETYPE` is **not** defined in `imgui_core`. The font module installs the loader
explicitly by calling `ImFontAtlas::SetFontLoader()` during its init step.

## Consequences

- The rasterizer becomes a **module-level, runtime-swappable** choice rather than a compile-time
  property of the core. This is strictly more capable than the macro form and is what the module
  system exists for.
- `imgui_core` stays free of FreeType: no FreeType headers or link flags leak into the core module,
  and the core ABI hash is unaffected by the font choice.
- Behavior matches the macro form, because upstream defines the macro in terms of the same call.
- In single packing modes both rasterizers are compiled in and `distimgui_fonts_select()` chooses
  one before fonts are added (each rasterizer has its own apply symbol and registers itself).
- In `SEPARATED_SHARED` and with `FONT_PLUGIN=ON` the rasterizers are DLLs that register themselves
  and can still be selected by name at run time.
- The golden demo baseline is per font module: FreeType and stb produce different pixels by design,
  so each module has its own `tests/golden/<font-module>/` set. A difference **between** the two
  baselines is expected; a difference within one baseline is a defect.

## Alternatives

- **Define `IMGUI_ENABLE_FREETYPE` in core and build core twice.** Rejected: it makes the font
  choice a property of the core artifact, duplicates `imgui.cpp` across builds and defeats the
  single-owner rule.
- **Fork `imgui_draw.cpp` to extract the atlas build.** Rejected: permanent fork of the largest
  file, breaks on every upstream update.
- **One font module with a runtime switch inside it.** Rejected: both rasterizers would then be
  linked into one module, so the "without FreeType" build would still ship FreeType.
