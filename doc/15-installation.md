# 15. Installation and consumption

## Install

```bash
cmake --install Build<16 hex> --prefix /path/prefix
```

Layout:

```
bin/        distimgui_broker(.exe), distimgui_demo(.exe), shared libraries on Windows, backend/font/plot DLLs
lib/        import/static libraries, CMake package DistImgui/
include/
  dist/     generated distimgui_config.h and public runtime headers
  host/, loader/, tunnel/, sdk/, renderer/, custom/, vulkan/
  third_party/imgui/, implot/, implot3d/ (headers, license texts, VENDOR.md)
```

## CMake package

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE DistImgui::runtime)
```

Targets:

- `DistImgui::runtime`: the single runtime in single modes or `imgui_runtime` in
  `SEPARATED_SHARED`.
- Compatibility aliases: `DistImgui::imgui_core`, `DistImgui::imgui_widgets`,
  `DistImgui::imgui_demo`, `DistImgui::imgui_fonts_stb`, `DistImgui::imgui_fonts_freetype`,
  `DistImgui::imgui_renderer_null`, `DistImgui::dist_imgui_loader`,
  `DistImgui::dist_imgui_widget_tunnel`, `DistImgui::dist_imgui_host_services`,
  `DistImgui::dist_imgui_broker_client`, `DistImgui::dist_imgui_abi`.
- Plot targets: `DistImgui::implot`, `DistImgui::implot3d`.
- Backend targets: `DistImgui::imgui_display_<backend>` in `SEPARATED_SHARED`, or
  `DistImgui::backend_<backend>` in a `BACKEND_PLUGIN` build.
- Font plugin targets: `DistImgui::imgui_fonts_stb`, `DistImgui::imgui_fonts_freetype` (shared DLLs
  when `FONT_PLUGIN=ON` or `SEPARATED_SHARED`; interface aliases in single non-plugin builds).

Package variables exposed to dependent projects: `DistImgui_PACKING`, `DistImgui_IPLUGIN_SUPPORT`,
`DistImgui_BACKEND_PLUGIN`, `DistImgui_FONT_PLUGIN`, `DistImgui_INCLUDE_IMPLOT`,
`DistImgui_INCLUDE_IMPLOT3D`, `DistImgui_CXX_STANDARD`, `DistImgui_ABI_HASH`,
`DistImgui_CXX_COMPILER_ID`, `DistImgui_CXX_COMPILER_VERSION`, `DistImgui_BACKENDS`,
`DistImgui_PREFIX`, `DistImgui_INCLUDE_DIR`, `DistImgui_BROKER_EXE`.

## Using the installed package in-tree

`add_subdirectory(distributed_imgui)` also works; link the same target names without the namespace
(`distimgui`, `imgui_core`, `imgui_widgets`, `imgui_fonts_stb`, ...).

## Runtime DLLs

On Windows, shared library builds require the runtime DLLs (`libdistimgui.dll` or
`libimgui_runtime.dll` plus font/backend/display/implot DLLs) next to the executable or on `PATH`.
In-tree tests and examples copy the required DLLs automatically.

## Plugin packages

The plugin repositories (`DistImGuiColorTextEdit`, `DistVisualNodeSystem`, `DistImGuiRichMd`) install
their own CMake packages from the same prefix:

```cmake
find_package(DistImgui CONFIG REQUIRED)
find_package(DistImGuiRichMd CONFIG REQUIRED)
target_link_libraries(app PRIVATE DistImGuiRichMd::plugin_static) # or plugin_shared / plugin_iplugin
```

Each plugin target propagates the mode macro for its single public header
(`DISTIMGUIRICHMD_STATIC` / `_SHARED` / `_IPLUGIN`; analogous for the other plugins).
