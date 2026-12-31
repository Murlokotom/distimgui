# 00. Overview

`distimgui` packages Dear ImGui as independently buildable functional units and offers orthogonal
options for how those units are assembled, plus a small application helper (`distimgui::Runner`)
for windows, runtime switching, plugin loading and screenshots.

## Concepts

- **Single owner of Dear ImGui context**: `imgui.cpp`/`imgui_draw.cpp`/`imgui_tables.cpp`/
  `imgui_widgets.cpp`, `misc/cpp/imgui_stdlib.cpp` and the demo are compiled into exactly one runtime
  library per process.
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
- **Font plugins / font drivers**: `FONT_PLUGIN=ON` builds `stb_truetype` and `freetype` façade
  plugins (the atlas stays in core); without it fonts are built into the runtime or are separate
  font DLLs in `SEPARATED_SHARED`. Both rasterizers can register themselves and be selected at
  runtime by name.
- **Isolated plugins**: `IPLUGIN_SUPPORT=ON` provides the C ABI loader, host services v7, trusted
  Dear ImGui plugin class (real headers, generated function table, ABI probe and recovery),
  driver-independent texture formats/Runner helpers, widget tunnel, UI tunnel v6, broker
  client/executable (Windows) and tunnel table generator. Isolated widgets run with their own
  heap/CRT and can be built by a different compiler.
- **Widget plugin repositories**: each builds `STATIC` archives, `SHARED` DLLs linked to the host
  runtime, or `IPLUGIN` isolated DLLs from one shared public header selected by mode macros.
- **Runner and display helpers**: `distimgui::Runner` (`include/sdk/distimgui_runner.hpp`) creates
  windows, switches visual backend and font rasterizer, loads/unloads isolated plugins and captures
  screenshots; the display C API provides `distimgui_display_create/new_frame/present/run` and
  `distimgui_display_screenshot[_rgba]` (BMP/RGBA8 capture for visual debugging).

## Constraints

- Windows MinGW-w64 (UCRT64) GCC/Clang and Linux GCC/Clang; MSVC is outside the primary path.
- Shared CRT only for libraries that share objects with the host; static CRT flags are not used
  there. Isolated plugins own their heap and may use their own runtime.
- Dear ImGui 1.93.1 or newer; pinned sources are verified by sha256.
- The broker process is Windows only (named shared memory/events); other platforms build the rest
  of `IPLUGIN_SUPPORT`.

See [05-build-system.md](05-build-system.md), [10-build-variants-guide.md](10-build-variants-guide.md),
[16-plugin-isolation.md](16-plugin-isolation.md) and [17-runner-and-display.md](17-runner-and-display.md).
