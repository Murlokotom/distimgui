# 15. Installation and consumption

## 1. Install

```bash
cmake --install Build<16 hex>
cmake --install Build<16 hex> --prefix /path/prefix
```

Without `--prefix` the installation goes to `<repo>/exec/<Debug|Release>` (the build type defaults
to `Debug` when empty). On Windows the install script resolves the installed executables and DLLs
with `file(GET_RUNTIME_DEPENDENCIES)` and copies missing non-system dependencies (MinGW C/C++
runtime, GLFW, FreeType and its transitive libraries) into `bin/`, so the installed programs run
without adding `C:\msys64\ucrt64\bin` to `PATH`.

### 1.1 Layout by variant

Common directories:

```
bin/        executables and Windows DLLs (distimgui_demo, distimgui_broker, shared libraries)
lib/        static/import libraries, CMake package DistImgui/, plugin packages
include/    public headers, generated dist/distimgui_config.h, third_party headers/licenses/VENDOR.md
```

| Variant | `lib/` (Windows: import libs in `lib/`, DLLs in `bin/`) | `bin/` executables |
|---|---|---|
| `SINGLE_SHARED` | `libdistimgui.dll.a` + `libimgui_*.dll.a` aliases; package targets | `libdistimgui.dll`; `distimgui_demo`; `distimgui_broker` (Windows) |
| `SINGLE_STATIC` | `libdistimgui.a`; package targets | `distimgui_demo`; `distimgui_broker` (Windows) |
| `SEPARATED_SHARED` | `libimgui_runtime.dll.a`; `libimgui_fonts_*.dll.a`; display/platform/renderer or backend plugin import libs; `libimplot*.dll.a`; static `libdist_imgui_*.a` | `libimgui_runtime.dll`; font/backend/display/plot DLLs; `distimgui_demo`; `distimgui_broker` (Windows) |
| `BACKEND_PLUGIN=ON` | per backend `libbackend<renderer>_<platform>.dll.a` | `libbackend<renderer>_<platform>.dll` |
| `FONT_PLUGIN=ON` | `libimgui_fonts_stb.dll.a`, `libimgui_fonts_freetype.dll.a` | `libimgui_fonts_stb.dll`, `libimgui_fonts_freetype.dll` |
| `IPLUGIN_SUPPORT=OFF` | no loader/host-services/tunnel/broker targets | no `distimgui_broker` |
| `INCLUDE_IMPLOT=OFF` | no ImPlot target/files | — |
| `INCLUDE_IMPLOT3D=OFF` | no ImPlot3D target/files | — |
| `EXAMPLE=OFF` | — | no `distimgui_demo` |

Third-party headers are installed under `include/third_party/imgui`, `implot`, `implot3d`, each with
its license text, plus `include/third_party/VENDOR.md` listing source directories and archive
hashes. The generated Dear ImGui helper imconfig is installed as
`include/third_party/imgui/distimgui_imconfig.h`.

## 2. CMake package

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE DistImgui::runtime)
```

### 2.1 Targets per variant

| Target | `SINGLE_STATIC` | `SINGLE_SHARED` | `SEPARATED_SHARED` |
|---|---|---|---|
| `DistImgui::runtime` | static archive | DLL + import lib | `imgui_runtime` DLL |
| `DistImgui::imgui_config` | interface target carrying `IMGUI_USER_CONFIG` and the generated helper imconfig include directory | same | same |
| `DistImgui::imgui_core`, `imgui_widgets`, `imgui_demo` | alias runtime | alias runtime | alias runtime |
| `DistImgui::imgui_fonts_stb`, `imgui_fonts_freetype` | alias runtime | alias runtime (or shared plugin with `FONT_PLUGIN=ON`) | font DLLs (or font plugins) |
| `DistImgui::imgui_renderer_null` | alias runtime | alias runtime | static test library |
| `DistImgui::dist_imgui_loader`, `dist_imgui_widget_tunnel`, `dist_imgui_host_services`, `dist_imgui_abi` | alias runtime (when support ON) | alias runtime | static host libraries |
| `DistImgui::dist_imgui_broker_client` | Windows only alias runtime | Windows only alias runtime | Windows only static library |
| `DistImgui::implot`, `DistImgui::implot3d` | alias runtime | alias runtime | separate DLLs |
| `DistImgui::imgui_display_<backend>` | — | — | display DLL (non-plugin backend) |
| `DistImgui::backend_<renderer>_<platform>` | — | with `BACKEND_PLUGIN=ON` | with `BACKEND_PLUGIN=ON` |

### 2.2 Package variables

`DistImgui_PACKING`, `DistImgui_IPLUGIN_SUPPORT`, `DistImgui_BACKEND_PLUGIN`,
`DistImgui_FONT_PLUGIN`, `DistImgui_INCLUDE_IMPLOT`, `DistImgui_INCLUDE_IMPLOT3D`,
`DistImgui_CXX_STANDARD`, `DistImgui_ABI_HASH`, `DistImgui_IMCONFIG`, `DistImgui_CXX_COMPILER_ID`,
`DistImgui_CXX_COMPILER_VERSION`, `DistImgui_BACKENDS`, `DistImgui_PREFIX`,
`DistImgui_INCLUDE_DIR`, `DistImgui_BROKER_EXE` (Windows when built).

Every target that compiles code including Dear ImGui headers must use the same generated helper
imconfig. Linking `DistImgui::runtime` or any `DistImgui::*` module propagates
`DistImgui::imgui_config`; isolated plugins (`IPLUGIN`) that only include Dear ImGui headers for
types and draw structures must link `DistImgui::imgui_config` explicitly (the widget plugin projects
in this workspace do so in all modes).

## 3. In-tree `add_subdirectory`

```cmake
add_subdirectory(path/to/distributed_imgui distributed_imgui)
target_link_libraries(app PRIVATE DistImgui::runtime)
```

In-tree builds expose the same `DistImgui::` aliases as the installed package, plus the plain
target names (`distimgui`, `imgui_runtime`, `imgui_core`, `imgui_fonts_stb`, ...). Plugin
projects detect `DistImgui::runtime` and skip `find_package`.

## 4. Runtime DLLs

On Windows, shared builds need the runtime DLLs next to the executable or on `PATH`:

- `SINGLE_SHARED`: `libdistimgui.dll` (+ `libimgui_fonts_*.dll` / `libbackend*.dll` when plugins
  are enabled);
- `SEPARATED_SHARED`: `libimgui_runtime.dll`, font DLLs, backend/display DLLs, `libimplot*.dll`;
- MinGW runtime libraries (`libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`) and
  third-party runtime DLLs (`glfw3.dll`, `libfreetype-6.dll`, `libharfbuzz-0.dll`, `zlib1.dll`,
  `libpng16-16.dll`, ...).

`cmake --install` copies all of them into the prefix's `bin/` (via
`cmake/DistImguiRuntimeDeps.cmake`), so an installed tree is self-contained. In-tree tests and
examples copy the built project DLLs automatically. Standalone example and template projects in
this repository fetch their external dependencies with `FetchContent` and install into the same
`<repo>/exec/<Debug|Release>` layout.

## 5. Plugin packages

Widget plugin projects install their own CMake packages into the same prefix:

```cmake
find_package(DistImgui CONFIG REQUIRED)
find_package(MyPlugin CONFIG REQUIRED)
target_link_libraries(app PRIVATE MyPlugin::plugin_iplugin)
```

Each plugin exports `<Package>::plugin_static`, `<Package>::plugin_shared`,
`<Package>::plugin_iplugin` for the enabled modes (distinct library names, mode compile definition
and `DistImgui::imgui_config` propagated). See `doc/16-plugin-isolation.md` for validation rules and `doc/17-runner-and-display.md`
for `distimgui::Runner` plugin loading and screenshots.
