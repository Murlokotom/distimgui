# 05. Build system

## 1. Options

| Option | Default | Meaning |
|---|---|---|
| `SINGLE_STATIC` | `OFF` | One static archive containing runtime, fonts, selected backend, ImPlot/ImPlot3D and plugin infrastructure |
| `SINGLE_SHARED` | `ON` | One shared library (DLL/.so) + import library with the same contents |
| `SEPARATED_SHARED` | `OFF` | Core+widgets runtime DLL plus separate font/backend/plot DLLs; plugin infrastructure as static host libraries |
| `INCLUDE_IMPLOT` | `ON` | Build ImPlot (merged in single modes, separate DLL in `SEPARATED_SHARED`) |
| `INCLUDE_IMPLOT3D` | `ON` | Build ImPlot3D (independent of ImPlot) |
| `BACKEND` | `OPENGL3_GLFW` | Canonical `RENDERER_PLATFORM` backend name(s), comma or semicolon separated |
| `BACKEND_PLUGIN` | `OFF` | Build each selected backend as a non-isolated plugin DLL with registration and runtime selection |
| `FONT_PLUGIN` | `OFF` | Build `stb_truetype` and `freetype` font façade plugins |
| `IPLUGIN_SUPPORT` | `ON` | Build isolated-plugin infrastructure: loader, host services, widget tunnel, UI tunnel, broker client, `distimgui_broker` |
| `EXAMPLE` | `ON` | Build the demo executable; requires a usable backend and `imgui_demo.cpp` |
| `IMGUI_DIR` | empty | Directory directly containing `imgui.cpp`, `imgui.h`, ...; empty downloads the pinned version |
| `IMPLOT_DIR` | empty | Directory directly containing `implot.cpp`, `implot.h`, ... |
| `IMPLOT3D_DIR` | empty | Directory directly containing `implot3d.cpp`, `implot3d.h`, ... |
| `CACHE_DIR` | `<build>/_vendor` | Download cache for pinned source archives |
| `DISTIMGUI_CXX_STANDARD` | `20` | C++ standard for the build; `SINGLE_SHARED`/`SEPARATED_SHARED` require 17 or newer |
| `DISTIMGUI_BUILD_TESTS` | `ON` | Build the golden hosts and plugin/tunnel tests |
| `DISTIMGUI_ENABLE_INSTALL` | `ON` | Generate install rules and the CMake package |
| `DISTIMGUI_LIBCLANG` | `C:/msys64/ucrt64/bin` | Directory containing libclang for `gen_tunnel.py` |

## 2. Packing modes and priority

Packing mode is selected by priority: highest enabled option wins:

`SEPARATED_SHARED` > `SINGLE_SHARED` > `SINGLE_STATIC`.

If none is enabled, configure fails. Because `SINGLE_SHARED` defaults to `ON`, selecting another
mode means turning it off, e.g. `-DSINGLE_SHARED=OFF -DSINGLE_STATIC=ON`.

### `SINGLE_STATIC`

- One target `distimgui` (static archive `.a`) with core, widgets, standard `imgui_stdlib` helpers,
  demo, both font rasterizers, selected backend (or backend plugins are rejected), ImPlot/ImPlot3D
  when enabled, ABI, and the `IPLUGIN_SUPPORT` infrastructure when enabled.
- Static registration objects (font rasterizers, backend) are forced out of the archive with
  `-Wl,--undefined=...` (`-Wl,-u,...` on ELF) on the target's interface.
- The null renderer is compiled into the runtime and always available for tests.
- `BACKEND_PLUGIN=ON` and `FONT_PLUGIN=ON` are configure errors in this mode.

### `SINGLE_SHARED`

- One target `distimgui` (DLL + import library) with the same contents as `SINGLE_STATIC`.
- `BACKEND_PLUGIN=ON` and `FONT_PLUGIN=ON` are allowed; their plugins are separate unisolated DLLs.
- The null renderer is compiled into the runtime.

### `SEPARATED_SHARED`

- `imgui_runtime` DLL: core, widgets, demo, font registry, backend registry, ABI.
- `imgui_fonts_stb` and `imgui_fonts_freetype` DLLs (or font plugins if `FONT_PLUGIN=ON`).
- For the selected backend: platform DLL + renderer DLL + `imgui_display_<backend>` DLL. With
  `BACKEND_PLUGIN=ON`, each selected backend is one combined `backend<renderer>_<platform>` DLL.
- `implot` and `implot3d` DLLs when enabled.
- `distimgui_broker.exe`; `dist_imgui_loader`, `dist_imgui_widget_tunnel`,
  `dist_imgui_host_services`, `dist_imgui_broker_client`, `dist_imgui_abi` are static host-side
  libraries. `imgui_renderer_null` is a separate static library for tests.
- `imgui_demo` is compiled into the runtime, never into a separate DLL.

## 3. Backends

Canonical names use an underscore between renderer and platform:

`OPENGL3_GLFW`, `DX11_WIN32`, `DX12_WIN32`, `VULKAN_GLFW`, `OPENGL3_WIN32`, `OPENGL2_GLFW`.

- `+` is accepted as a deprecated alias and replaced by `_` with a warning.
- Unknown names and backends unavailable on the current OS/dependencies are ignored with a warning.
- At least one usable backend is required or configure fails.
- Without `BACKEND_PLUGIN`, only the first usable backend is compiled into the runtime.
- With `BACKEND_PLUGIN=ON`, multiple backends are allowed; each selected pair becomes a combined DLL
  named `libbackend<renderer>_<platform>` with an export anchor, auto-registration on load and
  auto-selection of the first registered backend. `distimgui_backend_*` in
  `include/dist/distimgui_backend.h` list and select backends at runtime.
- `NULL` is not a `BACKEND` value; the headless null backend is always built for tests.
- Backends implemented in this tree: `OPENGL3_GLFW`, `DX11_WIN32` (Windows), `VULKAN_GLFW` when
  GLFW+Vulkan are available. The other canonical names are recognized but currently unavailable and
  are ignored.

## 4. Backend and font plugins

`BACKEND_PLUGIN=ON` requires `SINGLE_SHARED` or `SEPARATED_SHARED`. Each plugin target exports a
reserved anchor symbol referenced from the consumer's link interface (`--undefined` / `-u`) so the
DLL is loaded and its static registrar runs before `main`. The plugin links the host runtime and
uses the same compiler, CRT and ABI.

`FONT_PLUGIN=ON` also requires shared packing. It builds both `imgui_fonts_stb` and
`imgui_fonts_freetype` as non-isolated façade DLLs: rasterizer registration and
`distimgui_fonts_apply()` dispatch live in the runtime; the font atlas and glyph textures stay in
core. The first registered rasterizer (`stb_truetype` when both are loaded) is selected by default;
`distimgui_fonts_select("freetype")` switches rasterizers before fonts are added.

With `FONT_PLUGIN=OFF`: fonts are built into the single runtime, or are ordinary font DLL modules
in `SEPARATED_SHARED`.

## 5. Isolated plugin support

`IPLUGIN_SUPPORT=ON` builds `tools/gen_tunnel.py` output (`imgui_widgets_tunnel`), loader, host
services v5, UI tunnel v4 and widget tunnel. On Windows it also builds the broker client and
`distimgui_broker.exe` (the broker transport uses Windows named shared memory and events; on other
platforms broker client/broker are omitted and broker tests are skipped).
In single modes these are folded into the single library (except the broker executable); in
`SEPARATED_SHARED` they are separate static libraries. `OFF` removes them from build and install;
an `IPLUGIN` plugin configured against such a package fails at configure time. The fixed contracts
are host services v5 and UI tunnel v4.

## 6. Third-party sources

- `IMGUI_DIR`, `IMPLOT_DIR`, `IMPLOT3D_DIR` point directly at directories containing the sources.
  Required files are validated; `imgui_demo.cpp` is required only when `EXAMPLE=ON`.
- If a directory is unset, the pinned archive is downloaded from `cmake/vendor_pins.cmake` into
  `CACHE_DIR` and verified by SHA-256.
- Dear ImGui version is read from `IMGUI_VERSION_NUM`; versions older than 1.93.1 are rejected.
  Newer unsupported versions may fail to compile or fail the golden tests.
- Headers are copied to `include/third_party/<lib>` on install, together with upstream license files
  and an `include/third_party/VENDOR.md` manifest with source directories and archive hashes.

## 7. Configuration-addressed build directories

CMake cannot redirect its own `-B` directory, so `tools/configure.py` computes a stable 16-hex hash
over the normalized configuration options (packing, plots, backend list, plugin flags,
`IPLUGIN_SUPPORT`, `EXAMPLE`, source/cache directories, C++ standard, test/install flags, build type,
generator and compilers) and runs `cmake -S <source> -B <source>/Build<16 hex>`. Re-running with the
same configuration reuses the directory and cache; different configurations get separate
directories. Defaults passed explicitly hash the same as omitted defaults. Use `--print-dir` to see
the directory without running CMake.

## 8. Targets

Familiar names remain available in every packing mode:

- `distimgui` (single modes) / `imgui_runtime` (`SEPARATED_SHARED`) — runtime; exported as
  `DistImgui::runtime`.
- Interface aliases to the runtime in single modes: `imgui_core`, `imgui_widgets`, `imgui_demo`,
  `imgui_fonts_stb`, `imgui_fonts_freetype`, `imgui_renderer_null`, `dist_imgui_loader`,
  `dist_imgui_widget_tunnel`, `dist_imgui_host_services`, `dist_imgui_broker_client`,
  `dist_imgui_abi`, `implot`, `implot3d`, `imgui_display_<backend>`.
- In `SEPARATED_SHARED` these are real targets (`imgui_runtime`, font DLLs, display DLLs,
  `implot`, `implot3d`, static host libraries, static `imgui_renderer_null`).
- `imgui_demo` is compiled into the runtime in every mode.

## 9. Validation summary

Configure fails when:

- no packing mode is enabled;
- `BACKEND_PLUGIN=ON` or `FONT_PLUGIN=ON` with `SINGLE_STATIC`;
- no usable backend is selected or `EXAMPLE=ON` without `imgui_demo.cpp`;
- a provided source directory misses required files or Dear ImGui is older than 1.93.1;
- a shared build uses C++ standard older than 17;
- a plugin package is configured for a mode incompatible with the host package (see doc/16).
