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
| `imgui_fonts` | Font facade over the public API: loading, config, atlas lifecycle | `imgui_core` | planned (S2) |
| `imgui_renderer_gl3` | OpenGL3 draw-data backend | `imgui_core` | planned (S2) |
| `imgui_renderer_dx11` | Direct3D 11 draw-data backend | `imgui_core` | planned (S2) |
| `imgui_renderer_null` | No-op renderer for tests and CI without a GPU | `imgui_core` | planned (S2) |
| `imgui_platform_win32` | Win32 window/input backend | `imgui_core` | planned (S6) |
| `imgui_platform_glfw` | GLFW window/input backend | `imgui_core` | TBD |
| `imgui_ext_implot` | ImPlot 1.1 as a module | `imgui_core` (internal API) | planned (S6) |
| `imgui_ext_implot3d` | ImPlot3D 0.5 as a module | `imgui_core` (internal API) | planned (S6) |
| `imgui_demo` | **Primary conformance test**; demo windows (`imgui_demo.cpp`) | `imgui_core` (public API only) | planned (S2) |
| `dist_imgui_abi` | Generated C-ABI table, facade headers, module loader | all modules | planned (S5) |

`TBD` means the decision is still open and must be settled by an ADR before implementation.
