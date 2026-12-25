# 15. Installing and consuming distimgui

There are five ways to get `distimgui` into a project. Pick the one that matches how much control you
want over the build.

| # | Method | Use when |
|---|---|---|
| 1 | `add_subdirectory` | the project and distimgui share one build tree |
| 2 | `FindPackage` from an installed prefix | distimgui is built once and consumed by several projects |
| 3 | CPack ZIP | distimgui is shipped to a machine without a compiler toolchain for it |
| 4 | plugin directories (V5 / V6 / ext) | the application must load modules at run time |
| 5 | the module template | a new module with its own widgets, built against the package |

## 0. Where the third-party sources come from

`distimgui` does not commit Dear ImGui, ImPlot or ImPlot3D (ADR 0017). The default fetches the pinned
archives at **configure** time:

```bash
cmake --preset mingw-debug        # DISTIMGUI_VENDOR_MODE=download
```

| Mode | Behaviour |
|---|---|
| `download` (default) | pinned archives, sha256-checked, cached in `DISTIMGUI_VENDOR_CACHE` |
| `external` | `-DDISTIMGUI_IMGUI_DIR=... -DDISTIMGUI_IMPLOT_DIR=... -DDISTIMGUI_IMPLOT3D_DIR=...` |
| `vendored` | reads `third_party/` when a source archive ships with the trees in place |

A second configure of the same build tree is offline. To share one download between build trees:

```bash
cmake -DDISTIMGUI_VENDOR_CACHE=/path/to/cache --preset mingw-debug
```

## 1. `add_subdirectory`

```cmake
add_subdirectory(external/distimgui)          # wherever the checkout lives
target_link_libraries(app PRIVATE
    imgui_core imgui_widgets imgui_fonts_stb imgui_demo)   # static composition
```

The target names follow the composition: `imgui_core` + `imgui_widgets` in V3, `imgui_runtime` in the
shared-runtime and module-DLL compositions, `dist_imgui` in the monolithic ones. All targets of the
composition are visible in your build tree; the ABI hash, presets and tests come along. This is the
simplest path while developing, and it is how `examples/` and `tests/` are built in this repository.

## 2. Installed package (`find_package`)

```bash
cmake --preset mingw-debug
cmake --build --preset mingw-debug
cmake --install build/mingw-debug --prefix /opt/distimgui
```

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE
    DistImgui::imgui_runtime
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_display_glfw_gl3
    DistImgui::dist_imgui_loader)
```

The package exports every module target that was built, plus the headers under
`include/dist`, `include/tunnel`, `include/loader`, `include/vulkan` and the vendored `imgui.h`.
A display module is the shortest path: the application includes no graphics header.

Notes:

- The package is produced by the static (V3), monolithic (V1/V2) and module-DLL (V4) compositions.
  V5, V6, the external-plugin composition and the minimal profile are not packaged (see
  `doc/05-build-system.md`).
- `find_package` needs the same system dependencies the build found (GLFW, OpenGL, FreeType,
  Vulkan only if the Vulkan modules were built); `DistImguiConfig.cmake` declares them.
- Set `DistImgui_DIR` to `<prefix>/lib/cmake/DistImgui` when the prefix is not on `CMAKE_PREFIX_PATH`.

## 3. CPack ZIP

```bash
cmake --preset mingw-release
cmake --build --preset mingw-release
cmake --build build/mingw-release --target package
```

Produces `distimgui-v3-static-0.2.0.zip` (name depends on the composition) with `include/`, `lib/`
and `lib/cmake/DistImgui`. Unpack anywhere and point `CMAKE_PREFIX_PATH` at it.

## 4. Plugin compositions

V5 (runtime in the executable), V6 (renderer plugins) and the static+external-plugin composition are
two-pass builds:

```bash
cmake -DSOURCE_DIR=<repo> -DPRESET=mingw-debug-v5 \
      -DEXE_TARGET=dist_imgui_test_host_stb \
      -DPLUGINS_OPTION=DISTIMGUI_V5_PLUGINS \
      -P tools/build_v5.cmake
```

They are shipped as directories (`v5/bin`, `v6/bin`, `ext/bin`) with the executable and its plugins,
not as a package: the plugins import the runtime from the executable.

## 5. The module template

`template/` is a complete example of an out-of-tree module: a custom widget with its own visual
output, its tunnel table and an application that shows it through a display module.

```bash
cmake -S template -B build-template -DDistImgui_DIR=/opt/distimgui/lib/cmake/DistImgui
cmake --build build-template
ctest --test-dir build-template
```

The template is checked by `tools/check_template.cmake` in CI: it installs a package into a temporary
prefix, builds the template against that prefix only and runs its headless smoke test. Copy the
directory and change `module/`.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| configure fails with `cannot download imgui` | no network; use `-DDISTIMGUI_VENDOR_MODE=external` with an existing checkout, or pre-fill `DISTIMGUI_VENDOR_CACHE` |
| `vendored mode but third_party/imgui/imgui.h is missing` | the trees are not committed; use `download` or point the three roots at a checkout |
| `package has no imgui_display_*` | the composition was built without that display; check `DISTIMGUI_BUILD_PLATFORM_*` / `DISTIMGUI_BUILD_RENDERER_*` |
| `module ... supports Dear ImGui IMGUI_VERSION_NUM 19210..19399` | the Dear ImGui in use is outside the declared range (doc/14) |
| a plugin is rejected with `ABI mismatch` | it was built against another Dear ImGui or another build standard; rebuild it with the same settings (`exact` policy) |
