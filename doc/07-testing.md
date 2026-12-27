# 07. Testing

## Golden demo

`tests/host` is the golden conformance host. It creates a Dear ImGui context, selects a font
rasterizer through `distimgui_fonts_select()`/`distimgui_fonts_apply()`, loads the test font, runs
300 frames of `imgui_demo` through the headless null backend, renders texture requests and hashes
the canonical draw data (texture payloads, vertices, indices and commands). The SHA-256 baselines
live in `tests/golden/stb/frames.sha256` and `tests/golden/freetype/frames.sha256`.

- `abi_stb` / `abi_freetype` print the ABI hash and profile.
- `golden_stb` / `golden_freetype` must match the baseline in every packing mode.

## Built-in tests

`DISTIMGUI_BUILD_TESTS=ON` builds and registers:

- `registry`: at least one backend and one font rasterizer are registered; backend selection by name
  works; the selected rasterizer installs.
- `golden_*`, `header_contract` (C++11 floor compile), `host_services_v5`, `isolated_plugin`,
  `isolated_plugin_no_host_imports` (the isolated DLL imports no host/imgui symbols),
  `broker_gauge_test`, `broker_crash_test`, `broker_helper_test` (Windows),
  `tunnel_parity`, `tunnel_custom`.
- `example_smoke`: starts `distimgui_demo` with `DISTIMGUI_DEMO_SMOKE=1` (hidden window, 8 frames).
  It requires a working display/OpenGL or backend in the environment.

`IPLUGIN_SUPPORT=OFF` skips all isolated-plugin and broker/tunnel tests. On non-Windows platforms
the broker tests are skipped (the broker transport is Windows only).

## Plugin repository tests

Each plugin repository builds a common test source in every enabled mode:

- `*_smoke_static`, `*_smoke_shared`, `*_smoke_iplugin` (plus broker tests for plugins that support
  brokered execution, IPLUGIN only, Windows);
- `*_no_host_imports` for the IPLUGIN DLL only;
- `*_mode_parity`: runs every built mode and compares a functional signature; RichMd also compares
  the exact geometry hash so its UI-tunnel shim layout (SameLine/Bullet/NewLine state) must match
  direct Dear ImGui.

## `usertest` automated smoke

`usertest` (SEPARATED_SHARED + backend plugins OPENGL3_GLFW/DX11_WIN32 + three IPLUGIN DLLs via
`add_subdirectory`, built on `distimgui::Runner`) supports:

```bash
# build and install (default prefix: usertest/exec/debug)
cmake --build build
cmake --install build

# run the installed binary
usertest/exec/debug/bin/usertest.exe --smoke
```

The hidden pass runs 40 frames and exercises runtime backend switching OpenGL → DX11 → OpenGL,
runtime font rasterizer switching (`stb_truetype` ↔ `freetype`), plugin disable/enable,
unload/reload, BMP screenshot capture on both backends (`usertest_smoke_dx11.bmp`,
`usertest_smoke_opengl3.bmp`), `LastScreenshot` RGBA readback and final cleanup. Both screenshots
are also useful for visual debugging of RichMd/ColorTextEdit/VisualNodeSystem rendering.

### Plugin-mode microbenchmark

`usertest/benchmark` is a standalone CMake project that builds the three plugin repositories in
`STATIC`, `SHARED` and `IPLUGIN` modes (host compiler) and measures, through the public headers:
scalar API calls (`GetLineCount`, `GetNodeCount`, `GetHeadingCount`), ColorTextEdit `GetText`, and
full frames rendered through the null renderer. It consumes an installed `DistImgui` package and
installs its executables/plugins with CMake (`cmake --install`). For representative numbers build
both `DistImgui` and the benchmark as `Release`; the `IPLUGIN` path adds roughly 2× scalar call
overhead and 1.1-1.35× frame cost compared with `STATIC`/`SHARED` on the reference machine, while
`STATIC` and `SHARED` direct calls are indistinguishable.

## Build matrix

| Configuration | Checks |
|---|---|
| `SINGLE_SHARED` (default) GCC / Clang | full tests, example smoke, golden stb/freetype |
| `SINGLE_STATIC` | same tests, static registration |
| `SEPARATED_SHARED` | separate runtime/font/display/implot DLLs, full tests |
| `BACKEND_PLUGIN=ON` with multiple backends | backend plugins register and select; example links both |
| `FONT_PLUGIN=ON` | both font façade plugins register and select |
| `IPLUGIN_SUPPORT=OFF` | build succeeds; plugin infrastructure absent |
| `INCLUDE_IMPLOT=OFF`/`INCLUDE_IMPLOT3D=OFF` | example checkboxes are no-ops, build succeeds |
| each plugin repo against the installed package | STATIC/SHARED/IPLUGIN builds, tests, parity; `SHARED` rejected on `SINGLE_STATIC`; `IPLUGIN` rejected when support is off |
| Linux (WSL Ubuntu 26.04) GCC/Clang | same configurations verified; broker omitted on Linux |

## Package smoke

`tests/package_consumer` is a standalone CMake project that consumes an installed `DistImgui`
package via `find_package(DistImgui CONFIG REQUIRED)` and runs a 3-frame null-renderer smoke test.
