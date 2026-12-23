# V4 — per-module DLLs with a dynamic runtime

Status: implemented (stage S6)

Practical instructions (flags, artifacts, consumer recipes): [../10-build-variants-guide.md](../10-build-variants-guide.md).

One shared library per functional module, all loaded at process start through normal imports.
The core and widgets stay together (ADR 0005); everything else is a genuinely separate binary.

## 1. Artifacts

Measured in the `mingw-debug-v4` configuration (Debug build, everything exported):

| Artifact | Size |
|---|---|
| `libimgui_runtime.dll` (core + widgets) | 4 496 KB |
| `libimgui_demo.dll` | 970 KB |
| `libimgui_ext_implot.dll` | 23 360 KB |
| `libimgui_ext_implot3d.dll` | 8 165 KB |
| `libimgui_fonts_stb.dll` | 347 KB |
| `libimgui_platform_glfw.dll` | 350 KB |
| `libimgui_renderer_gl3.dll` | 277 KB |
| `libimgui_renderer_null.dll` | 203 KB |
| `libimgui_platform_win32.dll` | ~350 KB |
| `libimgui_renderer_dx11.dll` | ~300 KB |
| `demo_app.exe` | 186 KB |

The Win32/DX11 pair is built for the modular variants as well; the monolithic bundle ships the
GLFW/GL3 pair only, because one binary cannot hold two implementations of the same
renderer/platform contract. Debug sizes are dominated by symbols; a Release build shrinks them
substantially.

## 2. Dependency shape

```
imgui_runtime.dll        (core + widgets; the only owner of imgui.cpp)
   ^        ^        ^
   |        |        |
imgui_demo  imgui_fonts_*  imgui_renderer_*  imgui_platform_*  imgui_ext_*
```

Every peripheral module imports from the runtime and is never called back by it, which is what
makes the split possible at all. `imgui_ext_implot*` additionally depends on `imgui_demo` because
their demo windows call `ImGui::ShowDemoWindow` / `ShowStyleSelector`.

## 3. Build

```bash
cmake --preset mingw-debug-v4
cmake --build --preset mingw-debug-v4
ctest --test-dir build/mingw-debug-v4
```

The option is `DISTIMGUI_SHARED_MODULES=ON`; it implies `DISTIMGUI_SHARED_RUNTIME=ON`, so the
runtime becomes a DLL and every peripheral module follows.

## 4. Consumer integration

Nothing changes vs V3: the same target names are linked, they are just imported from DLLs now.

```cmake
target_link_libraries(app PRIVATE
    imgui_core imgui_widgets imgui_demo imgui_fonts_stb
    imgui_platform_glfw imgui_renderer_gl3 imgui_ext_implot imgui_ext_implot3d)
```

All DLLs must sit next to the executable. `distimgui_copy_runtime_dlls()` does that for the test
host and the demo, and the install rules copy them into `exec/v4-modules-dll/`.

## 5. Verification (measured)

| Check | Result |
|---|---|
| `ctest` (4 tests) | all pass |
| golden vs the V3 baselines | **byte-identical** — this is the parity gate |
| ABI hash across all loaded DLLs | identical (`924dfcdf...`) |
| `demo_app.exe` | opens the window, ImPlot and ImPlot3D windows available, exits with code 0 |

The golden test uses the same committed baselines as V1, V2 and V3, so a behavioural difference
between compositions fails the build.

## 6. Limitations

- The core+widgets pair is one DLL (ADR 0005).
- No hot swap: the DLLs are loaded by the normal import mechanism at process start.
- DLL count is high (8 in this composition); every one must ship with the application.
- Debug builds are large because every symbol is exported (`--export-all-symbols`).

## 7. Sibling compositions

- **V5** — the runtime inside the executable, every peripheral module a plugin.
- **V6** — the runtime and periphery static, only renderers and plot libraries as plugins.
- **V7** — one library, features switched at compile time.

See `10-build-variants-guide.md` for the practical differences.
