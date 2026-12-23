# Vendored Dear ImGui

Source: https://github.com/ocornut/imgui
Tag: `v1.93.1-docking`
Commit: `144727fad6ded3055d388dadc4072c9c25ee1891`
Copied: 2026-12-23

Files were copied **verbatim** from the reference tree `analysis/imgui/`. No modifications.
Do not reformat, do not patch: update by re-copying a newer tag and recording it here
(see `../agents/sources.md` §4 and §6).

## Contents

| Path | Source |
|---|---|
| `imgui.h`, `imconfig.h`, `imgui_internal.h` | core headers |
| `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp` | `imgui_core` module |
| `imgui_widgets.cpp` | `imgui_widgets` module |
| `imgui_demo.cpp` | `imgui_demo` module (primary conformance test) |
| `imstb_rectpack.h`, `imstb_textedit.h`, `imstb_truetype.h` | vendored stb headers used by core |
| `misc/freetype/imgui_freetype.{h,cpp}` | FreeType `ImFontLoader` for `imgui_fonts_freetype` |
| `backends/imgui_impl_null.{h,cpp}` | `imgui_renderer_null` + headless platform |
| `backends/imgui_impl_glfw.{h,cpp}` | `imgui_platform_glfw` (multi-viewport capable) |
| `backends/imgui_impl_opengl3.{h,cpp}`, `imgui_impl_opengl3_loader.h` | `imgui_renderer_gl3` |
| `LICENSE.txt` | upstream MIT license |

## Deliberately absent

The rest of the upstream tree (other backends, examples, docs, `misc/` subfolders) is not
vendored. Add a file only together with the module that needs it, and record it in this table.
