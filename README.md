# distimgui

Dear ImGui as a set of independently buildable functional modules, with several packaging variants:
monolithic DLL, static library, per-module DLLs with a dynamic or static core, and plugin
compositions.

## What this is

Dear ImGui is normally vendored as four `.cpp` files compiled into the host application. This project
turns it into a **distributed build**:

- functional modules that can be built, versioned and packaged independently (`imgui_core`,
  `imgui_widgets`, fonts, renderers, platform backends, external libraries);
- composition variants from a single static archive up to per-module shared libraries with a
  dynamically loaded core;
- an ABI contract that keeps module boundaries safe: single core owner, shared CRT, ABI hash,
  declared compatibility ranges and a stable module identity;
- a display layer that owns the window and the graphics API, so an application includes neither
  OpenGL, Direct3D, Vulkan, GLFW nor Win32 headers;
- a name-addressed widget tunnel, so a widget library can be extended without changing the ABI;
- isolated plugins that share only a C ABI with the host: their own allocator and runtime, a JSON
  manifest, host services for memory/textures/drawing/input, a loader policy, and a broker process
  that runs a widget or a display plugin out of process over shared memory, so a plugin crash does
  not take the host down.

The public C contract compiles as C++11; the default build uses C++20. Third-party sources are pinned
and verified, and are not part of this repository.

## Compositions

| Variant | Shape |
|---|---|
| V1 | one monolithic DLL with an import library |
| V2 | one monolithic DLL loaded at run time through a generated facade |
| V3 | static archives; the reference and the default |
| V4 | runtime and periphery as separate DLLs |
| V5 | static runtime inside the executable, periphery as plugins |
| V6 | static runtime and periphery, renderers and plots as plugins |
| V7 | compile-time profile (no demo window, no obsolete API) |

A static composition with ImPlot and ImPlot3D as loadable DLLs is built on request. The differences
and trade-offs are described in [doc/10-build-variants-guide.md](doc/10-build-variants-guide.md).

## Requirements

- Windows: MinGW-w64 GCC 16.2+ / Clang 23+ (UCRT64), CMake 4.5+, Ninja
- Linux: GCC 13+ / Clang 18+, CMake 4.5+, Ninja
- MSVC is **not** part of the primary matrix

## Quick start

```bash
cmake --preset mingw-debug          # downloads the pinned Dear ImGui/ImPlot/ImPlot3D archives once
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

The third-party sources are not committed: the configure step fetches the pinned archives and verifies
their sha256. To build offline, point `DISTIMGUI_VENDOR_MODE=external` at a checkout, or pre-fill
`DISTIMGUI_VENDOR_CACHE`.

## Installing

All five installation methods (add_subdirectory, find_package, CPack archive, plugin directories and
the module template) are described in [doc/15-installation.md](doc/15-installation.md).

```bash
cmake --install build/mingw-debug --prefix /opt/distimgui
```

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE
    DistImgui::imgui_runtime
    DistImgui::imgui_fonts_stb
    DistImgui::imgui_display_glfw_gl3)
```

`template/` is a ready-to-copy example of an out-of-tree module: a custom widget with its own visual
output, its tunnel table and an application that shows it through a display module.

## Documentation

Start at [doc/README.md](doc/README.md). The practical guide is
[doc/10-build-variants-guide.md](doc/10-build-variants-guide.md); the normative boundary contract is
[doc/02-abi-contract.md](doc/02-abi-contract.md); decisions are recorded in
[doc/decisions/](doc/decisions/).

## Verification

```bash
cmake -DSOURCE_DIR=. -P tools/run_ci.cmake
```

Builds every composition, checks that they render identically, installs the package, builds a consumer
against it and verifies that a fresh clone builds.

## Manual testing of the variants

Every composition produces its own demo executable, installed into `exec/<variant>/`:

```bash
cmake --build build/mingw-debug --target variants
```

```
exec/
  v3-static/            demo_app.exe                       (GLFW + OpenGL3)
  v3-static-dx11/       demo_app_dx11.exe                  (Win32 + Direct3D 11)
  v1-monolithic-dll/    demo_app.exe + libdist_imgui.dll
  v2-dynamic-facade/    demo_app.exe + libdist_imgui.dll   (loaded at run time)
  v4-modules-dll/       demo_app.exe + 8 module DLLs
  v4-modules-dll-dx11/  demo_app_dx11.exe + 7 module DLLs
```

Launch `demo_app.exe` from the matching directory (MSYS2 runtime DLLs must be on `PATH`). The
"variant" window shows the variant name, the ABI hash and whether the library was loaded at run time.

Manual-testing switches (environment variables):

| Variable | Effect |
|---|---|
| `DISTIMGUI_DEMO_VIEWPORTS=0` | disable multi-viewport |
| `DISTIMGUI_DEMO_MINIMAL=1` | replace the ImGui demo window with a minimal one |
| `DISTIMGUI_DEMO_SHOW_PLOTS=1` | open the ImPlot and ImPlot3D demo windows immediately |
| `DISTIMGUI_DEMO_CAPTURE=<file.ppm>` | write a framebuffer screenshot at frame N and exit |
| `DISTIMGUI_DEMO_CAPTURE_FRAME=N` | frame to capture (default 60) |

The capture is a binary PPM (P6) written straight from the GL framebuffer, so it works even when the
window is behind another application or the machine is accessed remotely.

## Contributing

- Format with `.clang-format` (`clang-format --dry-run --Werror <files>`); CI enforces nothing else
  about style.
- Commit every serious change; keep `git status` clean before handing work over.
- Never use a static CRT or a static `libstdc++`: modules share one runtime (see
  [doc/02-abi-contract.md](doc/02-abi-contract.md)).
- Public headers must stay C++11-clean; `tests/header_contract` is compiled at C++11 for that reason.
- **Before pushing anywhere, scan for credentials:**

  ```bash
  python tools/scan_secrets.py --history
  ```

  The same check runs as the `no_secrets` CTest and as the first step of `tools/run_ci.cmake`. Enable
  the pre-push hook once per clone:

  ```bash
  git config core.hooksPath .githooks
  ```

  The full rule, including what to do when something is found, is in `agents/secrets.md` in the
  maintainer workspace.
- Documentation links are checked too: `python tools/check_links.py` fails on a missing file, a
  missing heading anchor, or a relative link that leaves the project directory.

## License

MIT, see [LICENSE](LICENSE). The vendored dependencies keep their own MIT notices, which the build
copies with their headers into the installed package.
