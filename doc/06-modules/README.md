# Functional modules

A functional module is a unit that can be built, versioned and packaged on its own.
Each module gets exactly one document here: `imgui_core.md`, `imgui_widgets.md`, ...

## Per-module document template

```markdown
# <module name>

Status: planned | draft | accepted

## Responsibility
One sentence. What this module owns and what it explicitly does not own.

## Sources
Exact file list taken from the reference tree, with version.

## Public API
What is exported and meant to be consumed by the host application.

## Internal API exposure
Which internal symbols are exported to sibling modules, and why.

## Dependencies
Direct module dependencies and external SDKs.

## Build
Targets, options, presets, standalone build command.

## Variant availability
Which composition variants support this module (V1..V7) and with what limitations.

## Tests
What is verified for this module specifically.
```

## Module list

| Module | Responsibility | Depends on | Status |
|---|---|---|---|
| `imgui_core` | Context, IO, style, draw lists, tables, font atlas build | — | planned (S2) |
| `imgui_widgets` | Built-in widgets (`imgui_widgets.cpp`) | `imgui_core` (internal API) | planned (S2) |
| `imgui_runtime` | Packaging of core + widgets for shared variants (ADR 0005) | — | implemented (S3) |
| `dist_imgui_bundle` | Packaging of all modules into one DLL for V1 | all modules | implemented (S4) |
| `dist_imgui_dyn` | V2 loader + generated facade entry points | `dist_imgui` (at run time) | implemented (S5) |
| `imgui_fonts_stb` | Font facade using `ImFontAtlasGetFontLoaderForStbTruetype()` | `imgui_core` | planned (S2) |
| `imgui_fonts_freetype` | Font facade using `ImGuiFreeType::GetFontLoader()` + vendored `misc/freetype` | `imgui_core`, FreeType 2.15 | planned (S2) |
| `imgui_renderer_gl3` | OpenGL3 draw-data backend, per-viewport rendering | `imgui_core`, GL | planned (S2) |
| `imgui_renderer_dx11` | Direct3D 11 draw-data backend | `imgui_core`, d3d11/dxgi/d3dcompiler | implemented (S6) |
| `imgui_renderer_null` | No-op renderer for tests and CI without a GPU | `imgui_core` | planned (S2) |
| `imgui_platform_win32` | Win32 window/input backend, multi-viewport lifecycle | `imgui_core`, dwmapi | implemented (S6) |
| `imgui_platform_glfw` | GLFW window/input backend, **owns multi-viewport lifecycle** | `imgui_core`, GLFW 3.5.1 | implemented (S2) |
| `imgui_ext_implot` | ImPlot 1.1 as a module | `imgui_core`, `imgui_demo` (internal API) | implemented (S6) |
| `imgui_ext_implot3d` | ImPlot3D 0.5 as a module | `imgui_core`, `imgui_demo` (internal API) | implemented (S6) |
| `imgui_demo` | **Primary conformance test**; demo windows (`imgui_demo.cpp`) | `imgui_core` (public API only) | planned (S2) |
| `dist_imgui_abi` | Shared ABI hash and module descriptors | — | planned (S2) |
| `dist_imgui_facade` | Generated C-ABI table and facade headers (V2) | all modules | implemented (S5) |
| `dist_imgui_loader` | Typed open/close helpers for every module kind (ADR 0009) | OS loader | implemented (S8) |
| `imgui_display_glfw_gl3` | Display module: window + GL context + platform + renderer (ADR 0010) | `imgui_platform_glfw`, `imgui_renderer_gl3` | implemented (S8) |
| `imgui_display_win32_dx11` | Display module: Win32 window + D3D11 device/swap chain + platform + renderer | `imgui_platform_win32`, `imgui_renderer_dx11` | implemented (S8) |
| `dist_imgui_widget_tunnel` | Client half of the widget tunnel: calls by name, reflection (ADR 0012) | — | implemented (S8) |
| `imgui_widgets_tunnel` | Generated Dear ImGui table of the tunnel: 284 adapters + signatures | `imgui_widgets` | implemented (S8) |
| `imgui_custom_widgets` | Example custom widget (`GradientButton`) with its own tunnel table | `imgui_widgets` | example (S8) |
| `dist_imgui_host_services` | Host side of the isolated plugin contract: C services table over ImGui and the tunnel registry (ADR 0018) | `imgui_core`, `imgui_widgets`, `dist_imgui_widget_tunnel` | implemented (0.2) |
| `imgui_renderer_vulkan` | Vulkan draw-data backend (ADR 0016) | `imgui_core`, Vulkan loader | implemented (S10) |
| `imgui_display_glfw_vulkan` | Display module: GLFW window + Vulkan instance/device/swap chain + platform + renderer | `imgui_platform_glfw` (bundled), `imgui_renderer_vulkan` (bundled) | implemented (S10) |

## Font module duality

`imgui_fonts_stb` and `imgui_fonts_freetype` implement the same interface and are interchangeable
(ADR 0003). Both are built from one facade source with the rasterizer selected at init time through
`ImFontAtlas::SetFontLoader()`. `IMGUI_ENABLE_FREETYPE` is deliberately **not** defined in
`imgui_core`: the choice must belong to the font module, not to the core.

`TBD` means the decision is still open and must be settled by an ADR before implementation.
