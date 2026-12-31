# 05. Build system

## 1. Options

| Option | Default | Meaning |
|---|---|---|
| `SINGLE_STATIC` | `OFF` | One static archive containing runtime, fonts, selected backend, ImPlot/ImPlot3D and plugin infrastructure |
| `SINGLE_SHARED` | `ON` | One shared library (DLL/.so) + import library with the same contents |
| `SEPARATED_SHARED` | `OFF` | Core+widgets runtime DLL plus separate font/backend/plot DLLs; plugin infrastructure as static host libraries |
| `INCLUDE_IMPLOT` | `ON` | Build ImPlot (merged in single modes, separate DLL in `SEPARATED_SHARED`) |
| `INCLUDE_IMPLOT3D` | `ON` | Build ImPlot3D (independent of ImPlot) |
| `BACKEND` | `DX11_WIN32` (Windows), `OPENGL3_GLFW` (other) | Canonical `RENDERER_PLATFORM` backend name(s), comma or semicolon separated |
| `BACKEND_PLUGIN` | `OFF` | Build each selected backend as a non-isolated plugin DLL with registration and runtime selection |
| `FONT_PLUGIN` | `OFF` | Build `stb_truetype` and `freetype` font façade plugins |
| `IPLUGIN_SUPPORT` | `ON` | Build isolated-plugin infrastructure: loader, host services, widget tunnel, UI tunnel, broker client and (Windows) `distimgui_broker` |
| `EXAMPLE` | `ON` | Build the demo executables (`example/simple` and, with `IPLUGIN_SUPPORT`, `example/trusted_iplugin`); requires a usable backend and `imgui_demo.cpp` |
| `IMGUI_DIR` | empty | Directory directly containing `imgui.cpp`, `imgui.h`, ...; empty downloads the pinned version |
| `IMPLOT_DIR` | empty | Directory directly containing `implot.cpp`, `implot.h`, ... |
| `IMPLOT3D_DIR` | empty | Directory directly containing `implot3d.cpp`, `implot3d.h`, ... |
| `CACHE_DIR` | `<build>/_vendor` | Download cache for pinned source archives |
| `DISTIMGUI_CXX_STANDARD` | `20` | C++ standard for the build; shared packing requires 17 or newer |
| `DISTIMGUI_BUILD_TESTS` | `ON` | Build golden hosts and plugin/tunnel/registry tests |
| `DISTIMGUI_ENABLE_INSTALL` | `ON` | Generate install rules and the CMake package |
| `DISTIMGUI_IMCONFIG_DRAW_IDX_32` | `ON` | Generated helper imconfig defines `ImDrawIdx` as `unsigned int` (32-bit); `OFF` keeps Dear ImGui's 16-bit `unsigned short`. Affects plugin ABI |
| `DISTIMGUI_IMCONFIG_WCHAR32` | `OFF` | Define `IMGUI_USE_WCHAR32` (32-bit `ImWchar`, Unicode planes 1-16). Affects plugin ABI |
| `DISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS` | `OFF` | Define `IMGUI_DISABLE_DEBUG_TOOLS` (host debug tools/metrics windows stripped). Does not change plugin ABI |
| `DISTIMGUI_IMCONFIG_USE_LEGACY_CRC32_ADLER` | `OFF` | Define `IMGUI_USE_LEGACY_CRC32_ADLER` (legacy `.ini` checksums). Does not change plugin ABI |
| `DISTIMGUI_IMCONFIG_DISABLE_SSE` | `OFF` | Define `IMGUI_DISABLE_SSE` (portable math path). Does not change plugin ABI |

## 2. Packing modes and priority

Packing mode is selected by priority: the highest enabled option wins:

`SEPARATED_SHARED` > `SINGLE_SHARED` > `SINGLE_STATIC`.

If none is enabled configure fails. `SINGLE_SHARED` defaults to `ON`, so selecting another mode
means turning it off:

```bash
# single static archive
-DSINGLE_SHARED=OFF -DSINGLE_STATIC=ON
# default single shared
-DSINGLE_SHARED=ON
# separated shared
-DSINGLE_SHARED=OFF -DSEPARATED_SHARED=ON
```

```mermaid
flowchart TD
    O[Options] --> P{SEPARATED_SHARED?}
    P -->|yes| S[SEPARATED_SHARED<br/>runtime DLL + font/display/plot DLLs<br/>static host plugin libs]
    P -->|no| Q{SINGLE_SHARED?}
    Q -->|yes| H[SINGLE_SHARED<br/>one DLL + import lib]
    Q -->|no| R{SINGLE_STATIC?}
    R -->|yes| A[SINGLE_STATIC<br/>one static archive .a]
    R -->|no| E[configure error]
```

### `SINGLE_STATIC`

- One target `distimgui` (`.a`) with core, widgets, `imgui_stdlib.cpp`, demo, both font rasterizers,
  selected backend, ImPlot/ImPlot3D (when enabled), ABI, and the `IPLUGIN_SUPPORT` infrastructure.
- Registration objects (font rasterizers, backend) are forced out of the archive with
  `-Wl,--undefined=...` (`-Wl,-u,...` on ELF).
- The null renderer is compiled into the runtime for tests.
- `BACKEND_PLUGIN=ON` and `FONT_PLUGIN=ON` are configure errors.

### `SINGLE_SHARED`

- One target `distimgui` (DLL + import library) with the same contents as `SINGLE_STATIC`.
- `BACKEND_PLUGIN=ON` and `FONT_PLUGIN=ON` are allowed; their plugins are separate unisolated DLLs.
- The null renderer is compiled into the runtime.

### `SEPARATED_SHARED`

- `imgui_runtime` DLL: core, widgets, `imgui_stdlib.cpp`, demo, font registry, backend registry, ABI.
- `imgui_fonts_stb` and `imgui_fonts_freetype` DLLs (or font plugins with `FONT_PLUGIN=ON`).
- For each selected backend:
  - without `BACKEND_PLUGIN`: platform DLL + renderer DLL + `imgui_display_<backend>` DLL;
  - with `BACKEND_PLUGIN=ON`: one combined `backend<renderer>_<platform>` DLL per pair.
- `implot` and `implot3d` DLLs when enabled.
- `distimgui_broker.exe` (Windows); `dist_imgui_loader`, `dist_imgui_widget_tunnel`,
  `dist_imgui_host_services`, `dist_imgui_broker_client` (Windows), `dist_imgui_abi` as static
  host-side libraries; `imgui_renderer_null` as a static test library.
- `imgui_demo` is compiled into the runtime, never into a separate DLL.

## 3. Compilation variants: how to enable and what you get

| Variant | Configure flags | What is built / installed |
|---|---|---|
| Single shared (default) | `-DSINGLE_SHARED=ON` (default) | `libdistimgui.dll` + import lib (`DistImgui::runtime`), fonts/backend/plots/plugin infra inside it; `distimgui_broker.exe` (Windows); demo if `EXAMPLE=ON`; headers and CMake package |
| Single static | `-DSINGLE_SHARED=OFF -DSINGLE_STATIC=ON` | `libdistimgui.a` (`DistImgui::runtime`), same contents statically; `distimgui_broker.exe` (Windows); demo; headers/package |
| Separated shared | `-DSINGLE_SHARED=OFF -DSEPARATED_SHARED=ON` | `libimgui_runtime.dll` + static support libs; `libimgui_fonts_stb.dll`, `libimgui_fonts_freetype.dll`; selected platform/renderer/display DLLs; `libimplot.dll`/`libimplot3d.dll`; `distimgui_broker.exe` (Windows); demo; headers/package |
| Backend plugin | `-DBACKEND_PLUGIN=ON -DBACKEND=OPENGL3_GLFW;DX11_WIN32` (shared packing) | Instead of embedding the first backend, each pair is a separate `libbackendopengl3_glfw.dll`, `libbackenddx11_win32.dll` registered at load; runtime backend list/select API; demo with driver combo |
| Font plugin | `-DFONT_PLUGIN=ON` (shared packing) | `libimgui_fonts_stb.dll`, `libimgui_fonts_freetype.dll` façade plugins; atlas stays in core; runtime rasterizer registry; both register themselves |
| No ImPlot | `-DINCLUDE_IMPLOT=OFF` | No ImPlot sources/DLL; no `DistImgui::implot`; demo checkbox is a no-op |
| No ImPlot3D | `-DINCLUDE_IMPLOT3D=OFF` | No ImPlot3D sources/DLL; no `DistImgui::implot3d`; demo checkbox is a no-op |
| No plots | `-DINCLUDE_IMPLOT=OFF -DINCLUDE_IMPLOT3D=OFF` | Only runtime/fonts/backend (+ plugin infra/demo) |
| No isolated-plugin infra | `-DIPLUGIN_SUPPORT=OFF` | No loader/host services/UI tunnel/widget tunnel/generated tunnel table/broker; plugins in `IPLUGIN` mode fail configure; `STATIC`/`SHARED` plugin modes still work |
| No example | `-DEXAMPLE=OFF` | No `distimgui_demo`; `imgui_demo.cpp` is no longer required in the source directory |
| No tests | `-DDISTIMGUI_BUILD_TESTS=OFF` | No tests/CTest entries built |
| Custom sources | `-DIMGUI_DIR=... -DIMPLOT_DIR=... -DIMPLOT3D_DIR=...` | Uses the given directories (validated; ImGui >= 1.93.1); headers copied from there on install |
| Offline/cache | `-DCACHE_DIR=<dir>` | Pinned archives downloaded once into shared cache and verified by SHA-256 |
| Static C++11 | `-DSINGLE_SHARED=OFF -DSINGLE_STATIC=ON -DDISTIMGUI_CXX_STANDARD=11` | C++11 floor build (public header contract test still C++11) |
| 16-bit draw indices | `-DDISTIMGUI_IMCONFIG_DRAW_IDX_32=OFF` | Generated imconfig leaves `ImDrawIdx` as `unsigned short`; host and plugins must be rebuilt together |
| Variant imconfig | `-DDISTIMGUI_IMCONFIG_WCHAR32=ON -DDISTIMGUI_IMCONFIG_DISABLE_DEBUG_TOOLS=ON ...` | Other supported Dear ImGui compile-time options (see `doc/10-build-variants-guide.md`) |
| Linux GCC/Clang | `-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++` | Same options; broker omitted; `lib*.so`; GLFW/OpenGL/FreeType/X11 dev packages required |

Each variant is independent of the others: for instance `SEPARATED_SHARED=ON` + `BACKEND_PLUGIN=ON`
+ `FONT_PLUGIN=ON` + `INCLUDE_IMPLOT=OFF` is a valid configuration.

Dear ImGui compile-time options are centralized in a generated helper imconfig included through
`IMGUI_USER_CONFIG="distimgui_imconfig.h"`. Every `DistImgui` target propagates the exported
`DistImgui::imgui_config` interface target; plugin builds must link it too (including `IPLUGIN`,
which includes Dear ImGui headers for types and draw structures). See
`doc/10-build-variants-guide.md` for the option classification and plugin impact.

## 4. Backends

Canonical names use an underscore between renderer and platform:

`OPENGL3_GLFW`, `DX11_WIN32`, `DX12_WIN32`, `VULKAN_GLFW`, `OPENGL3_WIN32`, `OPENGL2_GLFW`.

- `+` is accepted as a deprecated alias and replaced by `_` with a warning.
- Unknown names and backends unavailable on the current OS/dependencies are ignored with a warning.
- At least one usable backend is required or configure fails.
- Without `BACKEND_PLUGIN`, only the first usable backend is compiled into the runtime.
- With `BACKEND_PLUGIN=ON`, multiple backends are allowed; each selected pair becomes a combined DLL
  named `libbackend<renderer>_<platform>` with an export anchor, auto-registration on load and
  auto-selection of the first registered backend. `distimgui_backend_*` in
  `include/dist/distimgui_backend.h` list/select backends at runtime.
- `NULL` is not a `BACKEND` value; the headless null backend is always built for tests.
- Implemented backends: `OPENGL3_GLFW` and `OPENGL2_GLFW` (GLFW + OpenGL), `OPENGL3_WIN32` (Win32 +
  OpenGL), `DX11_WIN32` and `DX12_WIN32` (Win32 + Direct3D), and `VULKAN_GLFW` when GLFW + Vulkan
  are available. Each display implements creation, frame pumping, presentation, resizing,
  fullscreen and BMP/RGBA screenshot capture.

## 5. Backend and font plugins

`BACKEND_PLUGIN=ON` requires shared packing. Each plugin target exports a reserved anchor symbol
referenced from the consumer's link interface (`--undefined` on Windows, `-u` + `--no-as-needed` on
ELF) so the DLL is loaded and its static registrar runs before `main`. The plugin links the host
runtime and uses the same compiler/CRT/ABI.

`FONT_PLUGIN=ON` also requires shared packing. It builds both `imgui_fonts_stb` and
`imgui_fonts_freetype` as non-isolated façade DLLs: rasterizer registration and
`distimgui_fonts_apply()` dispatch live in the runtime; the font atlas stays in core. The first
registered rasterizer (`stb_truetype` when both are loaded) is selected by default;
`distimgui_fonts_select("freetype")` (or `Runner::RequestFontDriver`) switches before fonts are
added or dynamically at runtime.

With `FONT_PLUGIN=OFF`: fonts are built into the single runtime, or are ordinary font DLL modules in
`SEPARATED_SHARED`.

## 6. Isolated plugin support

`IPLUGIN_SUPPORT=ON` builds the pre-generated widget tunnel table (`imgui_widgets_tunnel`), loader,
host services v7, UI tunnel v6 and widget tunnel. The trusted Dear ImGui function table/ABI probe
and the widget tunnel sources are committed to the repository (`generated/debug-on/`,
`generated/debug-off/`, `src/generated/tunnel/`); `tools/gen_trusted_imgui.py` and
`tools/gen_tunnel.py` are offline maintainer tools and CMake never invokes Python. The loader
compiles the probe and host services compile the table. The generated trusted headers and plugin
sources are installed under `include/host/` and `share/distimgui/trusted/`. On Windows it also
builds the broker client and `distimgui_broker.exe` (named shared memory and events; on Linux/other
platforms broker client/executable are omitted and broker tests are skipped).

In single modes these are folded into the single library (except the broker executable); in
`SEPARATED_SHARED` they are separate static libraries. `OFF` removes them from build and install;
an `IPLUGIN` plugin configured against such a package fails at configure time. The fixed contracts
are host services v7 and UI tunnel v6; trusted plugins additionally require the exact ImGui
headers/imconfig and the generated table version (ADR 0023).

## 7. Third-party sources

- `IMGUI_DIR`, `IMPLOT_DIR`, `IMPLOT3D_DIR` point directly at directories containing the sources.
  Required files are validated; `imgui_demo.cpp` is required only when `EXAMPLE=ON`.
- If a directory is unset, the pinned archive is downloaded from `cmake/vendor_pins.cmake` into
  `CACHE_DIR` and verified by SHA-256.
- Dear ImGui version is read from `IMGUI_VERSION_NUM`; versions older than 1.93.1 are rejected.
  Newer unsupported versions may fail to compile or fail golden tests.
- Headers are copied to `include/third_party/<lib>` on install, together with upstream license files
  and an `include/third_party/VENDOR.md` manifest with source directories and archive hashes.

## 8. Configuration-addressed build directories

CMake cannot redirect its own `-B` directory, so `tools/configure.py` computes a stable 16-hex hash
over the normalized configuration options and runs `cmake -S <source> -B <source>/Build<16 hex>`.
Re-running with the same configuration reuses the directory and cache; different configurations get
separate directories. Defaults passed explicitly hash the same as omitted defaults. Use
`--print-dir` to see the directory without running CMake.

## 9. Targets and in-tree aliases

Familiar names are available in every packing mode:

- `distimgui` (single modes) / `imgui_runtime` (`SEPARATED_SHARED`) — runtime; exported as
  `DistImgui::runtime`.
- Interface aliases in single modes: `imgui_core`, `imgui_widgets`, `imgui_demo`,
  `imgui_fonts_stb`, `imgui_fonts_freetype`, `imgui_renderer_null`, `dist_imgui_loader`,
  `dist_imgui_widget_tunnel`, `dist_imgui_host_services`, `dist_imgui_broker_client` (Windows),
  `dist_imgui_abi`, `implot`, `implot3d`, `imgui_display_<backend>`.
- In `SEPARATED_SHARED` these are real targets; backend plugin targets are
  `backend_<renderer>_<platform>`.
- In-tree builds also provide `DistImgui::` aliases for all of them, so a parent project using
  `add_subdirectory` can link the same names as installed consumers (see `doc/17`).

## 10. Validation summary

Configure fails when:

- no packing mode is enabled;
- `BACKEND_PLUGIN=ON` or `FONT_PLUGIN=ON` with `SINGLE_STATIC`;
- no usable backend is selected or `EXAMPLE=ON` without `imgui_demo.cpp`;
- a provided source directory misses required files or Dear ImGui is older than 1.93.1;
- a shared build uses C++ standard older than 17;
- a plugin package is configured for a mode incompatible with the host package (see doc/16).
