# V1 — monolithic DLL with import library

Status: implemented (stage S4)

Practical instructions (flags, artifacts, consumer recipes): [../10-build-variants-guide.md](../10-build-variants-guide.md).

One shared library containing every functional module; the consumer links an import library and
keeps writing ordinary Dear ImGui code. This is the simplest distribution that still has a binary
boundary.

## 1. Artifacts

```
build/mingw-debug-v1/modules/dist_imgui_bundle/
├── libdist_imgui.dll        6 228 KB   all modules, everything exported
└── libdist_imgui.dll.a      2 013 KB   import library
```

Expected consumer-side sizes (measured):

| Artifact | Size |
|---|---|
| test host linked against the bundle | 478 681 bytes |
| the same host in the static V3 build | 6 133 401 bytes |

## 2. What is inside

| Module | Included |
|---|---|
| `imgui_core` + `imgui_widgets` | yes (one binary, ADR 0005) |
| `imgui_demo` | yes (can be excluded from shipping builds) |
| `imgui_fonts_stb` **or** `imgui_fonts_freetype` | exactly one, chosen at build time |
| `imgui_renderer_null` | yes (headless/testing) |
| `imgui_platform_glfw` | yes |
| `imgui_renderer_gl3` | yes |
| `dist_imgui_abi` | yes |

The font rasterizer is a **build choice of the artifact**, because both font modules export the same
symbols:

```bash
cmake --preset mingw-debug-v1                        # stb flavour (default)
cmake -S . -B build/v1-ft -DDISTIMGUI_MONOLITHIC=ON \
      -DDISTIMGUI_BUNDLE_FONT=freetype               # FreeType flavour
```

Both flavours are verified: each passes its own golden baseline.

## 3. Consumer integration

CMake (in-tree):

```cmake
add_subdirectory(distributed_imgui)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE dist_imgui)
```

CMake (installed/prebuilt): link the import library and add the public include directories:

```cmake
target_include_directories(app PRIVATE
    <dist>/include
    <dist>/third_party/imgui)
target_link_libraries(app PRIVATE <dist>/lib/libdist_imgui.dll.a)
```

Manual link (MinGW):

```bash
g++ -std=c++20 -I include -I include/third_party/imgui main.cpp -L . -ldist_imgui -o app.exe
```

Ship `libdist_imgui.dll` next to `app.exe` (or on `PATH`).

## 4. Initialization

There is no implicit registration; the host calls the entry points explicitly:

```cpp
#include "dist/distimgui_fonts.h"
#include "dist/distimgui_platform.h"
#include "dist/distimgui_renderer.h"
#include "imgui.h"

ImGui::CreateContext();
ImGuiIO& io = ImGui::GetIO();
io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

distimgui_fonts_apply();                       // installs the bundled rasterizer
io.Fonts->AddFontFromFileTTF("font.ttf", 18);  // or AddFontDefault()

distimgui_platform_init(window, 1);
distimgui_renderer_init(nullptr);
distimgui_platform_enable_viewports(1);        // optional, multi-viewport
```

Frame loop: `distimgui_platform_new_frame()` → `distimgui_renderer_new_frame()` → `ImGui::NewFrame()` →
UI → `ImGui::Render()` →
`distimgui_renderer_render_draw_data(ImGui::GetDrawData())` →
`distimgui_platform_update_windows()` (no-op without viewports).

## 5. Verification (measured)

| Check | Result |
|---|---|
| `ctest` (stb flavour) | 2/2: `abi_stb`, `golden_stb` |
| `ctest` (freetype flavour) | 2/2: `abi_freetype`, `golden_freetype` |
| golden vs V3 baselines | byte-identical, same committed files |
| ABI hash across modules | identical (`924dfcdf...`) |
| `CreateContext` in the executable | imported from `libdist_imgui.dll` |
| duplicate core in the executable | none (`DockContextBuildNodesFromSettings` absent) |
| `GImGui` | exported by the bundle |
| interactive demo (`exec/v1-monolithic-dll/demo_app.exe`) | opens the window, renders, exits with code 0 |

Two integration traps were found by running the demo and are fixed:

1. The GL3 backend must be initialised with a GLSL version matching the context:
   a 3.2 core profile rejects the backend's default `#version 130`. The renderer module now
   passes `#version 150`.
2. The frame loop must call the **renderer** `new_frame()` as well as the platform one; skipping
   it leaves the GL3 backend unprepared and crashes inside the driver on the first draw.

## 6. Limitations

- One font rasterizer per artifact; switching requires a different DLL.
- No module swapping at runtime — that is V4/V5 territory.
- Updating Dear ImGui means rebuilding the single artifact (lockstep).
- The export surface is "everything" (`--export-all-symbols`). It is **not** a compatibility
  contract: consumers must use the headers shipped with the DLL, and the ABI hash must match if a
  consumer links modules built separately.
- The DLL is not self-sufficient for windowing: the host still creates the GLFW window and GL
  context and passes the handle to `distimgui_platform_init()`.

## 7. Relation to other variants

- **V3** links the same modules as static archives: no DLL, bigger executable, no ABI machinery.
- **V2** is the same artifact loaded manually through a generated C-ABI facade instead of an import
  library.
- **V4/V5** split the *periphery* (fonts, renderers, platform, ImPlot) into separate DLLs; the core
  and widgets stay together (ADR 0005).
