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
- `golden_*`, `imconfig_contract` (generated helper imconfig and `ImDrawIdx`/`ImWchar` layout),
  `header_contract` (C++11 floor compile), `host_services_v5`, `isolated_plugin`,
  `isolated_plugin_no_host_imports` (the isolated DLL imports no host/imgui symbols),
  `broker_gauge_test`, `broker_crash_test`, `broker_helper_test` (Windows),
  `tunnel_parity`, `tunnel_custom`.
- `example_smoke`: starts `example/simple`'s `distimgui_demo` with `DISTIMGUI_DEMO_SMOKE=1` (hidden
  window, 8 frames). It requires a working display backend in the environment. Standalone
  `example/simple`, `example/hard`, `example/trusted_iplugin` and `template` projects provide
  `--smoke` / `DISTIMGUI_DEMO_SMOKE=1` hidden runs and install self-contained binaries into
  `exec/<Debug|Release>/bin`; `example/trusted_iplugin` checks loading and drawing the trusted
  Dear ImGui demo plugin.

`IPLUGIN_SUPPORT=OFF` skips all isolated-plugin and broker/tunnel tests. On non-Windows platforms
the broker tests are skipped (the broker transport is Windows only).

## Plugin repository tests

Each plugin repository builds a common test source in every enabled mode:

- `*_smoke_static`, `*_smoke_shared`, `*_smoke_iplugin` (plus broker tests for plugins that support
  brokered execution, IPLUGIN only, Windows);
- `host_services_v5` / `trusted_plugin` — host services v7 (texture formats/CPU conversion, UI
  tunnel v6), trusted-plugin ABI rejection and GCC-host/Clang-plugin compatibility, lifecycle
  hooks, boundary exception, context recreation, remaining-plugin rebind with preserved state,
  recovery callback and mandatory `plugin disabled after error` status, plus Runner texture
  methods on the null backend; `trusted_plugin_no_host_imports` checks the generated forwarders
  import no host/ImGui symbol;
- `*_no_host_imports` for isolated/trusted IPLUGIN DLLs only;
- `*_mode_parity`: runs every built mode and compares a functional signature; a plugin with
  layout-sensitive upstream code can additionally compare an exact geometry hash so its UI-tunnel
  shim layout (SameLine/Bullet/NewLine state) must match direct Dear ImGui.

## Build matrix

| Configuration | Checks |
|---|---|
| `SINGLE_SHARED` (default) GCC / Clang | full tests, example smoke, golden stb/freetype |
| `SINGLE_STATIC` | same tests, static registration |
| `SEPARATED_SHARED` | separate runtime/font/display/implot DLLs, full tests |
| `BACKEND_PLUGIN=ON` with multiple backends | backend plugins register and select; example links all selected (OPENGL3_GLFW, OPENGL2_GLFW, OPENGL3_WIN32, DX11_WIN32, DX12_WIN32, VULKAN_GLFW) |
| `FONT_PLUGIN=ON` | both font façade plugins register and select |
| `IPLUGIN_SUPPORT=OFF` | build succeeds; plugin infrastructure absent |
| `INCLUDE_IMPLOT=OFF`/`INCLUDE_IMPLOT3D=OFF` | example checkboxes are no-ops, build succeeds |
| imconfig variant (`DRAW_IDX_32=OFF`, `WCHAR32=ON`, `DISABLE_DEBUG_TOOLS=ON`, `USE_LEGACY_CRC32_ADLER=ON`, `DISABLE_SSE=ON`) | full test suite passes; ABI hash and `DistImgui_IMCONFIG` reflect the variant; default `DRAW_IDX_32=ON` is covered by every configuration above |
| each plugin repo against the installed package | STATIC/SHARED/IPLUGIN builds, tests, parity; `SHARED` rejected on `SINGLE_STATIC`; `IPLUGIN` rejected when support is off |
| Linux (WSL Ubuntu 26.04) GCC/Clang | same configurations verified; broker omitted on Linux |

## Package smoke

`tests/package_consumer` is a standalone CMake project that consumes an installed `DistImgui`
package via `find_package(DistImgui CONFIG REQUIRED)` and runs a 3-frame null-renderer smoke test.
