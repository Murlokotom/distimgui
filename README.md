# distimgui

Dear ImGui as a set of independently buildable functional modules, with orthogonal build options
instead of fixed packaging variants.

## What this is

- **Packing modes**: `SINGLE_STATIC`, `SINGLE_SHARED` (default), `SEPARATED_SHARED`.
- **Optional libraries**: `INCLUDE_IMPLOT` and `INCLUDE_IMPLOT3D` can be built into the single
  runtime or as separate shared libraries in `SEPARATED_SHARED`.
- **Backends**: canonical `RENDERER_PLATFORM` pairs `OPENGL3_GLFW`, `OPENGL2_GLFW`, `OPENGL3_WIN32`,
  `DX11_WIN32`, `DX12_WIN32` and `VULKAN_GLFW`; the default is `DX11_WIN32` on Windows and
  `OPENGL3_GLFW` on Linux; an optional `BACKEND_PLUGIN=ON` turns each selected backend into a
  separate non-isolated plugin DLL with runtime selection.
- **Compile-time variants**: a generated helper imconfig (`IMGUI_USER_CONFIG="distimgui_imconfig.h"`)
  configures Dear ImGui for the whole build; 32-bit `ImDrawIdx` (`unsigned int`) is the default.
  Layout-affecting options are part of the host/plugin ABI (doc/10-build-variants-guide.md).
- **Fonts**: `stb_truetype` and `freetype` rasterizers are built into the single runtime, as
  ordinary modules in `SEPARATED_SHARED`, or as non-isolated font façade plugins with
  `FONT_PLUGIN=ON`.
- **Isolated plugins**: `IPLUGIN_SUPPORT=ON` (default) builds the loader, host services, widget
  tunnel, UI tunnel, broker client and `distimgui_broker`.
- **Sources**: provide `IMGUI_DIR`, `IMPLOT_DIR`, `IMPLOT3D_DIR`; otherwise the pinned archives are
  downloaded into `CACHE_DIR` (`<build>/_vendor` by default). Dear ImGui 1.93.1 or newer is required.
- **Examples and template**: `example/simple/` (Runner demo app), `example/hard/` (standard
  multi-plugin showcase where `usertest.lua` loads all widget plugins through DistImGuiLua),
  `example/trusted_iplugin/` (trusted Dear ImGui demo plugin using
  `DISTIMGUI_PLUGIN_ISOLATION_TRUSTED_IMGUI`) and `template/` (minimal `STATIC`/`SHARED`/`IPLUGIN`
  plugin project whose widget uses ordinary `ImGui::` calls in all modes; `IPLUGIN` routes them
  through its tunnel shim). Standalone example and template projects fetch their external
  projects with `FetchContent` and install a self-contained `exec/<Debug|Release>/bin` directory
  with runtime dependencies copied on Windows.

The public C contract compiles as C++11; shared and plugin builds use C++17 or newer (default C++20).
See [doc/05-build-system.md](doc/05-build-system.md) for the complete option reference,
[doc/10-build-variants-guide.md](doc/10-build-variants-guide.md) for recipes and installed results,
[doc/16-plugin-isolation.md](doc/16-plugin-isolation.md) for plugin architecture/APIs and
[doc/17-runner-and-display.md](doc/17-runner-and-display.md) for the `distimgui::Runner` helper,
display helpers and screenshots.

## Requirements

- Windows: MinGW-w64 GCC 16.2+ or Clang 23+ (UCRT64), CMake 4.5+, Ninja
- Linux: GCC 13+ or Clang 18+, CMake 4.5+, Ninja
- MSVC is **not** part of the primary matrix

## Quick start

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Third-party sources are not committed. Without `IMGUI_DIR`/`IMPLOT_DIR`/`IMPLOT3D_DIR`, configure
downloads the pinned archives into `CACHE_DIR` and verifies their sha256.

## Installing

```bash
cmake --install build
```

The default install prefix is `exec/<Debug|Release>` inside the repository; on Windows the install
step also copies the missing MinGW/GLFW/FreeType DLLs into `bin/`. A custom prefix still works:

```bash
cmake --install build --prefix /opt/distimgui
```

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE DistImgui::runtime)
```

See [doc/15-installation.md](doc/15-installation.md) for the exported targets, plugin packages and
installation layout.

## Acknowledgements

distimgui is built on these open-source projects:

- [Dear ImGui](https://github.com/ocornut/imgui) — the immediate-mode GUI library and demo, with
  its [documentation](https://github.com/ocornut/imgui/tree/master/docs);
- [ImPlot](https://github.com/epezent/implot) — plotting library (optional);
- [ImPlot3D](https://github.com/brenocq/implot3d) — 3D plotting library (optional);
- [GLFW](https://github.com/glfw/glfw) — window/input platform backend;
- [FreeType](https://github.com/freetype/freetype) — font rasterization;
- [stb](https://github.com/nothings/stb) — single-header image/font helpers.
