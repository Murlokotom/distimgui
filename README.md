# distributed_imgui

Dear ImGui as a set of independently buildable functional modules, with several packaging
variants (monolithic DLL, static library, per-module DLLs with dynamic or static core).

Status: **stage S6 in progress** — V4 ships ImGui as eight module DLLs, V5 keeps the runtime in the
executable and loads nine plugins; both reproduce the static golden baselines byte for byte.
V6 (renderer plugins) and V7 (compile-time profiles) are done too; the composition matrix is complete and the static/module shapes ship as a CMake package or a ZIP.

## What this is

Dear ImGui is normally vendored as four `.cpp` files compiled into the host application.
This project turns it into a **distributed build**:

- functional modules that can be built, versioned and packaged independently
  (`imgui_core`, `imgui_widgets`, `imgui_fonts`, renderers, platform backends, external libs);
- composition variants from a single static archive up to per-module shared libraries
  with a dynamically loaded core;
- an ABI contract that keeps module boundaries safe (single core owner, shared CRT,
  version hash check).

## Documentation

Start at [doc/README.md](doc/README.md). For configuration, build, install and consumer recipes see
[doc/10-build-variants-guide.md](doc/10-build-variants-guide.md). The normative document for module boundaries is
[doc/02-abi-contract.md](doc/02-abi-contract.md) (stage S1).

## Requirements

- Windows: MinGW-w64 GCC 16.2+ / Clang 23+ (UCRT64), CMake 4.5+, Ninja
- Linux: GCC 13+ / Clang 18+, CMake 4.5+, Ninja
- MSVC is **not** part of the primary matrix

## Quick start

```bash
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

## Verification

```bash
cmake -DSOURCE_DIR=. -P tools/run_ci.cmake
```

Builds all seven compositions, checks that they render identically, installs the package, builds a
consumer against it and verifies that a fresh clone builds.

## Manual testing of the variants

Every composition variant produces its own demo executable, installed into `exec/<variant>/`:

```bash
cmake --build build/mingw-debug --target variants
```

```
exec/
├── v3-static/            demo_app.exe                       (GLFW + OpenGL3)
├── v3-static-dx11/       demo_app_dx11.exe                  (Win32 + Direct3D 11)
├── v1-monolithic-dll/    demo_app.exe + libdist_imgui.dll
├── v2-dynamic-facade/    demo_app.exe + libdist_imgui.dll  (loaded at run time)
├── v4-modules-dll/       demo_app.exe + 8 module DLLs
└── v4-modules-dll-dx11/  demo_app_dx11.exe + 7 module DLLs
```

Launch `demo_app.exe` from the matching directory (MSYS2 runtime DLLs must be on `PATH`). The
"variant" window shows the variant name, the ABI hash and whether the library was loaded at run
time, so it is obvious which artefact is being exercised.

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

Presets are introduced at stage S2 together with the first buildable module.

## Contributing rules

Agent and contributor rules live one level up, in
[docs for agents](../AGENTS.md) and [../agents/](../agents/). Key rules: checkpoint every
serious change in git, format with `.clang-format`, never use a static CRT.

## License

Dear ImGui is MIT-licensed (see the vendored copies for their notices).
This project's own license is TBD.
