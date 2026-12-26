# 10. Build guide: packing modes, backends, plugins and examples

## Choose a packing mode

| Goal | Options |
|---|---|
| One static archive, no DLLs | `-DSINGLE_SHARED=OFF -DSINGLE_STATIC=ON` |
| One shared runtime (default) | `-DSINGLE_SHARED=ON` |
| Separate runtime/fonts/backend/plot DLLs | `-DSINGLE_SHARED=OFF -DSEPARATED_SHARED=ON` |

`SEPARATED_SHARED` has the highest priority, then `SINGLE_SHARED`, then `SINGLE_STATIC`.

## Configure with hash-addressed build directories

```bash
python tools/configure.py -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Build<16 hex>
ctest --test-dir Build<16 hex> --output-on-failure
```

Add option changes to the same command: they produce a different `Build<16 hex>` directory. Use
`-DCACHE_DIR=<shared cache>` to reuse downloaded archives across configurations.

## Backends

```bash
# default OPENGL3_GLFW
python tools/configure.py -G Ninja

# Direct3D 11 on Windows
python tools/configure.py -G Ninja -DBACKEND=DX11_WIN32

# several backend plugin DLLs with runtime selection
python tools/configure.py -G Ninja -DBACKEND=OPENGL3_GLFW,DX11_WIN32 -DBACKEND_PLUGIN=ON
```

`+` is accepted as a deprecated separator (`OPENGL3+GLFW`). Unavailable backends are ignored; if
none remain configure fails. The `NULL` backend is not listed in `BACKEND`; it is always compiled
for tests.

In backend-plugin builds, the demo links all backend DLLs, selects the first registered one
automatically and offers a list in its window to switch at runtime (`distimgui_backend_select`).
Install the DLLs next to the executable (CMake copies them for in-tree targets).

## Font plugins

```bash
python tools/configure.py -G Ninja -DFONT_PLUGIN=ON
```

Builds `imgui_fonts_stb` and `imgui_fonts_freetype` as non-isolated façade DLLs. The demo and tests
load both; `distimgui_fonts_select("freetype")` or `"stb_truetype"` chooses the rasterizer before
`distimgui_fonts_apply()`.

## Optional libraries

`-DINCLUDE_IMPLOT=OFF` and `-DINCLUDE_IMPLOT3D=OFF` work independently. In single modes they are
merged into the runtime; in `SEPARATED_SHARED` they are separate DLLs. In the demo, a missing library
leaves its checkbox as a no-op.

## Sources and offline builds

```bash
python tools/configure.py -G Ninja \
  -DIMGUI_DIR=E:/src/imgui -DIMPLOT_DIR=E:/src/implot -DIMPLOT3D_DIR=E:/src/implot3d
```

Each directory must directly contain the library `.cpp`/`.h` files. Without them configure downloads
pinned archives into `CACHE_DIR` (default `<build>/_vendor`) and verifies their hashes. Dear ImGui
must be 1.93.1 or newer; `imgui_demo.cpp` is required only for `EXAMPLE=ON`.

## Isolated-plugin infrastructure and examples

`IPLUGIN_SUPPORT=ON` (default) builds loader, host services v5, UI tunnel v4, widget tunnel, broker
client and `distimgui_broker`. `-DIPLUGIN_SUPPORT=OFF` removes them. `-DEXAMPLE=OFF` skips the demo
executable; `-DEXAMPLE=ON` requires a usable backend and `imgui_demo.cpp`.

## Installing and consuming

```bash
cmake --install Build<16 hex> --prefix E:/prefix/distimgui
```

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE DistImgui::runtime)
```

Windows consumers need `libdistimgui.dll` (and any backend/font/plot DLLs) next to the executable or
on `PATH`. Plugin repositories are configured with
`-DDistImgui_DIR=<prefix>/lib/cmake/DistImgui`.

## Plugin repositories

Each plugin (`DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd`) has independent
options `STATIC`, `SHARED`, `IPLUGIN` (all `ON` by default) and produces distinct library names and
CMake targets (`<Package>::plugin_static`, `plugin_shared`, `plugin_iplugin`). Validation:

- `STATIC`/`SHARED` require the same compiler ID/version as the host package;
- `SHARED` requires `SINGLE_SHARED` or `SEPARATED_SHARED`;
- `IPLUGIN` requires `DistImgui_IPLUGIN_SUPPORT=ON`.

Examples are built per enabled mode as `<name>_demo_static`, `<name>_demo_shared`,
`<name>_demo_iplugin`.

## Troubleshooting

- **`SHARED requires ... SINGLE_SHARED or SEPARATED_SHARED`**: rebuild/reinstall distimgui with a
  shared packing mode, or disable the plugin's `SHARED` option.
- **`IPLUGIN requires ... IPLUGIN_SUPPORT=ON`**: rebuild/reinstall distimgui with
  `-DIPLUGIN_SUPPORT=ON`.
- **Missing DLL at runtime (0xc0000135)**: add `<prefix>/bin` to `PATH` or copy the DLLs next to the
  executable. In-tree plugin tests/demos copy them automatically.
- **Font rasterizer not registered**: link the font targets (`DistImgui::imgui_fonts_stb`,
  `DistImgui::imgui_fonts_freetype`) or use `SINGLE_SHARED` without `FONT_PLUGIN`.
- **No usable backend**: install GLFW/OpenGL (or Vulkan/Win32 SDK on Windows) or pass a backend that
  exists for the platform.
