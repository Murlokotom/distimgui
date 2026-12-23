# 01. Source map and coupling

Status: draft
Stage: S1
Reference tree: `analysis/imgui/` = Dear ImGui `v1.93.1-docking` (`144727fa`)

This document records what the sources actually look like, so that module boundaries are derived
from measurements rather than from wishes. Every number below was measured on the reference tree.

## 1. Core inventory

| File | Lines | Content |
|---|---|---|
| `imgui.cpp` | 22 311 | context, IO, style, windowing, draw-list submission, docking, viewports |
| `imgui_draw.cpp` | 7 509 | `ImDrawList`, render helpers, **`ImFont`/`ImFontAtlas` build**, `stb_truetype` glue |
| `imgui_tables.cpp` | 4 413 | tables (`BeginTable` and friends) |
| `imgui_widgets.cpp` | 10 100 | built-in widgets |
| `imgui_demo.cpp` | 10 767 | demo windows, **public API only** |
| `imgui.h` | — | public API: 619 `IMGUI_API`, 90 `inline` |
| `imgui_internal.h` | — | internal API: 563 `IMGUI_API` |
| `imconfig.h` | — | user configuration |
| `imstb_*.h` | — | vendored `stb` headers (3 files) |

`imgui.cpp` grew by 5 410 lines compared to master 1.93.1 because of docking and viewports.

## 2. Module map

| Module | Sources | Lines | Depends on | Boundary quality |
|---|---|---|---|---|
| `imgui_core` | `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp` | 34 233 | — | owner of all global state |
| `imgui_widgets` | `imgui_widgets.cpp` | 10 100 | core (**internal** API) | bidirectional coupling |
| `imgui_fonts` | facade only (no upstream sources) | ~300 planned | core (**public** API) | clean |
| `imgui_demo` | `imgui_demo.cpp` | 10 767 | core (**public** API only) | cleanest consumer |
| `imgui_renderer_gl3` | `backends/imgui_impl_opengl3.{cpp,h}`, `imgui_impl_opengl3_loader.h` | — | core (public), GL | clean |
| `imgui_renderer_dx11` | `backends/imgui_impl_dx11.{cpp,h}` | — | core (public), D3D11 | clean |
| `imgui_renderer_null` | `backends/imgui_impl_null.{cpp,h}` | — | core (public) | clean, deterministic |
| `imgui_platform_win32` | `backends/imgui_impl_win32.{cpp,h}` | — | core (public), Win32 | clean |
| `imgui_ext_implot` | `implot/*` (18 files) | — | core (**internal** API) | internal consumer |
| `imgui_ext_implot3d` | `implot3d/*` (33 files) | — | core (**internal** API) | internal consumer |

Dependency graph (`--` = public API, `==` = internal API):

```
                    +------------------+
                    |    imgui_core    |
                    +------------------+
                      |    |    |    |
        ==(internal)==+    |    |    +--(public)--> imgui_renderer_gl3
             |             |    |                     imgui_renderer_dx11
    imgui_widgets          |    |                     imgui_renderer_null
                           |    |                     imgui_platform_win32
              --(public)-->+    +--(public)--> imgui_fonts
                           |                   imgui_demo
                           |
                 ==(internal)==> imgui_ext_implot
                                 imgui_ext_implot3d
```

## 3. Measured coupling

### widgets → core (internal symbols defined in `imgui.cpp`)

| Symbol | Calls in `imgui_widgets.cpp` |
|---|---|
| `ItemAdd` | 51 |
| `ItemSize` | 36 |
| `MarkItemEdited` | 17 |
| `IsItemHovered` | 13 |
| `RenderTextClipped` | 11 |
| `CalcItemSize` | 7 |
| `ItemHoverable` | 5 |

### core → widgets (public symbols defined in `imgui_widgets.cpp`)

| Symbol | Calls in `imgui.cpp` + `imgui_draw.cpp` |
|---|---|
| `BulletText` | 48 |
| `Checkbox` | 21 |
| `Button` | 18 |
| `InputText` | 10 |

The dependency is **bidirectional**. A static split needs `-Wl,--start-group ... --end-group`; a
DLL split needs the full internal surface (563 `IMGUI_API` declarations) exported from core and the
public widget surface exported from widgets.

### External libraries → core

| Symbol | Uses in `implot` |
|---|---|
| `ImRect` (header-inline) | 100 |
| `GImGui` (exported variable) | 21 |
| `ImGuiWindow` | 12 |
| `ImGuiContext` | 12 |

`implot_internal.h:41` and `implot3d_internal.h:35` include `imgui_internal.h`. Both libraries
are therefore **internal consumers**, not clean public-API add-ons.

## 4. Separability verdicts

| Split | Verdict | Reason |
|---|---|---|
| core / widgets | **red for DLLs, yellow for archives** | bidirectional coupling (core→widgets 70 symbols incl. ctors/dtors, widgets→core 237); ADR 0005 |
| core / fonts | **red** | 60 `ImFontAtlas::` methods live inside `imgui_draw.cpp`; splitting means forking |
| core / renderers | **green** | public API + `ImDrawData`; `imgui_internal.h` used only by `imgui_impl_wgpu.cpp` |
| core / platform backends | **green** | public API only |
| core / demo | **green** | `imgui.h` only, 4 330 public calls |
| core / implot, implot3d | **yellow** | internal API required, but the dependency is one-way (never called back) |

"Green" means the module can be a DLL with only the public surface exported. "Yellow" means a DLL
is possible but the internal surface becomes part of the ABI, or the split only works as an archive.
"Red" means do not split.

## 5. Backend inventory

`backends/` contains **48 files** = 23 backend pairs + 2 auxiliary headers.

| Category | Backends |
|---|---|
| Platform | `allegro5`, `android`, `glfw`, `glut`, `osx` (.mm), `qnx`, `sdl2`, `sdl3`, `win32` |
| Renderer | `dx9`, `dx10`, `dx11`, `dx12`, `metal` (.mm), `metal4` (.mm), `opengl2`, `opengl3`, `sdlrenderer2`, `sdlrenderer3`, `sdlgpu3`, `vulkan`, `wgpu` |
| Both | `null` (platform + renderer in one) |
| Auxiliary | `imgui_impl_opengl3_loader.h`, `imgui_impl_sdlgpu3_shaders.h` |

Only `imgui_impl_wgpu.cpp` includes `imgui_internal.h`; every other backend is a clean public-API
consumer. `.mm` backends build only on Apple platforms and are excluded from the primary matrix.

## 6. What cannot be split, and why

| Wish | Reality |
|---|---|
| Separate font rasterizer module | `ImFontAtlas::Build` and the `stb_truetype` integration are inside `imgui_draw.cpp`; extraction is a maintained fork |
| Independent versions of widgets and core | bidirectional call graph plus a shared `ImGuiContext` layout |
| Public-ABI-only ImPlot plugin | `implot_internal.h` includes `imgui_internal.h` |
| Version check via `IMGUI_VERSION_NUM` | master and docking both report `19310` |

## 7. master vs docking delta

| Fact | master `v1.93.1` | docking `v1.93.1-docking` |
|---|---|---|
| `ImGuiConfigFlags_DockingEnable` | absent | present |
| `ImGuiConfigFlags_ViewportsEnable` | absent | present |
| `struct ImGuiDockNode` | absent | present |
| differing files | — | 83 of 299 |
| `imgui.cpp` lines | 16 901 | 22 311 |
| `IMGUI_API` (public / internal) | 603 / 518 | 619 / 563 |

Consequence: the ABI hash is computed over header bytes, never over version numbers
(see `02-abi-contract.md` §7 and ADR 0001).

## 8. Implications for composition variants

| Consequence | Affected variants |
|---|---|
| `imgui_core` must be present exactly once | V1..V7 |
| widgets require exported internal symbols | V4, V5 (DLL split) |
| implot/implot3d require exported internal symbols | V4, V5 |
| static split needs group linking | V3 |
| only `GImGui` needs cross-module data import | V1, V4, V5 |
| renderers are safe to make plugins | V4, V5, V6 |
| facade is required only for manual loading | V2 |
