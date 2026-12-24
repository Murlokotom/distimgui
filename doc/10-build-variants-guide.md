# 10. Build variants — practical guide

Status: draft
Stage: S7

Everything a consumer or a maintainer needs in order to configure, build, install and use a
composition. The per-variant documents in `04-variants/` explain *why* each shape exists; this guide
explains *how* to operate it.

## 1. Choosing a composition

| Need | Variant | Why |
|---|---|---|
| simplest possible integration, one binary | **V3** static archives | no DLL, no loader, no ABI machinery |
| ship a DLL, host links it normally | **V1** monolithic DLL | one file, import library, ordinary linking |
| start without the library, or swap the file | **V2** monolithic DLL + facade | `LoadLibrary`, generated forwarders, ABI refusal |
| every module independently replaceable | **V4** module DLLs | 8–13 DLLs, lockstep |
| runtime must be inside the executable, periphery swappable | **V5** static runtime + plugins | executable exports the runtime, plugins import it |
| only the graphics driver must be swappable | **V6** hybrid | renderers (and plots) as plugins, everything else static |
| smaller shipping build, fewer features | **V7** compile-time profile | no obsolete API, no demo module |

Rule of thumb: **V3** unless a DLL is required; **V4** when modules must ship separately; **V6** when
the driver is the only thing that changes.

## 1.1 Where the third-party sources come from

The sources are not committed (ADR 0017). `cmake --preset ...` downloads the pinned Dear ImGui,
ImPlot and ImPlot3D archives once, verifies their sha256 and caches them in `DISTIMGUI_VENDOR_CACHE`
(default `<build>/_vendor`). Offline:

```bash
cmake -DDISTIMGUI_VENDOR_MODE=external \
      -DDISTIMGUI_IMGUI_DIR=/src/imgui \
      -DDISTIMGUI_IMPLOT_DIR=/src/implot \
      -DDISTIMGUI_IMPLOT3D_DIR=/src/implot3d --preset mingw-debug
```

See [15-installation.md](15-installation.md) for every installation method.

## 2. Prerequisites

| Requirement | Version | Notes |
|---|---|---|
| CMake | ≥ 3.20 | 4.5.1 tested |
| Ninja | ≥ 1.10 | 1.13.2 tested |
| MinGW-w64 GCC | ≥ 13 | 16.2.0 (UCRT64) tested |
| MinGW-w64 Clang | ≥ 18 | 23.1.5 tested, `clang-debug` preset |
| GLFW | 3.4+ | `mingw-w64-ucrt-x86_64-glfw` |
| FreeType | 2.12+ | `mingw-w64-ucrt-x86_64-freetype` |
| Python 3 + libclang | any 3.x | only for V2/V5 facade generation |
| Direct3D 11 headers/libs | — | shipped with MinGW-w64 |

`PATH` must contain `C:\msys64\ucrt64\bin` (all presets prepend it themselves). MSVC is not
supported: the whole design avoids `dllexport`/`dllimport` and `/DELAYLOAD`.

## 3. Common options

| Option | Default | Meaning |
|---|---|---|
| `DISTIMGUI_BUILD_TESTS` | ON | golden host and its CTest registration |
| `DISTIMGUI_BUILD_EXAMPLES` | ON | interactive demo application |
| `DISTIMGUI_BUILD_PLATFORM_GLFW` | ON | `imgui_platform_glfw` |
| `DISTIMGUI_BUILD_RENDERER_GL3` | ON | `imgui_renderer_gl3` |
| `DISTIMGUI_BUILD_PLATFORM_WIN32` | ON | `imgui_platform_win32` (Windows only) |
| `DISTIMGUI_BUILD_RENDERER_DX11` | ON | `imgui_renderer_dx11` (Windows only) |
| `DISTIMGUI_BUILD_DEMO_DX11` | ON | Win32 + DX11 demo (Windows, non-monolithic) |
| `DISTIMGUI_ENABLE_INSTALL` | ON | CMake package + CPack |
| `DISTIMGUI_LIBCLANG` | `C:/msys64/ucrt64/bin` | directory with `libclang.dll` |

Composition selectors (mutually exclusive):

| Option | Effect |
|---|---|
| *(none)* | **V3**: static archives |
| `DISTIMGUI_MONOLITHIC=ON` | **V1**: one shared bundle |
| `DISTIMGUI_MONOLITHIC=ON DISTIMGUI_V2=ON` | **V2**: bundle + facade + loader |
| `DISTIMGUI_SHARED_MODULES=ON` | **V4**: runtime and periphery as DLLs |
| `DISTIMGUI_V5=ON` | **V5**: runtime static, periphery as plugins |
| `DISTIMGUI_V6=ON` | **V6**: runtime + periphery static, renderers and plots as plugins |
| `DISTIMGUI_PROFILE=minimal` | **V7**: no obsolete API, no demo module |

Supporting options: `DISTIMGUI_SHARED_RUNTIME` (V3 helper that makes only core+widgets a DLL),
`DISTIMGUI_V5_PLUGINS` / `DISTIMGUI_V6_PLUGINS` (two-pass control), `DISTIMGUI_BUNDLE_FONT`
(`stb`/`freetype` inside a monolithic bundle).

## 4. Presets

| Preset | Composition | Build directory |
|---|---|---|
| `mingw-debug` | V3 static | `build/mingw-debug` |
| `mingw-release` | V3 static, optimised | `build/mingw-release` |
| `clang-debug` | V3 static, clang | `build/clang-debug` |
| `mingw-debug-shared` | core+widgets DLL, periphery static | `build/mingw-debug-shared` |
| `mingw-debug-v1` | V1 monolithic DLL | `build/mingw-debug-v1` |
| `mingw-debug-v2` | V2 facade | `build/mingw-debug-v2` |
| `mingw-debug-v4` | V4 module DLLs | `build/mingw-debug-v4` |
| `mingw-debug-v5` | V5 plugins | `build/mingw-debug-v5` |
| `mingw-debug-v6` | V6 hybrid | `build/mingw-debug-v6` |
| `mingw-debug-v7` | V7 minimal profile | `build/mingw-debug-v7` |

## 5. Variant reference

### V3 — static archives

```bash
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

Modules: `imgui_core`, `imgui_widgets`, `imgui_demo`, `imgui_fonts_stb`, `imgui_fonts_freetype`,
`imgui_renderer_null`, `imgui_platform_glfw`, `imgui_renderer_gl3`, `imgui_platform_win32`,
`imgui_renderer_dx11`, `imgui_ext_implot`, `imgui_ext_implot3d`, `dist_imgui_abi` — all static.

Artifacts: `build/mingw-debug/modules/*/lib*.a`, executables in `tests/host` and `examples/`.

Consumer (in-tree):

```cmake
add_subdirectory(path/to/distributed_imgui)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb
    imgui_platform_glfw imgui_renderer_gl3)
```

Tests (5): `abi_stb`, `abi_freetype`, `golden_stb`, `golden_freetype`, `shared_crt`.

### V1 — monolithic DLL with an import library

```bash
cmake --preset mingw-debug-v1
cmake --build --preset mingw-debug-v1
```

Flag: `DISTIMGUI_MONOLITHIC=ON`. Bundle contains core, widgets, demo, null renderer, GLFW platform,
GL3 renderer, one font module (`DISTIMGUI_BUNDLE_FONT`, default `stb`) and the external libraries.

Artifacts: `libdist_imgui.dll` (~6.2 MB Debug) + `libdist_imgui.dll.a`; the host is ~478 KB.

Consumer:

```cmake
add_subdirectory(path/to/distributed_imgui)
target_link_libraries(app PRIVATE dist_imgui)
```

Ship `libdist_imgui.dll` next to the executable. Tests (3): `abi_stb`, `golden_stb`, `shared_crt`.

### V2 — monolithic DLL loaded at run time

```bash
cmake --preset mingw-debug-v2
cmake --build --preset mingw-debug-v2
```

Flags: `DISTIMGUI_MONOLITHIC=ON DISTIMGUI_V2=ON`. Requires Python + libclang.

Generated: `build/mingw-debug-v2/facade/` — `distimgui_api_table.h/.cpp`,
`distimgui_api_bindings.cpp`, `include/imgui.h`, `include/dist/*.h`, `coverage.txt`.

Consumer:

```cmake
target_include_directories(app BEFORE PRIVATE "${CMAKE_BINARY_DIR}/facade/include")
target_include_directories(app PRIVATE "${PROJECT_SOURCE_DIR}/distributed_imgui/include")
target_link_libraries(app PRIVATE dist_imgui_dyn)   # no Dear ImGui import library
```

```cpp
#include "dyn/distimgui_dyn.h"
int main()
{
    if (distimgui_dynamic_load(nullptr) != 0) { return 1; }  // DISTIMGUI_LIBRARY or default name
    ImGui::CreateContext();
    ...
}
```

Return codes: 1 cannot load, 2 table symbol missing, 3 null table, 4 hash symbol missing,
5 **ABI mismatch**. Tests (4): `abi_stb`, `golden_stb`, `negative_abi_stb`, `shared_crt`.

### V4 — per-module DLLs

```bash
cmake --preset mingw-debug-v4
cmake --build --preset mingw-debug-v4
```

Flag: `DISTIMGUI_SHARED_MODULES=ON` (implies `DISTIMGUI_SHARED_RUNTIME=ON`).

DLLs: `libimgui_runtime.dll` (core + widgets, ADR 0005), `libimgui_demo.dll`,
`libimgui_fonts_stb.dll`, `libimgui_fonts_freetype.dll`, `libimgui_renderer_null.dll`,
`libimgui_platform_glfw.dll`, `libimgui_renderer_gl3.dll`, `libimgui_platform_win32.dll`,
`libimgui_renderer_dx11.dll`, `libimgui_ext_implot.dll`, `libimgui_ext_implot3d.dll`.

Consumer: link the same target names; all DLLs must sit next to the executable.

Tests (5): `abi_stb`, `abi_freetype`, `golden_stb`, `golden_freetype`, `shared_crt`.

### V5 — static runtime, plugins

Two passes are mandatory (ADR 0007):

```bash
cmake -DSOURCE_DIR=<repo> -DPRESET=mingw-debug-v5 -P tools/build_v5.cmake
```

Pass 1 links `dist_imgui_test_host_stb` and generates `runtime_exports.def` (2446 symbols) plus the
import library; pass 2 links the plugin DLLs and runs the tests.

Plugins: demo, fonts (stb + freetype), null renderer, ImPlot, ImPlot3D, GLFW, GL3, Win32, DX11.
The executable contains core + widgets and loads plugins listed in `DISTIMGUI_V5_MODULES`
(comma-separated DLL names, compile-time).

Tests (3): `abi_v5`, `golden_v5`, `shared_crt`. Not packaged (ADR 0008 note, risks R8).

### V6 — hybrid

```bash
cmake -DSOURCE_DIR=<repo> -DPRESET=mingw-debug-v6 \
      -DEXE_TARGET=dist_imgui_switch_demo \
      -DPLUGINS_OPTION=DISTIMGUI_V6_PLUGINS \
      -P tools/build_v5.cmake
```

The executable is `examples/backend_switch_demo`: the platform module owns the window (ADR 0008),
both backends are created on it, a combobox switches the renderer plugin and checkboxes load/unload
the plot plugins.

Artifacts in `build/mingw-debug-v6/v6/bin/`: `dist_imgui_switch_demo.exe`, `libimgui_renderer_gl3.dll`,
`libimgui_renderer_dx11.dll`, `libimgui_ext_implot.dll`, `libimgui_ext_implot3d.dll`.

Environment: `DISTIMGUI_SWITCH_SMOKE=1` runs the scripted pass (CI). Tests (2): `switch_smoke`,
`shared_crt`.

### V7 — compile-time profile

```bash
cmake --preset mingw-debug-v7      # DISTIMGUI_PROFILE=minimal
cmake --build --preset mingw-debug-v7
```

No demo module, `IMGUI_DISABLE_OBSOLETE_FUNCTIONS` as a **PUBLIC** definition. Tests (2):
`profile_smoke`, `shared_crt`. The golden demo cannot run here by construction.

## 6. Module reference

| Module target | Sources | Depends on | Notes |
|---|---|---|---|
| `dist_imgui_abi` | generated hash | — | linked into every module |
| `imgui_core` | `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp` | — | the only owner of `imgui.cpp` |
| `imgui_widgets` | `imgui_widgets.cpp` | core | bidirectional coupling |
| `imgui_demo` | `imgui_demo.cpp` + `demo_window.cpp` | core | conformance test |
| `imgui_fonts_stb` | `fonts_stb.cpp` | core | stubs-free rasterizer |
| `imgui_fonts_freetype` | `fonts_freetype.cpp` + `misc/freetype` | core, FreeType | |
| `imgui_renderer_null` | `renderer_null.cpp` + `imgui_impl_null.cpp` | core | headless |
| `imgui_platform_glfw` | `platform_glfw.cpp` + `imgui_impl_glfw.cpp` | core, GLFW | owns the window |
| `imgui_renderer_gl3` | `renderer_gl3.cpp` + `imgui_impl_opengl3.cpp` | core, OpenGL | `#version 150` |
| `imgui_platform_win32` | `platform_win32.cpp` + `imgui_impl_win32.cpp` | core, dwmapi | consumes an HWND |
| `imgui_renderer_dx11` | `renderer_dx11.cpp` + `imgui_impl_dx11.cpp` | core, d3d11/dxgi/d3dcompiler | |
| `imgui_ext_implot` | `ext_implot.cpp` + ImPlot 1.1 | core, demo | one-way internal API |
| `imgui_ext_implot3d` | `ext_implot3d.cpp` + ImPlot3D 0.5 | core, demo | one-way internal API |

Packaging-only targets: `dist_imgui` (V1/V2 bundle), `dist_imgui_dyn` (V2 loader),
`imgui_runtime` (V4 core+widgets DLL), `imgui_runtime_static` (V5/V6 runtime),
`dist_imgui_v5` (V5 loader).

## 7. Consumer cookbook

### 7.1 `add_subdirectory`

```cmake
set(DISTIMGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISTIMGUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(external/distimgui)      # the checkout, wherever it lives

add_executable(app main.cpp)
target_link_libraries(app PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_platform_glfw imgui_renderer_gl3)
```

Initialisation is always explicit:

```cpp
ImGui::CreateContext();
distimgui_fonts_apply();                       // installs the rasterizer
ImGui::GetIO().Fonts->AddFontFromFileTTF(...);
distimgui_platform_init(window_or_null, 1);    // null for V6+ (the module owns the window)
distimgui_renderer_init(nullptr);              // distimgui_dx11_init* for the DX11 module
```

Frame loop: `platform_new_frame` → `renderer_new_frame` → `ImGui::NewFrame` → UI → `Render` →
`renderer_render_draw_data` → `platform_update_windows`.

### 7.2 Installed package

```bash
cmake --install build/mingw-debug --prefix C:/sdk/distimgui
```

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE
    DistImgui::imgui_core DistImgui::imgui_widgets
    DistImgui::imgui_fonts_stb DistImgui::imgui_renderer_null)
```

Layout: `include/` (dist, third_party), `lib/` (archives or DLLs + import libraries),
`lib/cmake/DistImgui/`. Not packaged: V5, V6, minimal profile.

### 7.3 Manual linking (no CMake)

```bash
g++ -std=c++20 -I include -I include/third_party/imgui app.cpp \
    -Wl,--start-group libimgui_core.a libimgui_widgets.a -Wl,--end-group \
    libimgui_fonts_stb.a libimgui_renderer_null.a libdist_imgui_abi.a -o app.exe
```

The group resolves the core↔widgets cycle; without it the linker may not see core symbols when
widgets references them.

## 7.3b Display modules — no graphics headers in the application

A display module owns the window, the context and the renderer:

```c
#include "dist/distimgui_display.h"
distimgui_display* display = nullptr;
distimgui_display_create(&desc, &display);
while (distimgui_display_new_frame(display) == 0)
{
    ImGui::NewFrame();
    /* your UI */
    ImGui::Render();
    distimgui_display_present(display);
}
distimgui_display_destroy(display);
```

Or let the module run the loop: `distimgui_display_run(display, ui_callback, user)`.
Available: `imgui_display_glfw_gl3`, `imgui_display_win32_dx11`. The application includes neither
OpenGL, Direct3D, GLFW nor Win32.

## 7.4 Loading modules at run time

Link `DistImgui::dist_imgui_loader` (or `dist_imgui_loader` with `add_subdirectory`) and never call
`LoadLibrary`/`dlopen` yourself:

```c
#include "loader/distimgui_loader.h"

distimgui_fonts* fonts = distimgui_loader_fonts_open("libimgui_fonts_freetype.dll");
if (fonts == nullptr) { fprintf(stderr, "%s\n", distimgui_loader_error()); return 1; }
distimgui_loader_fonts_apply(fonts);

distimgui_plot* plot = distimgui_loader_plot_open("libimgui_ext_implot.dll");
distimgui_loader_plot_init(plot);          /* context */
...                                         /* distimgui_loader_plot_demo(plot, 1) each frame */
distimgui_loader_plot_shutdown(plot);
distimgui_loader_plot_close(plot);
```

Handles offered: `fonts`, `plot` (ImPlot or ImPlot3D, kind detected), `renderer`, `platform`.
The ABI hash is verified inside `open`; a mismatch is reported by `distimgui_loader_error()`.

## 7.5 A static build with external plugins (S8-3)

```bash
cmake -DSOURCE_DIR=<repo> -DPRESET=mingw-debug-ext \
      -DEXE_TARGET=dist_imgui_ext_plugin_test \
      -DPLUGINS_OPTION=DISTIMGUI_EXT_PLUGINS_DLLS \
      -P tools/build_v5.cmake
```

Links ImGui statically, exports the runtime from the executable and builds ImPlot/ImPlot3D as DLLs
that import it. The application loads them with `distimgui_loader_plot_open()`; options:
`DISTIMGUI_EXT_PLUGINS=ON`, `DISTIMGUI_EXT_PLUGINS_DLLS` for the second pass (ADR 0011).

## 7.6 Calling widgets by name (S8-4)

Link `dist_imgui_widget_tunnel` (client) and, for the Dear ImGui table, `imgui_widgets_tunnel`:

```c
distimgui_tunnel_register_imgui();          /* once, after ImGui::CreateContext */

distimgui_call* call = distimgui_call_begin("imgui", "Checkbox");
distimgui_call_push_str(call, "wireframe");
distimgui_call_push_bool(call, &wireframe); /* in/out, the module writes it back */
int changed = 0;
distimgui_call_exec(call, &changed);
distimgui_call_end(call);
```

Slots are positional, a prefix is enough (the rest comes from the header's defaults), arrays are one
slot with a count, and `distimgui_call_describe()` reports kinds and arity.

A widget that Dear ImGui does not have is another table, not another ABI. The worked example is
`modules/imgui_custom_widgets` (`GradientButton`, `examples`-grade, linked only by its test):

```c
distimgui_tunnel_register_custom_widgets();
distimgui_call* call = distimgui_call_begin("custom", "GradientButton");
distimgui_call_push_str(call, "deploy");       /* label: required */
distimgui_call_push_vec4(call, top_rgba);      /* optional from here */
int pressed = 0;
distimgui_call_exec(call, &pressed);
```

Full contract: [11-widget-tunnel.md](11-widget-tunnel.md), ADR 0012.

## 7.7 Vulkan (S10, ADR 0016)

```bash
cmake --preset mingw-debug-vulkan      # DISTIMGUI_BUILD_RENDERER_VULKAN=ON
cmake --build --preset mingw-debug-vulkan
ctest --test-dir build/mingw-debug-vulkan -R vulkan
```

Needs the Vulkan loader and headers: `pacman -S mingw-w64-ucrt-x86_64-vulkan-devel`. Two modules are
built: `imgui_renderer_vulkan` (for applications with their own swap chain, drawing through
`distimgui_vulkan_render_draw_data(draw_data, command_buffer)`) and `imgui_display_glfw_vulkan` (the
same two-call frame loop as every other display module). `examples/demo_display` gains a third
executable, `demo_display_vulkan`, whose smoke test is skipped when no Vulkan device exists.

## 8. Manual-testing switches

| Variable | Where | Effect |
|---|---|---|
| `DISTIMGUI_DEMO_VIEWPORTS=0` | demo apps | disable multi-viewport |
| `DISTIMGUI_DEMO_MINIMAL=1` | demo apps | minimal window instead of the demo |
| `DISTIMGUI_DEMO_SHOW_PLOTS=1` | demo apps | open ImPlot/ImPlot3D immediately |
| `DISTIMGUI_DEMO_CAPTURE=<file.ppm>` | demo apps | write a framebuffer screenshot and exit |
| `DISTIMGUI_DEMO_CAPTURE_FRAME=N` | demo apps | frame to capture (default 60) |
| `DISTIMGUI_SWITCH_SMOKE=1` | V6 demo | scripted driver/plot swap, exit 0 on success |
| `DISTIMGUI_LIBRARY=<path>` | V2 host | load a specific DLL instead of the default name |

## 9. Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `Failed to initialize OpenGL loader!` | GL context not current, or a legacy context | make the context current before `renderer_init`; use a 3.2 core context |
| Crash inside the GPU driver on the first draw | GL3 backend initialised with `#version 130` on a core profile | the renderer module passes `#version 150`; keep contexts at 3.2+ core |
| Crash in `ImGui_ImplGlfw_UpdateMouseData` after switching a renderer | stale platform viewport data | re-init the platform backend together with the renderer |
| `undefined reference` to ImGui symbols in a plugin | plugin linked a static copy instead of the executable's import library | link the executable's import library; see `tools/gen_def.cmake` |
| Plugin cannot find a symbol the executable exports | executable export set generated from one library only | pass every static library to `gen_def.cmake` |
| `no rule to make target '...runtime_exports.a'` | single-pass build of V5/V6 | use `tools/build_v5.cmake` |
| Golden test fails after a host change | baselines are sensitive to the host | regenerate deliberately with `--update-golden` in its own commit |
| `ABI mismatch` at load | modules from different builds | rebuild every module; the hash covers headers and profile |

## 10. Verification

```bash
cmake -DSOURCE_DIR=. -P tools/run_ci.cmake
```

Builds all seven compositions (two-pass scripts included), compares frame hashes of V1..V5 against
V3, runs the shared-CRT test everywhere, installs the package and builds the consumer against it,
then clones the repository and builds that clone. `-DSKIP_CLONE=ON` / `-DSKIP_PACKAGE=ON` shorten the
run.

## 11. File layout

```
distributed_imgui/
├── CMakeLists.txt              options, composition selection, packaging
├── CMakePresets.json           one preset per composition
├── cmake/                      module helper, ABI hash, .def generator, CRT check, package config
├── include/                    contract headers (dist/, dyn/, v5/)
├── modules/<module>/           one standalone CMake project per functional module
├── third_party/                our test font only; imgui/implot/implot3d are downloaded or external
├── tests/                      golden host, package consumer, profile smoke
├── examples/                   demo app (GLFW/GL3), demo app (Win32/DX11), hot-swap demo
├── tools/                      facade generator, V5/V6 bootstrap, CI, .def generator
└── doc/                        this documentation
```

## 12. What is deliberately not here

- No MSVC support (no `__declspec`, no `/DELAYLOAD`, no header patching).
- No Conan/vcpkg recipes; CMake packages and ZIP archives only.
- No ABI stability across Dear ImGui versions: lockstep rebuild is the model.
- V5 and V6 are not packaged; they are validated by tests and shipped as directories.
