# 00. Overview

`distimgui` packages Dear ImGui as independently buildable functional units and offers orthogonal
options for how those units are assembled.

## Concepts

- **Single owner of Dear ImGui context**: `imgui.cpp`/`imgui_draw.cpp`/`imgui_tables.cpp`/
  `imgui_widgets.cpp` plus the demo are compiled into exactly one runtime library per process.
- **Packing modes**: how the runtime and its parts are delivered:
  - `SINGLE_STATIC`: one `.a` with core, widgets, demo, fonts, selected backend, ImPlot/ImPlot3D and
    the `IPLUGIN_SUPPORT` infrastructure;
  - `SINGLE_SHARED`: one DLL + import library with the same contents;
  - `SEPARATED_SHARED`: a core+widgets runtime DLL plus separate font, platform/renderer/display,
    ImPlot and ImPlot3D DLLs, and static host-side isolated-plugin libraries.
- **Backends**: a canonical `RENDERER_PLATFORM` pair (for example `OPENGL3_GLFW`) selected by
  `BACKEND`. The null backend is always available for headless tests and is not a `BACKEND` value.
- **Backend plugins**: `BACKEND_PLUGIN=ON` builds each selected backend as a separate non-isolated
  DLL with registration and runtime selection.
- **Font plugins**: `FONT_PLUGIN=ON` builds `stb` and `freetype` font façade plugins (the atlas
  stays in core).
- **Isolated plugins**: `IPLUGIN_SUPPORT=ON` provides the C ABI loader, host services v5, widget
  tunnel, UI tunnel v4, broker client and broker executable. Isolated widgets run with their own
  heap/CRT and can be built by a different compiler.
- **Widget plugins in three modes**: plugin repositories build `STATIC` archives, `SHARED` DLLs
  linked to the host runtime, or `IPLUGIN` isolated DLLs from the same sources and public header.

## Constraints

- Windows MinGW-w64 (UCRT64) GCC/Clang and Linux GCC/Clang; MSVC is outside the primary path.
- Shared CRT only for libraries that share objects with the host; static CRT flags are not used
  there. Isolated plugins own their heap and may use their own runtime.
- Dear ImGui 1.93.1 or newer; pinned sources are verified by sha256.
