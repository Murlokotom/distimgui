# distributed_imgui

Dear ImGui as a set of independently buildable functional modules, with several packaging
variants (monolithic DLL, static library, per-module DLLs with dynamic or static core).

Status: **S0–S8 and S10 complete**; the Linux port (S9) is the next stage and needs a WSL2
distribution. Measured today:

- seven compositions (monolithic DLL, dynamic facade, static, module DLLs, plugin runtime, renderer
  plugins, compile-time profile) plus a static build with external plugin DLLs;
- all of them pass their tests, and V1–V5 reproduce the V3 golden hashes byte for byte;
- modules have a stable identity and declare the Dear ImGui range they support (1.92.1–1.93.x,
  proven by a build matrix);
- widgets are callable by name through a C-ABI tunnel, including a custom widget with its own
  parameters;
- display modules hide the graphics stack: GLFW+OpenGL 3, Win32+Direct3D 11 and GLFW+Vulkan;
- the public contract compiles at C++11, the default build is C++20, and third-party sources are
  pinned and verified byte for byte.

## What this is

Dear ImGui is normally vendored as four `.cpp` files compiled into the host application.
This project turns it into a **distributed build**:

- functional modules that can be built, versioned and packaged independently
  (`imgui_core`, `imgui_widgets`, `imgui_fonts`, renderers, platform backends, external libs);
- composition variants from a single static archive up to per-module shared libraries
  with a dynamically loaded core;
- an ABI contract that keeps module boundaries safe (single core owner, shared CRT,
  version hash check, declared compatibility ranges);
- a display layer that owns the window and the graphics API, so an application includes neither
  OpenGL, Direct3D, Vulkan, GLFW nor Win32 headers;
- a name-addressed widget tunnel, so a widget library can be extended without changing the ABI.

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
cmake --preset mingw-debug          # downloads the pinned Dear ImGui/ImPlot/ImPlot3D archives once
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

The third-party sources are not committed: the configure step fetches the pinned archives and verifies
their sha256 (ADR 0017). To build offline, point `DISTIMGUI_VENDOR_MODE=external` at a checkout, or
pre-fill `DISTIMGUI_VENDOR_CACHE`. All installation methods are described in
[doc/15-installation.md](doc/15-installation.md).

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
