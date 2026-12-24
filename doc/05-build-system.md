# 05. Build system

Status: draft
Stage: S2 (implemented)

Practical recipes per composition: [10-build-variants-guide.md](10-build-variants-guide.md).

## 1. Requirements

| Tool | Minimum | Present here |
|---|---|---|
| CMake | 3.20 | 4.5.1 |
| Ninja | 1.10 | 1.13.2 |
| MinGW-w64 GCC | 13 | 16.2.0 (UCRT64) |
| MinGW-w64 Clang | 18 | 23.1.5 |
| GLFW | 3.4 | 3.5.1 (`mingw-w64-ucrt-x86_64-glfw`) |
| FreeType | 2.12 | 2.15.0 (`mingw-w64-ucrt-x86_64-freetype`) |

MSVC is not supported (ADR 0004 context). Dependencies come from MSYS2; see `../agents/dependencies.md`.

## 2. Tree

```
distributed_imgui/
├── CMakeLists.txt              top level: options, dependencies, subdirectories
├── CMakePresets.json           mingw-debug, mingw-release, clang-debug
├── cmake/DistImguiModule.cmake ABI hash generation + module registration
├── include/dist/               the module contract headers (ABI, fonts, platform, renderer)
├── modules/<module>/           one standalone CMake project per functional module
├── third_party/fonts/          test font (VENDOR.md, verified by vendor.lock)
├── tests/host/                 variant-agnostic golden demo host
├── tests/golden/<module>/      committed baselines
├── examples/demo_app/          interactive demo, installed per variant into exec/<variant>/
└── tools/                      facade generator, variant build script
```

## 3. Presets

```bash
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

`clang-debug` builds the same tree with clang; `mingw-release` is the optimized configuration;
`mingw-debug-shared` adds `DISTIMGUI_SHARED_RUNTIME=ON` and produces `imgui_runtime.dll`.
`mingw-debug-v1` adds `DISTIMGUI_MONOLITHIC=ON` and produces `libdist_imgui.dll` + import library.
`mingw-debug-v2` adds `DISTIMGUI_MONOLITHIC=ON` and `DISTIMGUI_V2=ON`: it also generates the facade
(`build/<preset>/facade/`) and builds `dist_imgui_dyn` (no import library in the host).
`mingw-debug-v4` adds `DISTIMGUI_SHARED_MODULES=ON`: `imgui_runtime.dll` plus one DLL per peripheral
module.
Each preset sets its own `binaryDir` (`build/<preset>`) and prepends `C:/msys64/ucrt64/bin` to
`PATH` so the intended toolchain wins over whatever the shell has.

## 4. Module registration

Every module is a static library created through one helper:

```cmake
distimgui_add_module(imgui_widgets
    NAME imgui_widgets
    SOURCES ${DISTIMGUI_IMGUI_DIR}/imgui_widgets.cpp
    PUBLIC_LIBS imgui_core)
```

The helper applies the contract:

| Effect | Reason |
|---|---|
| `cxx_std_11` PUBLIC plus `CXX_STANDARD ${DISTIMGUI_CXX_STANDARD}` | C++11 is the contract floor, C++20 the default build (doc/13) |
| `PUBLIC` include of `include/` | one header root for every consumer |
| `SYSTEM PUBLIC` include of the vendored tree | upstream headers do not pollute our warning output |
| `-Wall -Wextra -Wpedantic` on our code only | vendored sources get `-w` via `set_source_files_properties` |
| generates `distimgui_info_<target>()` | identity: id, version, ABI hash, build fingerprint, capabilities (doc/12) |
| generates `<target>_compat.h` | a wrong Dear ImGui is a compile error, in every composition |
| links `dist_imgui_abi` | a single implementation of the ABI hash and the compatibility check |

There is deliberately **no** global `include_directories`, `add_definitions` or `CMAKE_CXX_FLAGS`
mutation: modules must stay independently configurable.

### Compatibility and identity arguments

```cmake
distimgui_add_module(imgui_renderer_gl3
    ...
    MODULE_ID distimgui.renderer.gl3          # default: derived from the target name
    COMPAT "imgui:19210:19399:2:2:docking:"   # min, max, ABI range, required, forbidden
    CAPABILITIES "renderer.api=opengl3")
```

`COMPAT` defaults to the project range (`DISTIMGUI_IMGUI_MIN`/`MAX`) with the current ABI revision and
the docking requirement. The generated header fails the build outside that range; the same data is
exposed at run time for the loader.

## 5. ABI hash generation

`distimgui_compute_abi_hash()` runs at configure time and:

1. concatenates `imgui.h`, `imconfig.h`, `imgui_internal.h` verbatim;
2. appends the build profile (`DISTIMGUI_ABI_VERSION`, branch, version, pointer size, C++ ABI);
3. hashes the blob with SHA-256;
4. writes `generated/distimgui_abi_hash.cpp` implementing `distimgui_abi_hash()`,
   `distimgui_abi_version()` and `distimgui_build_profile()`.

The inputs are fixed by `02-abi-contract.md` §7. Changing them changes every module's identity,
which is the point.

## 6. Dependencies

Resolved once at top level:

```cmake
find_package(Freetype REQUIRED)
find_package(glfw3 REQUIRED)      # option-gated
find_package(OpenGL REQUIRED)     # option-gated
```

**Imported targets are directory-scoped.** Resolving them inside a module subdirectory makes them
invisible to sibling directories, and CMake then silently degrades `glfw` into `-lglfw`, which
fails to link on MinGW (the import library is `libglfw3.dll.a`). This exact failure happened and is
why resolution lives at top level.

## 7. Options

| Option | Default | Effect |
|---|---|---|
| `DISTIMGUI_VENDOR_MODE` | `download` | `download`, `external` or `vendored` (ADR 0017) |
| `DISTIMGUI_VENDOR_CACHE` | `<build>/_vendor` | where pinned archives are cached |
| `DISTIMGUI_IMGUI_DIR`, `DISTIMGUI_IMPLOT_DIR`, `DISTIMGUI_IMPLOT3D_DIR` | `third_party/*` | the three source roots |
| `DISTIMGUI_CXX_STANDARD` | 20 | build standard; the contract floor is 11 (doc/13) |
| `DISTIMGUI_BUILD_RENDERER_VULKAN` | OFF | Vulkan renderer and display (ADR 0016) |
| `DISTIMGUI_BUILD_EXT` | ON | ImPlot and ImPlot3D modules |
| `DISTIMGUI_BUILD_TESTS` | ON | builds `tests/host` and registers CTest tests |
| `DISTIMGUI_BUILD_EXAMPLES` | ON | builds the GLFW example |
| `DISTIMGUI_BUILD_PLATFORM_GLFW` | ON | builds `imgui_platform_glfw` |
| `DISTIMGUI_BUILD_RENDERER_GL3` | ON | builds `imgui_renderer_gl3` |
| `DISTIMGUI_BUILD_PLATFORM_WIN32` | ON | builds `imgui_platform_win32` (Windows) |
| `DISTIMGUI_BUILD_RENDERER_DX11` | ON | builds `imgui_renderer_dx11` (Windows) |
| `DISTIMGUI_BUILD_DEMO_DX11` | ON | builds the Win32 + DX11 demo (Windows, non-monolithic) |
| `DISTIMGUI_SHARED_RUNTIME` | OFF | packages core + widgets into `imgui_runtime.dll` (ADR 0005) |
| `DISTIMGUI_SHARED_MODULES` | OFF | V4: peripheral modules become DLLs too (implies the above) |
| `DISTIMGUI_MONOLITHIC` | OFF | V1: one `dist_imgui.dll` with every module |
| `DISTIMGUI_V2` | OFF | V2: generate the facade and load the DLL at run time |
| `DISTIMGUI_BUNDLE_FONT` | `stb` | rasterizer inside the monolithic bundle (`stb` or `freetype`) |
| `DISTIMGUI_LIBCLANG` | `C:/msys64/ucrt64/bin` | libclang directory used by the facade generator |
| `DISTIMGUI_PROFILE` | `full` | `minimal` drops the obsolete API and the demo module (V7) |

Disabling a module must never silently change behavior elsewhere; a missing dependency is a
configure-time failure, not a warning.

## 8. Vendoring

- Dear ImGui, ImPlot and ImPlot3D are **not** committed (ADR 0017): the default configure fetches
  the pinned archives of `cmake/vendor_pins.cmake` into `DISTIMGUI_VENDOR_CACHE`. Everything that
  remains under `third_party/` is copied verbatim, with a `VENDOR.md` recording origin, tag,
  commit and the reason each file is present.
- Nothing is downloaded at build time; `FetchContent` is forbidden (`../agents/dependencies.md` §6).
- `third_party/` is excluded from `clang-format` via `.clang-format-ignore`.

## 9. Testing

CTest registers four tests per configuration: `abi_stb`, `abi_freetype`, `golden_stb`,
`golden_freetype` (see `07-testing.md`). Baselines are per font module.

## 9. Local CI

```bash
cmake -DSOURCE_DIR=<repo> -P tools/run_ci.cmake
```

Runs every composition, compares the variants frame by frame, installs the package and builds the
consumer against it, then clones the repository and builds that clone. No CI service and no network
are required. `-DSKIP_CLONE=ON` / `-DSKIP_PACKAGE=ON` shorten the run.

Parity is checked directly: each golden host is executed with `--frames 60` and the frame hashes are
compared against V3. V6 and V7 have no golden host by construction (renderer-only plugins, no demo
module).

## 9a. Packaging

Static and module-DLL compositions (V1, V3, V4) install a CMake package:

```bash
cmake --install build/mingw-debug --prefix <prefix>
cpack --config build/mingw-debug/CPackConfig.cmake      # ZIP named by variant
```

```
<prefix>/
├── include/            dist/, tunnel/, loader/, vulkan/, third_party/{imgui,implot,implot3d}
├── lib/                module archives (or DLLs + import libraries)
└── lib/cmake/DistImgui/
    ├── DistImguiConfig.cmake
    ├── DistImguiConfigVersion.cmake
    └── DistImguiTargets.cmake
```

Consumer:

```cmake
find_package(DistImgui CONFIG REQUIRED)
target_link_libraries(app PRIVATE
    DistImgui::imgui_core DistImgui::imgui_widgets
    DistImgui::imgui_fonts_stb DistImgui::imgui_renderer_null)
```

Verified by `tests/package_consumer`, which builds against an installed prefix only and renders a
frame. V5, V6 and the minimal profile are not packaged: they depend on plugin import libraries or
drop a module (see `08-risks.md` R8).

## 10. Artifacts

Per configuration:

```
build/<preset>/modules/<module>/lib<module>.a
build/<preset>/tests/host/dist_imgui_test_host_stb.exe
build/<preset>/tests/host/dist_imgui_test_host_freetype.exe
build/<preset>/examples/demo_app/demo_app.exe
```

## 11. Demo variants for manual testing

The interactive demo (`examples/demo_app`) is built once per composition variant and **installed
into `exec/<variant>/` inside the repository**, so it can be launched by hand:

```
exec/
├── v3-static/            demo_app.exe                     (GLFW + OpenGL3, no DLL)
├── v3-static-dx11/       demo_app_dx11.exe                (Win32 + Direct3D 11)
├── v1-monolithic-dll/    demo_app.exe + libdist_imgui.dll
├── v2-dynamic-facade/    demo_app.exe + libdist_imgui.dll (loaded at run time)
└── v4-modules-dll/       demo_app.exe + 8 module DLLs
    v4-modules-dll-dx11/  demo_app_dx11.exe + 7 module DLLs
```

The DX11 demo is built for the modular variants only: the monolithic bundle ships the GLFW/GL3
pair, because one binary cannot contain two implementations of the same renderer/platform contract.

Build and install all of them with one target:

```bash
cmake --build build/mingw-debug --target variants
```

The target configures, builds and installs the other variant presets; the tree it was invoked from
is only installed, because it has just been built. `exec/` is git-ignored.

The demo window shows the variant name, the ABI hash and whether the library was loaded at run
time, so a manual tester can see which artefact is running. `MSYS2` runtime DLLs
(`libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `glfw3.dll`) must be on `PATH`.

Install/export sets and CPack archives are stage S7; the current tree is consumed either through
`add_subdirectory()` or by linking the archives manually.

## 11. Conventions enforced by the build

- Sources and CMake files are **ASCII-only**; non-ASCII text corrupted by an editor round-trip
  once already, and there is no upside to allowing it in code.
- LF line endings, UTF-8 without BOM (`.gitattributes`, `.editorconfig`).
- Vendored code is never reformatted.
