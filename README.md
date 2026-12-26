# distimgui

Dear ImGui as a set of independently buildable functional modules, with orthogonal build options
instead of fixed packaging variants.

## What this is

- **Packing modes**: `SINGLE_STATIC`, `SINGLE_SHARED` (default), `SEPARATED_SHARED`.
- **Optional libraries**: `INCLUDE_IMPLOT` and `INCLUDE_IMPLOT3D` can be built into the single
  runtime or as separate shared libraries in `SEPARATED_SHARED`.
- **Backends**: canonical `RENDERER_PLATFORM` names such as `OPENGL3_GLFW`, `DX11_WIN32`,
  `VULKAN_GLFW`; an optional `BACKEND_PLUGIN=ON` turns each selected backend into a separate
  non-isolated plugin DLL with runtime selection.
- **Fonts**: `stb_truetype` and `freetype` rasterizers are built into the single runtime, as
  ordinary modules in `SEPARATED_SHARED`, or as non-isolated font façade plugins with
  `FONT_PLUGIN=ON`.
- **Isolated plugins**: `IPLUGIN_SUPPORT=ON` (default) builds the loader, host services, widget
  tunnel, UI tunnel, broker client and `distimgui_broker`.
- **Sources**: provide `IMGUI_DIR`, `IMPLOT_DIR`, `IMPLOT3D_DIR`; otherwise the pinned archives are
  downloaded into `CACHE_DIR` (`<build>/_vendor` by default). Dear ImGui 1.93.1 or newer is required.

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

Use the configure wrapper to get a configuration-addressed build directory `Build<16 hex>`; the same
configuration reuses the same directory, different configurations never collide:

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Build<16 hex>
ctest --test-dir Build<16 hex> --output-on-failure
```

Or call CMake directly with `-B`:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Third-party sources are not committed. Without `IMGUI_DIR`/`IMPLOT_DIR`/`IMPLOT3D_DIR`, configure
downloads the pinned archives into `CACHE_DIR` and verifies their sha256.

## Installing

```bash
cmake --install Build<16 hex> --prefix /opt/distimgui
```

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE DistImgui::runtime)
```

See [doc/15-installation.md](doc/15-installation.md) for the exported targets, plugin packages and
installation layout.

## Plugin repositories and usertest

Three widget plugin repositories are built against the installed package (or included in-tree via
`add_subdirectory`) and offer independent `STATIC`, `SHARED` and `IPLUGIN` modes with one shared
header per plugin:

- `../DistImGuiColorTextEdit`
- `../DistVisualNodeSystem`
- `../DistImGuiRichMd`

`../usertest` is an interactive example built with `add_subdirectory` on this project and the three
plugins: `SEPARATED_SHARED` + backend plugins (`OPENGL3_GLFW` / `DX11_WIN32`) + three IPLUGIN DLLs,
runtime driver/font switching, plugin load/unload and BMP screenshots, using the
`distimgui::Runner` helper.

See [doc/16-plugin-isolation.md](doc/16-plugin-isolation.md) and
[doc/17-runner-and-display.md](doc/17-runner-and-display.md).
