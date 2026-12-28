# 10. Build guide: packing modes, plugins, examples and installed results

## 1. Choose a packing mode

| Goal | Configure options |
|---|---|
| One static archive, no DLLs | `-DSINGLE_SHARED=OFF -DSINGLE_STATIC=ON` |
| One shared runtime (default) | `-DSINGLE_SHARED=ON` |
| Separate runtime/fonts/backend/plot DLLs | `-DSINGLE_SHARED=OFF -DSEPARATED_SHARED=ON` |

`SEPARATED_SHARED` has the highest priority, then `SINGLE_SHARED`, then `SINGLE_STATIC`.

```mermaid
flowchart LR
    subgraph SingleStatic[SINGLE_STATIC]
        A[libdistimgui.a<br/>core + widgets + demo + fonts + backend + plots + plugin infra]
    end
    subgraph SingleShared[SINGLE_SHARED]
        B[libdistimgui.dll + .dll.a<br/>core + widgets + demo + fonts + backend + plots + plugin infra]
    end
    subgraph Separated[SEPARATED_SHARED]
        C[libimgui_runtime.dll]
        D[libimgui_fonts_stb/freetype.dll]
        E[display/platform/renderer DLLs<br/>or backend plugin DLLs]
        F[libimplot.dll, libimplot3d.dll]
        G[static host libs: loader, host services,<br/>tunnels, ABI]
        C --- D
        C --- E
        C --- F
        C --- G
    end
```

## 2. Configure with hash-addressed build directories

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Build<16 hex>
ctest --test-dir Build<16 hex> --output-on-failure
```

Changing any option produces a different `Build<16 hex>` directory. Use `-DCACHE_DIR=<shared cache>`
to reuse downloaded archives across configurations.

## 3. Recipes and what is installed

Use `cmake --install Build<16 hex> --prefix <prefix>` and see `doc/15-installation.md` for the full
layout.

### 3.1 Default single shared

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release
```

The default backend is `DX11_WIN32` on Windows and `OPENGL3_GLFW` on other platforms.

Install result:

- `lib/libdistimgui.dll.a` + `bin/libdistimgui.dll` (on Linux: `lib/libdistimgui.so`),
  exported as `DistImgui::runtime`;
- interface targets `DistImgui::imgui_core`, `imgui_widgets`, `imgui_demo`,
  `imgui_fonts_stb`, `imgui_fonts_freetype`, `imgui_renderer_null`, `dist_imgui_loader`,
  `dist_imgui_widget_tunnel`, `dist_imgui_host_services`, `dist_imgui_broker_client` (Windows),
  `dist_imgui_abi`, `implot`, `implot3d`;
- `bin/distimgui_demo(.exe)` when `EXAMPLE=ON`; `bin/distimgui_broker(.exe)` on Windows when
  `IPLUGIN_SUPPORT=ON`;
- `include/` public headers, generated `dist/distimgui_config.h`, third-party headers/licenses and
  `VENDOR.md`;
- `lib/cmake/DistImgui/` package files.

### 3.2 Single static

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSINGLE_SHARED=OFF -DSINGLE_STATIC=ON
```

Install result: `lib/libdistimgui.a` (`DistImgui::runtime`) with the same contents as single shared;
interface alias targets; demo and (Windows) broker executables; headers and package. No runtime DLL.
`BACKEND_PLUGIN`/`FONT_PLUGIN` are rejected in this mode.

### 3.3 Separated shared

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSINGLE_SHARED=OFF -DSEPARATED_SHARED=ON
```

Install result:

- `libimgui_runtime` DLL (`DistImgui::runtime`) + static `dist_imgui_abi`;
- `libimgui_fonts_stb.dll`, `libimgui_fonts_freetype.dll` (unless `FONT_PLUGIN=ON`, where they are
  built as font plugins with the same names);
- selected backend modules: `libimgui_platform_<platform>.dll`,
  `libimgui_renderer_<renderer>.dll`, `libimgui_display_<backend>.dll` (or combined
  `libbackend<renderer>_<platform>.dll` with `BACKEND_PLUGIN=ON`);
- `libimplot.dll`, `libimplot3d.dll` when enabled;
- static host libs: `libdist_imgui_loader.a`, `libdist_imgui_widget_tunnel.a`,
  `libdist_imgui_host_services.a`, `libdist_imgui_broker_client.a` (Windows),
  `libimgui_renderer_null.a` for tests;
- `bin/distimgui_broker(.exe)` (Windows), `bin/distimgui_demo(.exe)` if `EXAMPLE=ON`;
- headers and CMake package.

### 3.4 Backend plugins with runtime switching

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSINGLE_SHARED=OFF -DSEPARATED_SHARED=ON \
  -DBACKEND_PLUGIN=ON -DBACKEND=OPENGL3_GLFW;DX11_WIN32
```

Install result: instead of platform/renderer/display DLLs, one combined DLL per selected pair:
`libbackendopengl3_glfw.dll`, `libbackenddx11_win32.dll`. The runtime exports
`distimgui_backend_count/name/current/select`; the demo lists the backends and switches at runtime
(`distimgui::Runner::RequestBackend` does the same safely around the frame boundary).

### 3.5 Font plugins

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release -DFONT_PLUGIN=ON
```

Install result: `libimgui_fonts_stb.dll` and `libimgui_fonts_freetype.dll` façade DLLs plus the
single runtime. Both register themselves when loaded; select with
`distimgui_fonts_select("stb_truetype" | "freetype")` before adding fonts or dynamically with
`Runner::RequestFontDriver`.

### 3.6 Optional libraries

- `-DINCLUDE_IMPLOT=OFF`, `-DINCLUDE_IMPLOT3D=OFF` — remove the corresponding sources/targets/DLLs.
- `-DIPLUGIN_SUPPORT=OFF` — removes loader/host services/UI tunnel/widget tunnel/generated tunnel
  table/broker; `IPLUGIN` plugins fail configure.
- `-DEXAMPLE=OFF` — removes the demo executable (and `imgui_demo.cpp` is no longer required).
- `-DDISTIMGUI_BUILD_TESTS=OFF` — skips test targets.

### 3.7 Sources and offline builds

```bash
python tools/configure.py -G Ninja \
  -DIMGUI_DIR=E:/src/imgui -DIMPLOT_DIR=E:/src/implot -DIMPLOT3D_DIR=E:/src/implot3d
```

Each directory must directly contain the library `.cpp`/`.h` files. Without them configure downloads
pinned archives into `CACHE_DIR` (default `<build>/_vendor`) and verifies hashes. Dear ImGui must be
1.93.1 or newer; `imgui_demo.cpp` is required only for `EXAMPLE=ON`.

## 4. Installing and consuming

`cmake --install Build<16 hex>` installs to `<repo>/exec/<Debug|Release>` by default and copies
missing Windows runtime DLLs next to the installed binaries. Use `--prefix` for another location.

```bash
cmake --install Build<16 hex> --prefix E:/prefix/distimgui
```

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE DistImgui::runtime)
```

Windows consumers need `libdistimgui.dll` (and any separate backend/font/plot DLLs) next to the
executable or on `PATH`. Plugin repositories are configured with
`-DDistImgui_DIR=<prefix>/lib/cmake/DistImgui`.

### 4.1 In-tree `add_subdirectory`

A parent project can include `distributed_imgui` and widget plugin projects directly; in-tree
`DistImgui::*` aliases match the installed target names, and plugin CMake skips `find_package` when
`DistImgui::runtime` already exists:

```cmake
set(SEPARATED_SHARED ON CACHE BOOL "" FORCE)
set(SINGLE_SHARED OFF CACHE BOOL "" FORCE)
set(BACKEND "OPENGL3_GLFW;DX11_WIN32" CACHE STRING "" FORCE)
set(BACKEND_PLUGIN ON CACHE BOOL "" FORCE)
add_subdirectory(../distributed_imgui distributed_imgui)

set(STATIC OFF CACHE BOOL "" FORCE)
set(SHARED OFF CACHE BOOL "" FORCE)
set(IPLUGIN ON CACHE BOOL "" FORCE)
add_subdirectory(path/to/widget_plugin widget_plugin)
```

A parent project can install its own targets together with distimgui and the plugin through
`cmake --install build`; enabling `DISTIMGUI_ENABLE_INSTALL` includes distimgui's install rules.
See `doc/17-runner-and-display.md` for the `distimgui::Runner` helper (window, backend/font
switching, plugin load/unload, screenshots).

## 5. Widget plugins

Each widget plugin has independent options `STATIC`, `SHARED`, `IPLUGIN` (all `ON` by default) and
produces distinct library names and CMake targets:

| Mode | Output | Installed target | Requirements |
|---|---|---|---|
| `STATIC` | `libdistimgui_<name>_static.a` | `<Package>::plugin_static` | same compiler/CRT/ABI; any packing |
| `SHARED` | `libdistimgui_<name>_shared.dll` + import lib | `<Package>::plugin_shared` | same compiler/CRT/ABI; `SINGLE_SHARED`/`SEPARATED_SHARED` |
| `IPLUGIN` | `libdistimgui_<name>_iplugin.dll` | `<Package>::plugin_iplugin` | `DistImgui_IPLUGIN_SUPPORT=ON`; cross-compiler allowed |

Each plugin installs `include/<header>` and `lib/cmake/<Package>/`. Examples are built per enabled
mode as `<name>_demo_static`, `<name>_demo_shared`, `<name>_demo_iplugin`; tests per mode plus
`*_no_host_imports` and `*_mode_parity`.

## 6. Dear ImGui compile-time variants (helper imconfig)

distimgui never edits the vendored Dear ImGui tree. Configure generates a helper header
`<build>/generated/distimgui_imconfig.h` and every target that includes Dear ImGui headers receives
it through the exported interface target `DistImgui::imgui_config`:

- compile definition `IMGUI_USER_CONFIG="distimgui_imconfig.h"`;
- include directory `<build>/generated` (build tree) or `include/third_party/imgui` (installed
  package, where the same header is installed as `distimgui_imconfig.h`).

Upstream `imgui.h` includes `IMGUI_USER_CONFIG` before its own `imconfig.h`, so the vendored
`imconfig.h` stays untouched. All distimgui targets link `DistImgui::imgui_config` PUBLIC; widget
plugin repositories link it PUBLIC in every mode, including `IPLUGIN`, because isolated plugins
still include Dear ImGui headers for types, enums and draw structures. The generated header also
defines `DISTIMGUI_IMCONFIG_*` booleans (mirrored in `dist/distimgui_config.h`) and the installed
package exposes `DistImgui_IMCONFIG` for diagnostics.

### 6.1 Supported options

| CMake option | Default | Emitted macro | Affects plugins | Notes |
|---|---|---|---|---|
| `DISTIMGUI_IMCONFIG_DRAW_IDX_32` | `ON` | `#define ImDrawIdx unsigned int` (off: upstream 16-bit `unsigned short`) | **Yes — layout** | `ImDrawIdx` is embedded in `ImDrawList`/`ImDrawData` and vertex/index buffers. Every plugin mode includes the Dear ImGui headers, so the host and all plugins must agree; all bundled renderer backends support 32-bit indices. |
| `DISTIMGUI_IMCONFIG_WCHAR32` | `OFF` | `#define IMGUI_USE_WCHAR32` | **Yes — layout/API** | Changes `ImWchar` from `unsigned short` to `unsigned int` (Unicode planes 1-16) and every font/glyph-range API or struct using it; plugins handling `ImWchar`/`ImWchar32` must be compiled with the same setting. |
| `DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS` | `OFF` | `#define IMGUI_DISABLE_DEBUG_TOOLS` | No (API surface only) | Strips metrics/debugger/debug-log tools and hides `DebugLog`/`DebugLogV` declarations. `gen_tunnel.py` parses imgui.h with the generated config and additionally skips `DebugTextEncoding`/`DebugFlashStyleColor` (declared unconditionally but only implemented with debug tools on), so the widget tunnel table still links. Widget plugin APIs are unchanged. |
| `DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER` | `OFF` | `#define IMGUI_USE_LEGACY_CRC32_ADLER` | No | Only the `.ini` settings checksum algorithm changes; no data layout or plugin API impact. |
| `DISTIMGUI_IMCONFIG_DISABLE_SSE` | `OFF` | `#define IMGUI_DISABLE_SSE` | No | Selects the portable math path in Dear ImGui internals; no data layout or plugin API impact. |

Example:

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DDISTIMGUI_IMCONFIG_WCHAR32=ON -DDISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS=ON
```

### 6.2 Obvious imconfig options that affect plugins but are not exposed

These are intentionally not build options because they require matching changes outside the
supported backend/plugin matrix:

- `IMGUI_USE_BGRA_PACKED_COLOR` — swaps the byte order of `IM_COL32`/`ImDrawVert::col`; every
  renderer needs a matching shader swizzle (only the upstream DirectX9 backend supports it), and
  plugin shims/third-party widgets computing `IM_COL32` must match. The bundled OpenGL3, OpenGL2,
  Direct3D 11/12 and Vulkan renderers expect RGBA8.
- `IM_VEC2_CLASS_EXTRA` / `IM_VEC4_CLASS_EXTRA` — alter the `ImVec2`/`ImVec4` class definitions
  seen by every translation unit and plugin.
- `ImDrawCallback` override — changes the draw-callback function pointer type stored in
  `ImDrawCmd`; renderers and plugins must agree.
- `IMGUI_API` — distimgui owns symbol export/import rules per packing mode.
- `IMGUI_ENABLE_FREETYPE` — changes the core's default font loader; distimgui selects rasterizers
  through its own font modules (`imgui_fonts_stb` / `imgui_fonts_freetype`), so the core default is
  deliberately left at stb_truetype.
- `IMGUI_DISABLE_OBSOLETE_FUNCTIONS`, `IMGUI_DISABLE_DEMO_WINDOWS` — explicitly out of scope:
  unsupported and not tested (the obsolete API is part of the supported surface and `imgui_demo` is
  the conformance test).
- `IMGUI_DISABLE` — disables Dear ImGui entirely; incompatible with the project.

### 6.3 Options that do not affect plugin ABI and are not exposed

These are host implementation/platform choices rather than layout choices; they remain available
only by editing a custom Dear ImGui copy and are not part of the tested distimgui variant matrix:

- `IMGUI_USE_STB_SPRINTF` — formatting implementation only, but it requires `stb_sprintf.h`, which
  is not part of the pinned Dear ImGui archive.
- `IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS`,
  `IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS`, `IMGUI_DISABLE_WIN32_FUNCTIONS`,
  `IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS`, `IMGUI_DISABLE_TIME_FUNCTIONS`,
  `IMGUI_DISABLE_FILE_FUNCTIONS` — host platform glue; the Win32/GLFW backends and the distributed
  host use the default handlers.
- `IMGUI_DISABLE_DEFAULT_ALLOCATORS`, `IMGUI_DISABLE_DEFAULT_FORMAT_FUNCTIONS`,
  `IMGUI_DISABLE_DEFAULT_MATH_FUNCTIONS`, `IMGUI_DISABLE_DEFAULT_FILE_FUNCTIONS`,
  `IMGUI_DISABLE_DEFAULT_FONT*` — removing these defaults breaks the runtime/font modules and
  would require implementing replacements in the host.

### 6.4 Plugin impact and rebuild rules

- **Layout-affecting options** (`ImDrawIdx`, `IMGUI_USE_WCHAR32`) must be identical in the host and
  every plugin/consumer that includes Dear ImGui headers. Plugin CMake targets propagate
  `DistImgui::imgui_config` (`STATIC`, `SHARED` and `IPLUGIN`); rebuilding plugins against the same
  installed package emits the same helper imconfig. The isolated-plugin loader checks host services
  and UI tunnel versions, not the imconfig summary, so do not mix IPLUGIN builds made against
  different distimgui packages/variants.
- **Host-only options** (`IMGUI_DISABLE_DEBUG_TOOLS`, `IMGUI_USE_LEGACY_CRC32_ADLER`,
  `IMGUI_DISABLE_SSE`) leave plugin layouts/APIs unchanged, but still change `DISTIMGUI_ABI_HASH`
  and `DistImgui_IMCONFIG`; the standard workflow is to rebuild the host and reinstall, then rebuild
  plugins against that package.
- `tests/imconfig_contract` checks that the compile definition, generated header and
  `sizeof(ImDrawIdx)`/`sizeof(ImWchar)` agree with the package variables.

### 6.5 Tested combinations

- Default (`DRAW_IDX_32=ON`, other options off): built and tested in `SINGLE_SHARED`,
  `SINGLE_STATIC`, `SEPARATED_SHARED`, backend-plugin and font-plugin configurations, plus all four
  plugin repositories in `STATIC`/`SHARED`/`IPLUGIN` with mode parity.
- Variant build: `DRAW_IDX_32=OFF`, `WCHAR32=ON`, `DISABLE_DEBUG_TOOLS=ON`,
  `USE_LEGACY_CRC32_ADLER=ON`, `DISABLE_SSE=ON` builds and passes the complete test suite.
- Golden baselines (`tests/golden/*/frames.sha256`) include the ABI hash in their header; regenerate
  them with `dist_imgui_test_host_stb --update-golden <path>` and the freetype host when changing
  the default configuration. (The 32-bit default keeps the same demo frame data hashes as the
  16-bit default.)

## 7. Troubleshooting

- **`SHARED requires ... SINGLE_SHARED or SEPARATED_SHARED`**: rebuild/reinstall distimgui with a
  shared packing mode, or disable the plugin's `SHARED` option.
- **`IPLUGIN requires ... IPLUGIN_SUPPORT=ON`**: rebuild/reinstall distimgui with
  `-DIPLUGIN_SUPPORT=ON`.
- **Missing DLL at runtime (0xc0000135)**: rebuild and run `cmake --install` (the install step copies
  MinGW/FreeType/GLFW dependencies into `<prefix>/bin`), or add `<prefix>/bin` and
  `C:\msys64\ucrt64\bin` to `PATH`.
- **Font rasterizer not registered**: link the font targets (`DistImgui::imgui_fonts_stb`,
  `DistImgui::imgui_fonts_freetype`) or use `SINGLE_SHARED` without `FONT_PLUGIN`.
- **No usable backend**: install GLFW/OpenGL (or Vulkan/Win32 SDK on Windows) or pass a backend that
  exists for the platform.
- **Linux `gen_tunnel.py` fails `No module named 'clang'`**: install `python3-clang` (and
  `libclang-dev`), set `DISTIMGUI_LIBCLANG` to the directory containing `libclang.so`.
- **Linux widget plugin link error `XOpenDisplay`**: install `libx11-dev`.
