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

A parent project can include `../distributed_imgui` and the plugin repositories directly; in-tree
`DistImgui::*` aliases match the installed target names, and plugin CMake skips `find_package` when
`DistImgui::runtime` already exists. `usertest/CMakeLists.txt` is a complete example:

```cmake
set(SEPARATED_SHARED ON CACHE BOOL "" FORCE)
set(SINGLE_SHARED OFF CACHE BOOL "" FORCE)
set(BACKEND "OPENGL3_GLFW;DX11_WIN32" CACHE STRING "" FORCE)
set(BACKEND_PLUGIN ON CACHE BOOL "" FORCE)
add_subdirectory(../distributed_imgui distributed_imgui)

set(STATIC OFF CACHE BOOL "" FORCE)
set(SHARED OFF CACHE BOOL "" FORCE)
set(IPLUGIN ON CACHE BOOL "" FORCE)
add_subdirectory(../DistImGuiColorTextEdit DistImGuiColorTextEdit)
add_subdirectory(../DistVisualNodeSystem DistVisualNodeSystem)
add_subdirectory(../DistImGuiRichMd DistImGuiRichMd)
```

`usertest` enables `DISTIMGUI_ENABLE_INSTALL` and installs distimgui, the three Clang-built
plugins and `usertest.exe` with `cmake --install build` (default prefix `usertest/exec/debug`;
binaries in `bin/`, libraries and CMake packages in `lib/`).

See `doc/17-runner-and-display.md` for the `distimgui::Runner` helper used by `usertest` (window,
backend/font switching, plugin load/unload, screenshots).

## 5. Plugin repositories

Each plugin (`DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd`) has independent
options `STATIC`, `SHARED`, `IPLUGIN` (all `ON` by default) and produces distinct library names and
CMake targets:

| Mode | Output | Installed target | Requirements |
|---|---|---|---|
| `STATIC` | `libdistimgui_<name>_static.a` | `<Package>::plugin_static` | same compiler/CRT/ABI; any packing |
| `SHARED` | `libdistimgui_<name>_shared.dll` + import lib | `<Package>::plugin_shared` | same compiler/CRT/ABI; `SINGLE_SHARED`/`SEPARATED_SHARED` |
| `IPLUGIN` | `libdistimgui_<name>_iplugin.dll` | `<Package>::plugin_iplugin` | `DistImgui_IPLUGIN_SUPPORT=ON`; cross-compiler allowed |

Each plugin installs `include/<header>` and `lib/cmake/<Package>/`. Examples are built per enabled
mode as `<name>_demo_static`, `<name>_demo_shared`, `<name>_demo_iplugin`; tests per mode plus
`*_no_host_imports` and `*_mode_parity`.

## 6. Troubleshooting

- **`SHARED requires ... SINGLE_SHARED or SEPARATED_SHARED`**: rebuild/reinstall distimgui with a
  shared packing mode, or disable the plugin's `SHARED` option.
- **`IPLUGIN requires ... IPLUGIN_SUPPORT=ON`**: rebuild/reinstall distimgui with
  `-DIPLUGIN_SUPPORT=ON`.
- **Missing DLL at runtime (0xc0000135)**: add `<prefix>/bin` (and `C:\msys64\ucrt64\bin` for MinGW
  runtime libraries/FreeType/GLFW) to `PATH` or copy the DLLs next to the executable.
- **Font rasterizer not registered**: link the font targets (`DistImgui::imgui_fonts_stb`,
  `DistImgui::imgui_fonts_freetype`) or use `SINGLE_SHARED` without `FONT_PLUGIN`.
- **No usable backend**: install GLFW/OpenGL (or Vulkan/Win32 SDK on Windows) or pass a backend that
  exists for the platform.
- **Linux `gen_tunnel.py` fails `No module named 'clang'`**: install `python3-clang` (and
  `libclang-dev`), set `DISTIMGUI_LIBCLANG` to the directory containing `libclang.so`.
- **Linux plugin VisualNodeSystem link error `XOpenDisplay`**: install `libx11-dev`.
